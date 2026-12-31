#include "portalfilepicker.h"

#include <QDBusArgument>
#include <QDBusError>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRandomGenerator>

namespace {
const QString PortalService = QStringLiteral("org.freedesktop.portal.Desktop");

struct PortalFilterRule {
    uint type;
    QString pattern;
};

using PortalFilterRules = QList<PortalFilterRule>;

struct PortalFileFilter {
    QString name;
    PortalFilterRules rules;
};

using PortalFileFilters = QList<PortalFileFilter>;

QDBusArgument &operator<<(QDBusArgument &argument, const PortalFilterRule &rule) {
    argument.beginStructure();
    argument << rule.type << rule.pattern;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalFilterRule &rule) {
    argument.beginStructure();
    argument >> rule.type >> rule.pattern;
    argument.endStructure();
    return argument;
}

QDBusArgument &operator<<(QDBusArgument &argument, const PortalFileFilter &filter) {
    argument.beginStructure();
    argument << filter.name << filter.rules;
    argument.endStructure();
    return argument;
}

const QDBusArgument &operator>>(const QDBusArgument &argument, PortalFileFilter &filter) {
    argument.beginStructure();
    argument >> filter.name >> filter.rules;
    argument.endStructure();
    return argument;
}

void registerPortalFilterTypes() {
    static const bool registered = [] {
        qDBusRegisterMetaType<PortalFilterRule>();
        qDBusRegisterMetaType<PortalFilterRules>();
        qDBusRegisterMetaType<PortalFileFilter>();
        qDBusRegisterMetaType<PortalFileFilters>();
        return true;
    }();
    Q_UNUSED(registered);
}

// Build messages directly so a hung portal never blocks the GUI thread on
// QDBusInterface's synchronous Introspect call.
QDBusMessage portalCall(const QString &path, const QString &interface, const QString &method) {
    return QDBusMessage::createMethodCall(PortalService, path, interface, method);
}

QString portalToken() {
    return QStringLiteral("pipmark_%1").arg(QRandomGenerator::global()->generate());
}

QString existingFolderOrHome(const QString &folder) {
    return !folder.isEmpty() && QDir(folder).exists() ? folder : QDir::homePath();
}

// The portal expects folder paths as NUL-terminated UTF-8 byte strings.
QByteArray portalPathBytes(const QString &path) {
    QByteArray bytes = path.toUtf8();
    bytes.append('\0');
    return bytes;
}

PortalFileFilter markdownFilter() {
    return {PortalFilePicker::tr("Markdown files"),
            {{0, QStringLiteral("*.md")}, {0, QStringLiteral("*.markdown")}, {0, QStringLiteral("*.txt")}}};
}

PortalFileFilters documentFilters() {
    return {
        markdownFilter(),
        {PortalFilePicker::tr("All files"), {{0, QStringLiteral("*")}}},
    };
}
} // namespace

PortalFilePicker::PortalFilePicker(QObject *parent, const QDBusConnection &bus)
    : FilePicker(parent), m_bus(bus) {
    registerPortalFilterTypes();
}

PortalFilePicker::~PortalFilePicker() {
    closePendingRequest();
    clearPending();
}

void PortalFilePicker::openFile(const QString &folder) {
    QVariantMap options;
    options.insert(QStringLiteral("accept_label"), tr("Open"));
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("multiple"), false);
    options.insert(QStringLiteral("current_folder"), portalPathBytes(existingFolderOrHome(folder)));
    options.insert(QStringLiteral("filters"), QVariant::fromValue(documentFilters()));
    options.insert(QStringLiteral("current_filter"), QVariant::fromValue(markdownFilter()));
    requestFile(QStringLiteral("OpenFile"), tr("Open File"), options, Action::Open);
}

void PortalFilePicker::saveFile(const QUrl &suggestedUrl) {
    const QString fallbackName =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HHmmss"))
        + QStringLiteral(".md");
    const QFileInfo target(suggestedUrl.isLocalFile()
                               ? suggestedUrl.toLocalFile()
                               : QDir::home().filePath(fallbackName));
    const QString fileName = target.fileName().isEmpty() ? fallbackName : target.fileName();

    QVariantMap options;
    options.insert(QStringLiteral("accept_label"), tr("Save"));
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("current_folder"),
                   portalPathBytes(existingFolderOrHome(target.absolutePath())));
    options.insert(QStringLiteral("current_name"), fileName);
    options.insert(QStringLiteral("filters"), QVariant::fromValue(documentFilters()));
    options.insert(QStringLiteral("current_filter"), QVariant::fromValue(markdownFilter()));
    requestFile(QStringLiteral("SaveFile"), tr("Save File"), options, Action::Save);
}

void PortalFilePicker::openFolder(const QString &folder) {
    QVariantMap options;
    options.insert(QStringLiteral("accept_label"), tr("Select"));
    options.insert(QStringLiteral("modal"), true);
    options.insert(QStringLiteral("directory"), true);
    options.insert(QStringLiteral("current_folder"), portalPathBytes(existingFolderOrHome(folder)));
    requestFile(QStringLiteral("OpenFile"), tr("Select Default Save Folder"), options, Action::Folder);
}

bool PortalFilePicker::connectToRequestPath(const QString &path) {
    m_pendingPath = path;
    return m_bus.connect(
        PortalService, m_pendingPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
        this, SLOT(handleResponse(uint,QVariantMap)));
}

void PortalFilePicker::closePendingRequest() {
    if (m_pendingPath.isEmpty())
        return;
    m_bus.send(portalCall(m_pendingPath, QStringLiteral("org.freedesktop.portal.Request"),
                          QStringLiteral("Close")));
}

void PortalFilePicker::requestFile(const QString &method, const QString &title,
                                   QVariantMap options, Action action) {
    // Close any stuck request so a crashed portal never wedges future dialogs.
    if (m_pendingAction != Action::None) {
        const Action previous = m_pendingAction;
        closePendingRequest();
        clearPending();
        if (previous != action)
            emit cancelled(previous == Action::Save);
    }

    if (!m_bus.isConnected()) {
        emit failed(tr("The desktop's file chooser (xdg-desktop-portal) is not available."),
                    action == Action::Save);
        return;
    }

    // Subscribe to Response before calling OpenFile/SaveFile so an immediate
    // answer cannot slip past before our match rule is installed.
    const QString token = portalToken();
    options.insert(QStringLiteral("handle_token"), token);
    QString sender = m_bus.baseService().mid(1);
    sender.replace(QLatin1Char('.'), QLatin1Char('_'));
    const QString predictedPath =
        QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

    m_pendingAction = action;
    if (!connectToRequestPath(predictedPath)) {
        clearPending();
        emit failed(tr("Could not listen for the file chooser's answer."), action == Action::Save);
        return;
    }

    const int generation = ++m_pendingGeneration;
    QDBusMessage call = portalCall(QStringLiteral("/org/freedesktop/portal/desktop"),
                                   QStringLiteral("org.freedesktop.portal.FileChooser"), method);
    call << QString() << title << options;
    auto *watcher = new QDBusPendingCallWatcher(m_bus.asyncCall(call), this);
    m_pendingWatcher = watcher;

    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation]() {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_pendingWatcher == watcher)
            m_pendingWatcher = nullptr;

        if (generation != m_pendingGeneration || m_pendingAction == Action::None)
            return;

        if (reply.isError()) {
            const bool wasSave = m_pendingAction == Action::Save;
            clearPending();
            const QDBusError::ErrorType type = reply.error().type();
            if (type == QDBusError::ServiceUnknown || type == QDBusError::UnknownObject
                || type == QDBusError::UnknownInterface)
                emit failed(tr("The desktop's file chooser (xdg-desktop-portal) is not available."),
                            wasSave);
            else
                emit failed(tr("The file chooser failed: %1").arg(reply.error().message()),
                            wasSave);
            return;
        }

        const QString actualPath = reply.value().path();
        if (actualPath != m_pendingPath) {
            m_bus.disconnect(
                PortalService, m_pendingPath,
                QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
                this, SLOT(handleResponse(uint,QVariantMap)));
            if (!connectToRequestPath(actualPath)) {
                const bool wasSave = m_pendingAction == Action::Save;
                closePendingRequest();
                clearPending();
                emit failed(tr("Could not listen for the file chooser's answer."), wasSave);
            }
        }
    });
}

void PortalFilePicker::handleResponse(uint response, const QVariantMap &results) {
    const Action action = m_pendingAction;
    clearPending();
    const QStringList uris = results.value(QStringLiteral("uris")).toStringList();
    if (response != 0 || uris.isEmpty()) {
        emit cancelled(action == Action::Save);
        return;
    }

    const QUrl url(uris.first());
    if (action == Action::Open)
        emit openSelected(url);
    else if (action == Action::Save)
        emit saveSelected(url);
    else if (action == Action::Folder)
        emit folderSelected(url);
}

void PortalFilePicker::clearPending() {
    if (m_pendingWatcher) {
        m_pendingWatcher->deleteLater();
        m_pendingWatcher = nullptr;
    }
    if (!m_pendingPath.isEmpty()) {
        m_bus.disconnect(
            PortalService, m_pendingPath,
            QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
            this, SLOT(handleResponse(uint,QVariantMap)));
    }
    m_pendingPath.clear();
    m_pendingAction = Action::None;
}
