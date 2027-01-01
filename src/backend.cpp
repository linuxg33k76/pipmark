#include "backend.h"

#include <QClipboard>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QMimeData>
#include <QQuickTextDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QTextList>
#include <QTextListFormat>
#include <cmath>

#include "filepicker.h"
#include "foldermanager.h"
#include "markdownhighlighter.h"
#include "portalfilepicker.h"
#include "proofreader.h"
#include "theme.h"
#include "updatemanager.h"

namespace {

PipPalette makeGreenPalette() {
    PipPalette p;
    p.id = QStringLiteral("green");
    p.label = QStringLiteral("PIP GREEN");
    p.screenBg = QColor(QStringLiteral("#041007"));
    p.surfaceBg = QColor(QStringLiteral("#08210E"));
    p.bezelBg = QColor(QStringLiteral("#0C120E"));
    p.fg = QColor(QStringLiteral("#18F246"));
    p.fgBright = QColor(QStringLiteral("#85FF9D"));
    p.fgDim = QColor(QStringLiteral("#14A834"));
    p.border = QColor(QStringLiteral("#197A2E"));
    p.borderBright = QColor(QStringLiteral("#1EFF52"));
    p.selectionBg = QColor(QStringLiteral("#165924"));
    p.accent = QColor(QStringLiteral("#FFC145"));
    p.accentFg = QColor(QStringLiteral("#09110A"));
    p.error = QColor(QStringLiteral("#FF6B6B"));
    p.onError = QColor(QStringLiteral("#140404"));
    p.warning = QColor(QStringLiteral("#FFC145"));
    p.success = QColor(QStringLiteral("#18F246"));
    p.codeBg = QColor(QStringLiteral("#06190B"));
    p.light = false;
    return p;
}

PipPalette makeAmberPalette() {
    PipPalette p;
    p.id = QStringLiteral("amber");
    p.label = QStringLiteral("NV AMBER");
    p.screenBg = QColor(QStringLiteral("#110A02"));
    p.surfaceBg = QColor(QStringLiteral("#231505"));
    p.bezelBg = QColor(QStringLiteral("#14100B"));
    p.fg = QColor(QStringLiteral("#FFB642"));
    p.fgBright = QColor(QStringLiteral("#FFE09E"));
    p.fgDim = QColor(QStringLiteral("#C2801E"));
    p.border = QColor(QStringLiteral("#8F5A14"));
    p.borderBright = QColor(QStringLiteral("#FFC461"));
    p.selectionBg = QColor(QStringLiteral("#57360A"));
    p.accent = QColor(QStringLiteral("#6BF298"));
    p.accentFg = QColor(QStringLiteral("#110A02"));
    p.error = QColor(QStringLiteral("#FF6E6E"));
    p.onError = QColor(QStringLiteral("#140404"));
    p.warning = QColor(QStringLiteral("#FFD166"));
    p.success = QColor(QStringLiteral("#6BF298"));
    p.codeBg = QColor(QStringLiteral("#1A1004"));
    p.light = false;
    return p;
}

PipPalette makeBluePalette() {
    PipPalette p;
    p.id = QStringLiteral("blue");
    p.label = QStringLiteral("VAULT BLUE");
    p.screenBg = QColor(QStringLiteral("#030D14"));
    p.surfaceBg = QColor(QStringLiteral("#071D2B"));
    p.bezelBg = QColor(QStringLiteral("#0A1014"));
    p.fg = QColor(QStringLiteral("#4AD4FF"));
    p.fgBright = QColor(QStringLiteral("#B5EDFF"));
    p.fgDim = QColor(QStringLiteral("#339BB8"));
    p.border = QColor(QStringLiteral("#22758F"));
    p.borderBright = QColor(QStringLiteral("#66DCFF"));
    p.selectionBg = QColor(QStringLiteral("#0F4659"));
    p.accent = QColor(QStringLiteral("#FFD166"));
    p.accentFg = QColor(QStringLiteral("#030D14"));
    p.error = QColor(QStringLiteral("#FF6E6E"));
    p.onError = QColor(QStringLiteral("#140404"));
    p.warning = QColor(QStringLiteral("#FFD166"));
    p.success = QColor(QStringLiteral("#5CE6A0"));
    p.codeBg = QColor(QStringLiteral("#051520"));
    p.light = false;
    return p;
}

PipPalette makeWhitePalette() {
    PipPalette p;
    p.id = QStringLiteral("white");
    p.label = QStringLiteral("CRT WHITE");
    p.screenBg = QColor(QStringLiteral("#0A0D0B"));
    p.surfaceBg = QColor(QStringLiteral("#151B17"));
    p.bezelBg = QColor(QStringLiteral("#0F1210"));
    p.fg = QColor(QStringLiteral("#DCEEE0"));
    p.fgBright = QColor(QStringLiteral("#FFFFFF"));
    p.fgDim = QColor(QStringLiteral("#8CA391"));
    p.border = QColor(QStringLiteral("#586E5D"));
    p.borderBright = QColor(QStringLiteral("#CBE3D0"));
    p.selectionBg = QColor(QStringLiteral("#304235"));
    p.accent = QColor(QStringLiteral("#FFB642"));
    p.accentFg = QColor(QStringLiteral("#0A0D0B"));
    p.error = QColor(QStringLiteral("#FF7575"));
    p.onError = QColor(QStringLiteral("#140404"));
    p.warning = QColor(QStringLiteral("#FFB642"));
    p.success = QColor(QStringLiteral("#73E69A"));
    p.codeBg = QColor(QStringLiteral("#101512"));
    p.light = false;
    return p;
}

PipPalette makeOmarchyPalette(const Theme *theme) {
    if (!theme)
        return makeGreenPalette();
    PipPalette p;
    p.id = QStringLiteral("omarchy");
    p.label = QStringLiteral("OMARCHY");
    p.screenBg = theme->background();
    p.fg = theme->foreground();
    p.accent = theme->accent();
    p.accentFg = theme->accentForeground();
    p.light = theme->light();
    p.surfaceBg = p.light ? p.screenBg.darker(106) : p.screenBg.lighter(135);
    p.bezelBg = p.light ? p.screenBg.darker(114) : p.screenBg.darker(135);
    p.fgBright = p.light ? p.fg.darker(130) : p.fg.lighter(120);
    p.fgDim = p.light ? p.fg.lighter(145) : p.fg.darker(135);
    p.border = p.light ? p.fg.lighter(185) : p.fg.darker(190);
    p.borderBright = p.accent;
    const QColor themeRed = theme->colors().value(QStringLiteral("red")).value<QColor>();
    const QColor themeYellow = theme->colors().value(QStringLiteral("yellow")).value<QColor>();
    const QColor themeGreen = theme->colors().value(QStringLiteral("green")).value<QColor>();
    p.error = themeRed.isValid() ? themeRed : QColor(p.light ? QStringLiteral("#C92A2A") : QStringLiteral("#FF6B6B"));
    p.onError = p.error.lightnessF() > 0.55 ? QColor(QStringLiteral("#140404")) : QColor(QStringLiteral("#FFFFFF"));
    p.warning = themeYellow.isValid() ? themeYellow : QColor(p.light ? QStringLiteral("#0B7285") : p.accent.name());
    p.success = themeGreen.isValid() ? themeGreen : QColor(p.light ? QStringLiteral("#2B8A3E") : QStringLiteral("#5CE6A0"));
    const QColor sel = theme->colors().value(QStringLiteral("selection")).value<QColor>();
    p.selectionBg = sel.isValid() ? sel : (p.light ? p.accent.lighter(165) : p.accent.darker(280));
    p.codeBg = p.light ? p.screenBg.darker(108) : p.screenBg.lighter(122);
    return p;
}

QStringList paletteOrder() {
    return {QStringLiteral("omarchy"), QStringLiteral("green"), QStringLiteral("amber"),
            QStringLiteral("blue"), QStringLiteral("white")};
}

void expandToLineRange(const QString &text, int selStart, int selEnd, int *lineStart, int *lineEnd) {
    int start = qBound(0, selStart, text.size());
    int end = qBound(start, selEnd, text.size());
    int ls = text.lastIndexOf(QChar('\n'), start > 0 ? start - 1 : 0);
    if (start == 0 || ls < 0)
        ls = 0;
    else
        ls += 1;

    int le = end;
    if (le > ls && le <= text.size() && text.at(le - 1) == QChar('\n'))
        le -= 1;
    int nextNl = text.indexOf(QChar('\n'), le);
    if (nextNl < 0)
        le = text.size();
    else
        le = nextNl;

    *lineStart = ls;
    *lineEnd = le;
}

QVariantMap makeEdit(int start, int end, const QString &replacement, int selStart, int selEnd) {
    return {
        {QStringLiteral("start"), start},
        {QStringLiteral("end"), end},
        {QStringLiteral("replacement"), replacement},
        {QStringLiteral("selStart"), selStart},
        {QStringLiteral("selEnd"), selEnd},
    };
}

QVariantMap wrapOrToggle(const QString &text, int selStart, int selEnd,
                         const QString &prefix, const QString &suffix,
                         const QString &placeholder) {
    const int s = qBound(0, qMin(selStart, selEnd), text.size());
    const int e = qBound(s, qMax(selStart, selEnd), text.size());
    const QString selected = text.mid(s, e - s);
    const int pLen = prefix.size();
    const int xLen = suffix.size();

    // Unwrap if the markers sit directly outside the selection.
    if (s >= pLen && e + xLen <= text.size()
        && text.mid(s - pLen, pLen) == prefix
        && text.mid(e, xLen) == suffix) {
        return makeEdit(s - pLen, e + xLen, selected, s - pLen, s - pLen + selected.size());
    }
    // Unwrap if the selection itself includes the markers.
    if (selected.size() >= pLen + xLen
        && selected.startsWith(prefix) && selected.endsWith(suffix)) {
        const QString inner = selected.mid(pLen, selected.size() - pLen - xLen);
        return makeEdit(s, e, inner, s, s + inner.size());
    }

    if (selected.isEmpty()) {
        const QString rep = prefix + placeholder + suffix;
        return makeEdit(s, e, rep, s + pLen, s + pLen + placeholder.size());
    }
    const QString rep = prefix + selected + suffix;
    return makeEdit(s, e, rep, s + pLen, s + pLen + selected.size());
}

QVariantMap toggleHeading(const QString &text, int selStart, int selEnd, int level) {
    int ls = 0, le = 0;
    expandToLineRange(text, selStart, selEnd, &ls, &le);
    const QString block = text.mid(ls, le - ls);
    const QString targetPrefix = QString(level, QChar('#')) + QChar(' ');
    static const QRegularExpression existingRe(QStringLiteral("^#{1,6}\\s+"));

    QStringList lines = block.split(QChar('\n'));
    bool allHaveTarget = !lines.isEmpty();
    for (const QString &l : lines) {
        if (!l.startsWith(targetPrefix)) {
            allHaveTarget = false;
            break;
        }
    }

    for (QString &l : lines) {
        if (allHaveTarget) {
            l.remove(0, targetPrefix.size());
        } else {
            l.remove(existingRe);
            l.prepend(targetPrefix);
        }
    }
    const QString rep = lines.join(QChar('\n'));
    return makeEdit(ls, le, rep, ls + rep.size(), ls + rep.size());
}

QVariantMap toggleLinePrefix(const QString &text, int selStart, int selEnd,
                             const QString &prefix, const QRegularExpression &stripRe,
                             bool numbered = false) {
    int ls = 0, le = 0;
    expandToLineRange(text, selStart, selEnd, &ls, &le);
    const QString block = text.mid(ls, le - ls);
    QStringList lines = block.split(QChar('\n'));

    bool allMatch = true;
    int nonEmpty = 0;
    for (const QString &l : lines) {
        if (l.trimmed().isEmpty())
            continue;
        ++nonEmpty;
        if (!stripRe.match(l).hasMatch()) {
            allMatch = false;
            break;
        }
    }
    if (nonEmpty == 0)
        allMatch = false;

    int num = 1;
    for (QString &l : lines) {
        if (l.trimmed().isEmpty() && lines.size() > 1)
            continue;
        if (allMatch) {
            l.remove(stripRe);
        } else {
            if (!stripRe.match(l).hasMatch()) {
                l.prepend(numbered ? QStringLiteral("%1. ").arg(num++) : prefix);
            } else if (numbered) {
                ++num;
            }
        }
    }
    const QString rep = lines.join(QChar('\n'));
    return makeEdit(ls, le, rep, ls, ls + rep.size());
}

} // namespace

Backend::Backend(Theme *theme, FilePicker *filePicker, bool persistSettings, QObject *parent,
                 Proofreader *proofreader)
    : QObject(parent)
    , m_theme(theme)
    , m_filePicker(filePicker)
    , m_proofreader(proofreader)
    , m_folderManager(new FolderManager(this))
    , m_updateManager(new UpdateManager({}, {}, this))
    , m_persistSettings(persistSettings) {
    if (!m_filePicker)
        m_filePicker = new PortalFilePicker(this);
    if (!m_proofreader)
        m_proofreader = new Proofreader({}, {}, this);

    connect(m_filePicker, &FilePicker::openSelected, this, [this](const QUrl &url) {
        if (url.isLocalFile())
            openPath(url.toLocalFile());
    });
    connect(m_filePicker, &FilePicker::saveSelected, this, [this](const QUrl &url) {
        if (url.isLocalFile())
            saveToPath(url.toLocalFile());
    });
    connect(m_filePicker, &FilePicker::folderSelected, this, [this](const QUrl &url) {
        if (!url.isLocalFile())
            return;
        if (m_folderPickerPurpose == FolderPickerPurpose::WorkspaceFolder)
            openFolderPath(url.toLocalFile());
        else if (m_folderPickerPurpose == FolderPickerPurpose::AssetsFolder)
            emit assetsFolderPicked(url.toLocalFile());
        else
            setDefaultSaveDir(url.toLocalFile());
    });
    connect(m_folderManager, &FolderManager::statusNotice, this, &Backend::setStatus);
    connect(m_updateManager, &UpdateManager::statusNotice, this, &Backend::setStatus);
    connect(m_folderManager, &FolderManager::gitPullSucceeded, this, [this](const QString &repoRoot) {
        if (m_filePath.isEmpty())
            return;
        const QString cleanFile = QDir::cleanPath(m_filePath);
        if (!cleanFile.startsWith(QDir::cleanPath(repoRoot) + QLatin1Char('/')))
            return;
        if (modified()) {
            setStatus(tr("Git pull complete (unsaved edits kept in open file)"));
            return;
        }
        QFile file(m_filePath);
        if (!file.open(QIODevice::ReadOnly))
            return;
        QString contents = QString::fromUtf8(file.readAll());
        contents.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
        contents.replace(QChar('\r'), QChar('\n'));
        if (contents != m_text) {
            m_text = contents;
            m_savedText = contents;
            emit textChanged();
            emit documentReplaced();
            recomputeStats();
            recomputePreview();
            if (m_proofreader)
                m_proofreader->checkNow(m_text);
            setStatus(tr("Reloaded %1 after git pull").arg(fileName()));
        }
    });
    connect(m_filePicker, &FilePicker::failed, this, [this](const QString &msg, bool) {
        setStatus(msg, true);
    });

    if (m_theme) {
        connect(m_theme, &Theme::changed, this, [this] {
            if (m_paletteId == QStringLiteral("omarchy"))
                refreshPalette();
        });
    }

    m_statusTimer.setSingleShot(true);
    m_statusTimer.setInterval(4500);
    connect(&m_statusTimer, &QTimer::timeout, this, &Backend::clearStatus);

    m_autosaveTimer.setSingleShot(true);
    connect(&m_autosaveTimer, &QTimer::timeout, this, &Backend::performAutosave);

    loadSettings();
    m_proofreader->setSpellCheckEnabled(m_spellCheckEnabled);
    m_proofreader->setGrammarCheckEnabled(m_grammarCheckEnabled);
    connect(m_proofreader, &Proofreader::issuesChanged, this, [this] {
        if (m_highlighter)
            m_highlighter->setProofIssues(m_proofreader->issues());
        emit proofChanged();
    });
    connect(m_proofreader, &Proofreader::checkingChanged, this, &Backend::proofChanged);
    connect(m_proofreader, &Proofreader::userDictionaryChanged, this, &Backend::dictionaryChanged);
    connect(m_proofreader, &Proofreader::statusNotice, this, &Backend::setStatus);

    m_autosaveTimer.setInterval(m_autosaveDelaySeconds * 1000);
    refreshPalette();
    if (m_loadDemoOnStartup) {
        loadSampleDocument();
    } else {
        m_filePath.clear();
        m_defaultFileName = defaultNewFileName();
        m_text.clear();
        m_savedText.clear();
        m_lastModified = false;
        recomputeStats();
        recomputePreview();
    }

    if (m_persistSettings && m_autoUpdateCheckEnabled && m_updateManager->available()) {
        QTimer::singleShot(3000, this, [this] {
            if (m_autoUpdateCheckEnabled && m_updateManager)
                m_updateManager->checkForUpdates(true);
        });
    }
}

Backend::~Backend() = default;

QString Backend::defaultNewFileName(const QDateTime &timestamp) {
    return timestamp.toString(QStringLiteral("yyyy-MM-dd_HHmmss")) + QStringLiteral(".md");
}

QString Backend::defaultSaveDirectoryPath() {
    return QDir::home().filePath(QStringLiteral("PipMark3000"));
}

QString Backend::expandDirectoryPath(const QString &rawPath) {
    QString path = rawPath.trimmed();
    if (path.isEmpty())
        return defaultSaveDirectoryPath();
    if (path == QStringLiteral("~"))
        return QDir::homePath();
    if (path.startsWith(QStringLiteral("~/")))
        path = QDir::homePath() + path.mid(1);
    QFileInfo fi(path);
    if (fi.isRelative())
        path = QDir::home().filePath(path);
    return QDir::cleanPath(path);
}

QString Backend::defaultSaveDirDisplay() const {
    const QString home = QDir::homePath();
    if (m_defaultSaveDir == home)
        return QStringLiteral("~");
    if (m_defaultSaveDir.startsWith(home + QLatin1Char('/')))
        return QStringLiteral("~/") + m_defaultSaveDir.mid(home.size() + 1);
    return m_defaultSaveDir;
}

QString Backend::fileName() const {
    if (m_filePath.isEmpty())
        return m_defaultFileName.isEmpty() ? defaultNewFileName() : m_defaultFileName;
    return QFileInfo(m_filePath).fileName();
}

QVariantMap Backend::paletteMap() const {
    return {
        {QStringLiteral("id"), m_palette.id},
        {QStringLiteral("label"), m_palette.label},
        {QStringLiteral("screenBg"), m_palette.screenBg},
        {QStringLiteral("surfaceBg"), m_palette.surfaceBg},
        {QStringLiteral("bezelBg"), m_palette.bezelBg},
        {QStringLiteral("fg"), m_palette.fg},
        {QStringLiteral("fgBright"), m_palette.fgBright},
        {QStringLiteral("fgDim"), m_palette.fgDim},
        {QStringLiteral("border"), m_palette.border},
        {QStringLiteral("borderBright"), m_palette.borderBright},
        {QStringLiteral("selectionBg"), m_palette.selectionBg},
        {QStringLiteral("accent"), m_palette.accent},
        {QStringLiteral("accentFg"), m_palette.accentFg},
        {QStringLiteral("error"), m_palette.error},
        {QStringLiteral("onError"), m_palette.onError},
        {QStringLiteral("warning"), m_palette.warning},
        {QStringLiteral("success"), m_palette.success},
        {QStringLiteral("codeBg"), m_palette.codeBg},
        {QStringLiteral("light"), m_palette.light},
    };
}

void Backend::setCursorLine(int line) {
    line = qMax(1, line);
    if (m_cursorLine == line)
        return;
    m_cursorLine = line;
    emit cursorChanged();
}

void Backend::setCursorColumn(int column) {
    column = qMax(1, column);
    if (m_cursorColumn == column)
        return;
    m_cursorColumn = column;
    emit cursorChanged();
}

void Backend::setViewMode(int mode) {
    mode = qBound(0, mode, 2);
    if (m_viewMode == mode)
        return;
    m_viewMode = mode;
    emit viewModeChanged();
    saveSettings();
}

void Backend::setPaletteId(const QString &id) {
    const QString target = paletteOrder().contains(id) ? id : QStringLiteral("omarchy");
    if (m_paletteId == target)
        return;
    m_paletteId = target;
    refreshPalette();
    saveSettings();
    setStatus(tr("Phosphor: %1").arg(m_palette.label));
}

void Backend::cyclePalette() {
    const QStringList order = paletteOrder();
    const int idx = order.indexOf(m_paletteId);
    setPaletteId(order[(idx + 1) % order.size()]);
}

void Backend::setScanlinesEnabled(bool enabled) {
    if (m_scanlinesEnabled == enabled)
        return;
    m_scanlinesEnabled = enabled;
    emit settingsChanged();
    saveSettings();
    setStatus(enabled ? tr("CRT scanlines enabled") : tr("CRT scanlines disabled"));
}

void Backend::setScrollSyncEnabled(bool enabled) {
    if (m_scrollSyncEnabled == enabled)
        return;
    m_scrollSyncEnabled = enabled;
    emit settingsChanged();
    saveSettings();
}

void Backend::setScrollSpeed(double multiplier) {
    // Round to tenths so stepper increments avoid floating-point drift.
    multiplier = qBound(0.5, std::round(multiplier * 10.0) / 10.0, 5.0);
    if (qFuzzyCompare(m_scrollSpeed, multiplier))
        return;
    m_scrollSpeed = multiplier;
    emit settingsChanged();
    saveSettings();
    setStatus(tr("Scroll speed: %1x").arg(QString::number(m_scrollSpeed, 'f', 1)));
}

void Backend::setReducedMotion(bool enabled) {
    if (m_reducedMotion == enabled)
        return;
    m_reducedMotion = enabled;
    emit settingsChanged();
    saveSettings();
    setStatus(enabled ? tr("Reduced motion enabled") : tr("Reduced motion disabled"));
}

void Backend::setWindowWidth(int width) {
    width = qMax(720, width);
    if (m_windowWidth == width)
        return;
    m_windowWidth = width;
    saveSettings();
}

void Backend::setWindowHeight(int height) {
    height = qMax(460, height);
    if (m_windowHeight == height)
        return;
    m_windowHeight = height;
    saveSettings();
}

void Backend::setSplitRatio(double ratio) {
    ratio = qBound(0.25, ratio, 0.75);
    if (qAbs(m_splitRatio - ratio) < 0.005)
        return;
    m_splitRatio = ratio;
    emit settingsChanged();
    saveSettings();
}

void Backend::setFontSize(int size) {
    size = qBound(10, size, 28);
    if (m_fontSize == size)
        return;
    m_fontSize = size;
    emit settingsChanged();
    recomputePreview();
    saveSettings();
}

void Backend::setAutosaveEnabled(bool enabled) {
    if (m_autosaveEnabled == enabled)
        return;
    m_autosaveEnabled = enabled;
    emit settingsChanged();
    saveSettings();
    if (enabled) {
        scheduleAutosave();
        setStatus(tr("Autosave enabled (%1s)").arg(m_autosaveDelaySeconds));
    } else {
        m_autosaveTimer.stop();
        setStatus(tr("Autosave disabled"));
    }
}

void Backend::setAutosaveDelaySeconds(int seconds) {
    seconds = qBound(1, seconds, 300);
    if (m_autosaveDelaySeconds == seconds)
        return;
    m_autosaveDelaySeconds = seconds;
    m_autosaveTimer.setInterval(m_autosaveDelaySeconds * 1000);
    emit settingsChanged();
    saveSettings();
    if (m_autosaveTimer.isActive())
        scheduleAutosave();
    setStatus(tr("Autosave delay: %1s").arg(m_autosaveDelaySeconds));
}

namespace {

bool ensureSaveDirectoryReady(const QString &resolved, QString *errorOut) {
    const QFileInfo fi(resolved);
    if (fi.exists()) {
        if (!fi.isDir()) {
            if (errorOut)
                *errorOut = Backend::tr("Path is a file, not a folder: %1").arg(resolved);
            return false;
        }
        if (!fi.isWritable()) {
            if (errorOut)
                *errorOut = Backend::tr("Folder is not writable: %1").arg(resolved);
            return false;
        }
        return true;
    }
    QDir dir(resolved);
    if (!dir.mkpath(QStringLiteral("."))) {
        if (errorOut)
            *errorOut = Backend::tr("Could not create folder: %1").arg(resolved);
        return false;
    }
    return true;
}

} // namespace

void Backend::setDefaultSaveDir(const QString &path) {
    validateAndSetDefaultSaveDir(path);
}

QVariantMap Backend::validateAndSetDefaultSaveDir(const QString &path) {
    const QString resolved = expandDirectoryPath(path);
    QString err;
    if (!ensureSaveDirectoryReady(resolved, &err)) {
        setStatus(err, true);
        return {
            {QStringLiteral("ok"), false},
            {QStringLiteral("error"), err},
            {QStringLiteral("path"), m_defaultSaveDir},
            {QStringLiteral("display"), defaultSaveDirDisplay()},
        };
    }

    if (m_defaultSaveDir != resolved) {
        m_defaultSaveDir = resolved;
        emit settingsChanged();
        saveSettings();
        setStatus(tr("Default save folder: %1").arg(defaultSaveDirDisplay()));
    }
    return {
        {QStringLiteral("ok"), true},
        {QStringLiteral("error"), QString()},
        {QStringLiteral("path"), m_defaultSaveDir},
        {QStringLiteral("display"), defaultSaveDirDisplay()},
    };
}

void Backend::requestChooseSaveDir() {
    m_folderPickerPurpose = FolderPickerPurpose::DefaultSaveDir;
    QString err;
    if (!ensureSaveDirectoryReady(m_defaultSaveDir, &err))
        setStatus(err, true);
    m_filePicker->openFolder(m_defaultSaveDir);
}

QObject *Backend::folderManagerObject() const {
    return m_folderManager;
}

QObject *Backend::updateManagerObject() const {
    return m_updateManager;
}

void Backend::setAutoUpdateCheckEnabled(bool enabled) {
    if (m_autoUpdateCheckEnabled == enabled)
        return;
    m_autoUpdateCheckEnabled = enabled;
    emit settingsChanged();
    saveSettings();
}

void Backend::setLoadDemoOnStartup(bool enabled) {
    if (m_loadDemoOnStartup == enabled)
        return;
    m_loadDemoOnStartup = enabled;
    emit settingsChanged();
    saveSettings();
}

void Backend::setLeftNavVisible(bool visible) {
    if (m_leftNavVisible == visible)
        return;
    m_leftNavVisible = visible;
    emit leftNavChanged();
    saveSettings();
}

void Backend::setLeftNavWidth(int width) {
    width = qBound(180, width, 420);
    if (m_leftNavWidth == width)
        return;
    m_leftNavWidth = width;
    emit leftNavChanged();
    saveSettings();
}

void Backend::requestOpenFolder() {
    m_folderPickerPurpose = FolderPickerPurpose::WorkspaceFolder;
    QString start = m_folderManager->hasFolder()
        ? m_folderManager->rootPath()
        : (m_filePath.isEmpty() ? m_defaultSaveDir : QFileInfo(m_filePath).absolutePath());
    if (!QDir(start).exists())
        start = QDir::homePath();
    m_filePicker->openFolder(start);
}

bool Backend::openFolderPath(const QString &path) {
    if (!m_folderManager->openFolder(path))
        return false;
    m_leftNavVisible = true;
    emit leftNavChanged();
    saveSettings();
    return true;
}

bool Backend::isTextFilePath(const QString &path) const {
    return FolderManager::isTextFile(path);
}

void Backend::notifyStatus(const QString &message, bool isError) {
    setStatus(message, isError);
}

void Backend::resetDefaultSaveDir() {
    setDefaultSaveDir(defaultSaveDirectoryPath());
}

void Backend::setAutosavePaused(bool paused) {
    if (m_autosavePaused == paused)
        return;
    m_autosavePaused = paused;
    if (paused)
        m_autosaveTimer.stop();
    else
        scheduleAutosave();
    if (m_proofreader)
        m_proofreader->scheduleCheck(m_text);
}

void Backend::setPreviewWidth(int width) {
    // Quantize to 20px steps so dragging the split divider stays smooth.
    const int clamped = qMax(180, (width / 20) * 20);
    if (m_previewWidth == clamped)
        return;
    m_previewWidth = clamped;
    emit settingsChanged();
    recomputePreview();
}

bool Backend::hunspellAvailable() const {
    return m_proofreader && m_proofreader->hunspellAvailable();
}

QString Backend::dictionaryError() const {
    return m_proofreader ? m_proofreader->dictionaryError() : QString();
}

QVariantList Backend::proofIssues() const {
    return m_proofreader ? m_proofreader->issuesAsVariantList() : QVariantList();
}

int Backend::proofIssueCount() const {
    return m_proofreader ? m_proofreader->issues().size() : 0;
}

int Backend::spellingIssueCount() const {
    return m_proofreader ? m_proofreader->spellingIssueCount() : 0;
}

int Backend::grammarIssueCount() const {
    return m_proofreader ? m_proofreader->grammarIssueCount() : 0;
}

bool Backend::proofChecking() const {
    return m_proofreader && m_proofreader->isChecking();
}

QStringList Backend::userDictionary() const {
    return m_proofreader ? m_proofreader->userDictionary() : QStringList();
}

int Backend::userDictionaryCount() const {
    return m_proofreader ? m_proofreader->userDictionary().size() : 0;
}

QString Backend::userDictionaryPath() const {
    return m_proofreader ? m_proofreader->userDictionaryPath() : QString();
}

void Backend::setSpellCheckEnabled(bool enabled) {
    if (m_spellCheckEnabled == enabled)
        return;
    m_spellCheckEnabled = enabled;
    emit settingsChanged();
    saveSettings();
    if (m_proofreader)
        m_proofreader->setSpellCheckEnabled(enabled);
    setStatus(enabled ? tr("Spell check enabled") : tr("Spell check disabled"));
}

void Backend::setGrammarCheckEnabled(bool enabled) {
    if (m_grammarCheckEnabled == enabled)
        return;
    m_grammarCheckEnabled = enabled;
    emit settingsChanged();
    saveSettings();
    if (m_proofreader)
        m_proofreader->setGrammarCheckEnabled(enabled);
    setStatus(enabled ? tr("Grammar check enabled") : tr("Grammar check disabled"));
}

QVariantMap Backend::proofIssueAt(int pos) const {
    return m_proofreader ? m_proofreader->issueAtPosition(pos) : QVariantMap{{QStringLiteral("found"), false}};
}

bool Backend::addWordToDictionary(const QString &word) {
    return m_proofreader ? m_proofreader->addWord(word) : false;
}

bool Backend::removeWordFromDictionary(const QString &word) {
    return m_proofreader ? m_proofreader->removeWord(word) : false;
}

void Backend::ignoreWordForSession(const QString &word) {
    if (m_proofreader)
        m_proofreader->ignoreForSession(word);
}

void Backend::checkProofreadingNow() {
    if (m_proofreader)
        m_proofreader->checkNow(m_text);
}

void Backend::scheduleAutosave() {
    if (!m_autosaveEnabled || m_autosavePaused || m_filePath.isEmpty() || !modified()) {
        m_autosaveTimer.stop();
        return;
    }
    m_autosaveTimer.start(m_autosaveDelaySeconds * 1000);
}

void Backend::performAutosave() {
    if (!m_autosaveEnabled || m_autosavePaused || m_filePath.isEmpty() || !modified())
        return;
    emit autosaveTriggered();
    saveToPath(m_filePath, true);
}

void Backend::zoomIn() {
    setFontSize(m_fontSize + 1);
}

void Backend::zoomOut() {
    setFontSize(m_fontSize - 1);
}

void Backend::zoomReset() {
    setFontSize(14);
}

QString Backend::normalizeRawText(const QString &rawText) {
    QString out = rawText;
    out.replace(QChar::ParagraphSeparator, QChar('\n'));
    return out;
}

void Backend::updateTextFromEditor(const QString &rawText) {
    const QString normalized = normalizeRawText(rawText);
    if (m_text == normalized)
        return;
    m_text = normalized;
    emit textChanged();
    recomputeStats();
    recomputePreview();
    if (modified() != m_lastModified) {
        m_lastModified = modified();
        emit modifiedChanged();
    }
    scheduleAutosave();
    if (m_proofreader)
        m_proofreader->scheduleCheck(m_text);
}

namespace {

constexpr int kMaxPastedImageDimension = 1920;

QString hexColor(const QColor &c) {
    return c.name(QColor::HexRgb);
}

QString sanitizeFileStem(const QString &stem) {
    QString out = stem.trimmed().toLower();
    out.replace(QRegularExpression(QStringLiteral("[^a-z0-9_-]+")), QStringLiteral("-"));
    out.remove(QRegularExpression(QStringLiteral("^-+|-+$")));
    if (out.isEmpty())
        out = QStringLiteral("image");
    if (out.size() > 48)
        out.truncate(48);
    return out;
}

QString localPathFromUrlOrPath(const QString &pathOrUrl) {
    const QString trimmed = pathOrUrl.trimmed();
    if (trimmed.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QUrl url(trimmed);
        return url.isLocalFile() ? url.toLocalFile() : QString();
    }
    return trimmed;
}

QImage readClipboardImage(const QClipboard *cb) {
    if (!cb)
        return {};
    const QMimeData *mime = cb->mimeData();
    if (mime) {
        if (mime->hasImage()) {
            QImage img = qvariant_cast<QImage>(mime->imageData());
            if (!img.isNull())
                return img;
        }
        // Wayland compositors frequently expose raw image/* MIME formats without hasImage().
        const QStringList preferredFormats{
            QStringLiteral("image/png"),
            QStringLiteral("image/jpeg"),
            QStringLiteral("image/webp"),
            QStringLiteral("image/gif"),
            QStringLiteral("image/bmp"),
        };
        for (const QString &fmt : preferredFormats) {
            if (mime->hasFormat(fmt)) {
                QImage img = QImage::fromData(mime->data(fmt));
                if (!img.isNull())
                    return img;
            }
        }
        for (const QString &fmt : mime->formats()) {
            if (fmt.startsWith(QLatin1String("image/"))) {
                QImage img = QImage::fromData(mime->data(fmt));
                if (!img.isNull())
                    return img;
            }
        }
    }
    const QImage direct = cb->image();
    return direct.isNull() ? QImage() : direct;
}

void insertImageIntoTextDocument(QTextDocument *td, int cursorPosition, const QString &absPath,
                                 const QString &alt, int maxImageWidth) {
    if (!td)
        return;
    const int maxPos = td->characterCount() > 0 ? td->characterCount() - 1 : 0;
    const int pos = (cursorPosition >= 0 && cursorPosition <= maxPos) ? cursorPosition : maxPos;
    QTextCursor cursor(td);
    cursor.setPosition(pos);

    QImageReader reader(absPath);
    reader.setAutoTransform(true);
    const QSize sz = reader.size();
    QTextImageFormat imgFmt;
    imgFmt.setName(QUrl::fromLocalFile(absPath).toString(QUrl::FullyEncoded));
    imgFmt.setProperty(QTextFormat::ImageAltText, alt);
    imgFmt.setProperty(QTextFormat::ImageTitle, alt);
    if (sz.isValid() && sz.width() > 0 && sz.height() > 0) {
        int w = sz.width();
        int h = sz.height();
        const int maxW = qMax(120, maxImageWidth);
        if (w > maxW) {
            h = qMax(1, qRound(static_cast<double>(h) * maxW / w));
            w = maxW;
        }
        imgFmt.setWidth(w);
        imgFmt.setHeight(h);
    } else if (maxImageWidth > 0) {
        imgFmt.setWidth(qMax(120, maxImageWidth));
    }

    if (pos > 0 && td->characterAt(pos - 1) != QChar::ParagraphSeparator)
        cursor.insertBlock();
    cursor.insertImage(imgFmt);
    cursor.insertBlock();
}

} // namespace

namespace {

QString resolveRepoAssetsDir(const QString &repoRoot) {
    const QDir root(repoRoot);
    const QString lower = root.filePath(QStringLiteral("assets"));
    if (QFileInfo(lower).isDir())
        return QDir::cleanPath(lower);
    const QString upper = root.filePath(QStringLiteral("Assets"));
    if (QFileInfo(upper).isDir())
        return QDir::cleanPath(upper);
    // Default to lowercase `assets` inside git repositories (matches ~/Journals/private-journal-2027).
    return QDir::cleanPath(lower);
}

// Extracts YYYY/MM from a dated entry filename (e.g. 2027-01-01-0815.md) or
// an enclosing entries/YYYY/MM/ directory path; falls back to the current date.
QString resolveEntryYearMonthSubdir(const QString &filePath) {
    if (!filePath.isEmpty()) {
        const QString base = QFileInfo(filePath).completeBaseName();
        static const QRegularExpression fileDateRe(QStringLiteral("^(\\d{4})-(\\d{2})-\\d{2}"));
        if (const auto m = fileDateRe.match(base); m.hasMatch())
            return m.captured(1) + QLatin1Char('/') + m.captured(2);

        const QString norm = QDir::fromNativeSeparators(filePath);
        static const QRegularExpression dirDateRe(QStringLiteral("/entries/(\\d{4})/(\\d{2})(?:/|$)"));
        if (const auto dm = dirDateRe.match(norm); dm.hasMatch())
            return dm.captured(1) + QLatin1Char('/') + dm.captured(2);
    }
    return QDateTime::currentDateTime().toString(QStringLiteral("yyyy/MM"));
}

// Returns the dated entry stem (e.g. "2027-01-01-0815") if the open file is a
// journal entry so attached photos match their entry name (2027-01-01-0815-1.jpg).
QString datedEntryStem(const QString &filePath) {
    if (filePath.isEmpty())
        return {};
    const QString base = QFileInfo(filePath).completeBaseName();
    static const QRegularExpression entryDateRe(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}(?:[-_]\\d{4,6})?$"));
    return entryDateRe.match(base).hasMatch() ? base : QString();
}

int nextEntryAssetSequence(const QDir &assetsDir, const QString &entryStem) {
    int maxSeq = 0;
    const QString prefix = entryStem + QLatin1Char('-');
    const QFileInfoList existing = assetsDir.entryInfoList(QStringList{prefix + QLatin1Char('*')}, QDir::Files);
    static const QRegularExpression seqRe(QStringLiteral("^(\\d+)\\."));
    for (const QFileInfo &fi : existing) {
        const QString name = fi.fileName();
        if (!name.startsWith(prefix))
            continue;
        const auto m = seqRe.match(name.mid(prefix.size()));
        if (m.hasMatch())
            maxSeq = qMax(maxSeq, m.captured(1).toInt());
    }
    return maxSeq + 1;
}

} // namespace

QString Backend::baseAssetsDirectory() const {
    if (!m_assetsOverrideDir.isEmpty())
        return m_assetsOverrideDir;
    if (!m_customAssetsDir.isEmpty())
        return m_customAssetsDir;
    if (!m_filePath.isEmpty()) {
        const QString repoRoot = FolderManager::findEnclosingGitRepo(m_filePath);
        if (!repoRoot.isEmpty())
            return resolveRepoAssetsDir(repoRoot);
        return QFileInfo(m_filePath).dir().filePath(QStringLiteral("Assets"));
    }
    if (m_folderManager && m_folderManager->hasGitRepo())
        return resolveRepoAssetsDir(m_folderManager->gitRepoRoot());
    const QString base = m_defaultSaveDir.isEmpty() ? defaultSaveDirectoryPath() : m_defaultSaveDir;
    return QDir(base).filePath(QStringLiteral("Assets"));
}

QString Backend::assetsDirectory() const {
    if (!m_assetsOverrideDir.isEmpty())
        return m_assetsOverrideDir;
    const QString base = baseAssetsDirectory();
    const bool inGitContext = (!m_filePath.isEmpty() && !FolderManager::findEnclosingGitRepo(m_filePath).isEmpty())
                              || (m_filePath.isEmpty() && m_folderManager && m_folderManager->hasGitRepo());
    if (inGitContext)
        return QDir::cleanPath(QDir(base).filePath(resolveEntryYearMonthSubdir(m_filePath)));
    return base;
}

bool Backend::assetsDirectoryExists() const {
    const QString dir = baseAssetsDirectory();
    return !dir.isEmpty() && QFileInfo(dir).isDir();
}

bool Backend::clipboardHasImage() const {
    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return false;
    if (!readClipboardImage(cb).isNull())
        return true;
    const QMimeData *mime = cb->mimeData();
    if (mime && mime->hasUrls()) {
        for (const QUrl &url : mime->urls()) {
            if (url.isLocalFile() && isImageFileUrl(url.toLocalFile()))
                return true;
        }
    }
    return false;
}

QVariantMap Backend::createAssetsDirectory(const QString &rawPath) {
    const QString trimmed = rawPath.trimmed();
    if (trimmed.isEmpty()) {
        const QString msg = tr("Enter an assets folder path.");
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }
    const QString resolved = expandDirectoryPath(trimmed);
    QString err;
    if (!ensureSaveDirectoryReady(resolved, &err)) {
        setStatus(err, true);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), err}};
    }
    m_customAssetsDir = resolved;
    setStatus(tr("Assets folder ready: %1").arg(QFileInfo(resolved).fileName()));
    return {{QStringLiteral("ok"), true}, {QStringLiteral("path"), resolved}, {QStringLiteral("error"), QString()}};
}

void Backend::requestChooseAssetsDir(const QString &startDir) {
    m_folderPickerPurpose = FolderPickerPurpose::AssetsFolder;
    QString start = startDir.trimmed();
    if (start.isEmpty())
        start = QFileInfo(assetsDirectory()).absolutePath();
    else
        start = expandDirectoryPath(start);
    while (!start.isEmpty() && !QDir(start).exists()) {
        QDir d(start);
        if (!d.cdUp()) {
            start = QDir::homePath();
            break;
        }
        start = d.absolutePath();
    }
    m_filePicker->openFolder(start.isEmpty() ? QDir::homePath() : start);
}

bool Backend::stashPendingClipboardImage() {
    clearPendingImage();
    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return false;
    const QImage img = readClipboardImage(cb);
    if (!img.isNull()) {
        m_pendingClipboardImage = img;
        return true;
    }
    const QMimeData *mime = cb->mimeData();
    if (mime && mime->hasUrls()) {
        for (const QUrl &url : mime->urls()) {
            if (url.isLocalFile() && isImageFileUrl(url.toLocalFile()))
                m_pendingDroppedUrls.append(url.toString());
        }
        return !m_pendingDroppedUrls.isEmpty();
    }
    return false;
}

void Backend::stashPendingDroppedUrls(const QStringList &urls) {
    clearPendingImage();
    for (const QString &u : urls) {
        if (isImageFileUrl(u))
            m_pendingDroppedUrls.append(u);
    }
}

void Backend::clearPendingImage() {
    m_pendingClipboardImage = QImage();
    m_pendingDroppedUrls.clear();
}

QVariantMap Backend::commitPendingImageForEditor() {
    if (!m_pendingClipboardImage.isNull()) {
        const QImage img = m_pendingClipboardImage;
        clearPendingImage();
        QVariantMap res = saveImageToAssets(img, QStringLiteral("pasted-image"), QStringLiteral("png"));
        res.insert(QStringLiteral("handled"), true);
        return res;
    }
    if (!m_pendingDroppedUrls.isEmpty()) {
        const QStringList urls = m_pendingDroppedUrls;
        clearPendingImage();
        QStringList snippets;
        for (const QString &u : urls) {
            const QVariantMap res = importLocalImageFile(u);
            if (res.value(QStringLiteral("ok")).toBool())
                snippets.append(res.value(QStringLiteral("markdown")).toString());
        }
        return {
            {QStringLiteral("handled"), true},
            {QStringLiteral("ok"), !snippets.isEmpty()},
            {QStringLiteral("markdown"), snippets.join(QStringLiteral("\n"))},
        };
    }
    return {{QStringLiteral("handled"), false}};
}

bool Backend::commitPendingImageIntoRichDocument(QObject *quickTextDocument, int cursorPosition,
                                                 int maxImageWidth) {
    auto *qtd = qobject_cast<QQuickTextDocument *>(quickTextDocument);
    if (!qtd || !qtd->textDocument()) {
        clearPendingImage();
        return false;
    }
    if (!m_pendingClipboardImage.isNull()) {
        const QImage img = m_pendingClipboardImage;
        clearPendingImage();
        const QVariantMap res = saveImageToAssets(img, QStringLiteral("pasted-image"), QStringLiteral("png"));
        if (!res.value(QStringLiteral("ok")).toBool())
            return false;
        insertImageIntoTextDocument(qtd->textDocument(), cursorPosition,
                                    res.value(QStringLiteral("absPath")).toString(),
                                    res.value(QStringLiteral("alt")).toString(),
                                    maxImageWidth);
        updateTextFromPreviewDocument(quickTextDocument);
        return true;
    }
    if (!m_pendingDroppedUrls.isEmpty()) {
        const QStringList urls = m_pendingDroppedUrls;
        clearPendingImage();
        bool inserted = false;
        for (const QString &u : urls) {
            if (attachImageIntoRichDocument(quickTextDocument, u, cursorPosition, maxImageWidth))
                inserted = true;
        }
        return inserted;
    }
    return false;
}

bool Backend::isImageFileUrl(const QString &pathOrUrl) const {
    const QString local = localPathFromUrlOrPath(pathOrUrl);
    if (local.isEmpty())
        return false;
    const QString ext = QFileInfo(local).suffix().toLower();
    return ext == QStringLiteral("png")
        || ext == QStringLiteral("jpg")
        || ext == QStringLiteral("jpeg")
        || ext == QStringLiteral("webp")
        || ext == QStringLiteral("gif")
        || ext == QStringLiteral("bmp");
}

QVariantMap Backend::saveImageToAssets(const QImage &image, const QString &hint,
                                       const QString &preferredExt) {
    if (image.isNull())
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), tr("Clipboard does not contain a valid image.")}};

    const QString assetsDirPath = assetsDirectory();
    QDir assetsDir(assetsDirPath);
    if (!assetsDir.exists() && !assetsDir.mkpath(QStringLiteral("."))) {
        const QString msg = tr("Could not create Assets folder: %1").arg(assetsDirPath);
        setStatus(msg, true);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }

    QImage scaled = image;
    if (scaled.width() > kMaxPastedImageDimension || scaled.height() > kMaxPastedImageDimension) {
        scaled = scaled.scaled(kMaxPastedImageDimension, kMaxPastedImageDimension,
                               Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }

    const QString pref = preferredExt.toLower();
    const bool useJpeg = (pref == QStringLiteral("jpg") || pref == QStringLiteral("jpeg"))
                         && !scaled.hasAlphaChannel();
    const QString ext = useJpeg ? QStringLiteral("jpg") : QStringLiteral("png");
    const QString entryStem = datedEntryStem(m_filePath);
    QString stem;
    QString fileName;
    QString absPath;
    if (!entryStem.isEmpty()) {
        int seq = nextEntryAssetSequence(assetsDir, entryStem);
        do {
            stem = QStringLiteral("%1-%2").arg(entryStem).arg(seq++);
            fileName = stem + QLatin1Char('.') + ext;
            absPath = assetsDir.filePath(fileName);
        } while (QFileInfo::exists(absPath));
    } else {
        stem = sanitizeFileStem(hint);
        const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
        fileName = QStringLiteral("%1-%2.%3").arg(stamp, stem, ext);
        absPath = assetsDir.filePath(fileName);
        int suffix = 2;
        while (QFileInfo::exists(absPath)) {
            fileName = QStringLiteral("%1-%2-%3.%4").arg(stamp, stem).arg(suffix++).arg(ext);
            absPath = assetsDir.filePath(fileName);
        }
    }

    QSaveFile out(absPath);
    out.setDirectWriteFallback(false);
    if (!out.open(QIODevice::WriteOnly)) {
        const QString msg = tr("Could not save image: %1").arg(out.errorString());
        setStatus(msg, true);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }
    const bool saved = useJpeg
        ? scaled.save(&out, "JPG", 88)
        : scaled.save(&out, "PNG");
    if (!saved || !out.commit()) {
        const QString msg = tr("Could not write image file: %1").arg(fileName);
        setStatus(msg, true);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }

    const bool useRelative = !m_filePath.isEmpty() && m_assetsOverrideDir.isEmpty();
    const QString mdPath = useRelative
        ? QDir::fromNativeSeparators(QFileInfo(m_filePath).dir().relativeFilePath(absPath))
        : absPath;
    const QString safeMdPath = mdPath.contains(' ') ? (QStringLiteral("<") + mdPath + QStringLiteral(">")) : mdPath;
    const qint64 bytes = QFileInfo(absPath).size();
    const QString baseAssets = baseAssetsDirectory();
    const QString displayDir = QDir::fromNativeSeparators(QFileInfo(baseAssets).dir().relativeFilePath(assetsDirPath));
    setStatus(tr("Saved image (%1 KB) to %2")
                  .arg(qMax<qint64>(1, bytes / 1024))
                  .arg(displayDir));

    return {
        {QStringLiteral("ok"), true},
        {QStringLiteral("absPath"), absPath},
        {QStringLiteral("markdownPath"), mdPath},
        {QStringLiteral("markdown"), QStringLiteral("![%1](%2)").arg(stem, safeMdPath)},
        {QStringLiteral("alt"), stem},
        {QStringLiteral("bytes"), bytes},
    };
}

QVariantMap Backend::importLocalImageFile(const QString &pathOrUrl) {
    const QString localPath = localPathFromUrlOrPath(pathOrUrl);
    if (localPath.isEmpty())
        return {{QStringLiteral("ok"), false}};

    const QFileInfo fi(localPath);
    if (!fi.exists() || !fi.isFile()) {
        const QString msg = tr("Image not found: %1").arg(localPath);
        setStatus(msg, true);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }
    if (!isImageFileUrl(localPath)) {
        const QString msg = tr("Unsupported image format: %1").arg(fi.suffix().toUpper());
        setStatus(msg, true);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }

    QImageReader reader(localPath);
    reader.setAutoTransform(true);
    const QImage img = reader.read();
    if (img.isNull()) {
        const QString msg = tr("Could not read image: %1").arg(fi.fileName());
        setStatus(msg, true);
        return {{QStringLiteral("ok"), false}, {QStringLiteral("error"), msg}};
    }
    return saveImageToAssets(img, fi.completeBaseName(), fi.suffix().toLower());
}

QVariantMap Backend::importImagePathForEditor(const QString &pathOrUrl) {
    return importLocalImageFile(pathOrUrl);
}

QVariantMap Backend::pasteImageFromClipboardForEditor() {
    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return {{QStringLiteral("handled"), false}};

    const QImage clipImg = readClipboardImage(cb);
    if (!clipImg.isNull()) {
        QVariantMap res = saveImageToAssets(clipImg, QStringLiteral("pasted-image"), QStringLiteral("png"));
        res.insert(QStringLiteral("handled"), true);
        return res;
    }

    const QMimeData *mime = cb->mimeData();
    if (mime && mime->hasUrls()) {
        QStringList snippets;
        for (const QUrl &url : mime->urls()) {
            if (!url.isLocalFile())
                continue;
            const QString local = url.toLocalFile();
            if (!isImageFileUrl(local))
                continue;
            const QVariantMap imported = importLocalImageFile(local);
            if (imported.value(QStringLiteral("ok")).toBool())
                snippets.append(imported.value(QStringLiteral("markdown")).toString());
        }
        if (!snippets.isEmpty()) {
            return {
                {QStringLiteral("handled"), true},
                {QStringLiteral("ok"), true},
                {QStringLiteral("markdown"), snippets.join(QStringLiteral("\n"))},
            };
        }
    }

    return {{QStringLiteral("handled"), false}};
}

bool Backend::attachImageIntoRichDocument(QObject *quickTextDocument, const QString &pathOrUrl,
                                          int cursorPosition, int maxImageWidth) {
    auto *qtd = qobject_cast<QQuickTextDocument *>(quickTextDocument);
    if (!qtd || !qtd->textDocument())
        return false;

    const QVariantMap res = importLocalImageFile(pathOrUrl);
    if (!res.value(QStringLiteral("ok")).toBool())
        return false;

    insertImageIntoTextDocument(qtd->textDocument(), cursorPosition,
                                res.value(QStringLiteral("absPath")).toString(),
                                res.value(QStringLiteral("alt")).toString(),
                                maxImageWidth);
    updateTextFromPreviewDocument(quickTextDocument);
    return true;
}

bool Backend::pasteIntoRichDocument(QObject *quickTextDocument, int cursorPosition,
                                    int maxImageWidth) {
    auto *qtd = qobject_cast<QQuickTextDocument *>(quickTextDocument);
    if (!qtd || !qtd->textDocument())
        return false;

    const QClipboard *cb = QGuiApplication::clipboard();
    if (!cb)
        return false;

    const QImage clipImg = readClipboardImage(cb);
    if (!clipImg.isNull()) {
        const QVariantMap res = saveImageToAssets(clipImg, QStringLiteral("pasted-image"), QStringLiteral("png"));
        if (!res.value(QStringLiteral("ok")).toBool())
            return false;
        insertImageIntoTextDocument(qtd->textDocument(), cursorPosition,
                                    res.value(QStringLiteral("absPath")).toString(),
                                    res.value(QStringLiteral("alt")).toString(),
                                    maxImageWidth);
        updateTextFromPreviewDocument(quickTextDocument);
        return true;
    }

    const QMimeData *mime = cb->mimeData();
    if (mime && mime->hasUrls()) {
        bool inserted = false;
        for (const QUrl &url : mime->urls()) {
            if (!url.isLocalFile())
                continue;
            const QString local = url.toLocalFile();
            if (!isImageFileUrl(local))
                continue;
            if (attachImageIntoRichDocument(quickTextDocument, local, cursorPosition, maxImageWidth))
                inserted = true;
        }
        return inserted;
    }

    return false;
}

bool Backend::updateTextFromPreviewDocument(QObject *quickTextDocument) {
    auto *qtd = qobject_cast<QQuickTextDocument *>(quickTextDocument);
    if (!qtd || !qtd->textDocument())
        return false;

    const QString baseDir = m_filePath.isEmpty() ? QString() : QFileInfo(m_filePath).absolutePath();
    const QString md = MarkdownRenderer::documentToMarkdown(qtd->textDocument(), baseDir, m_palette);
    if (md == m_text)
        return false;

    m_text = md;
    emit textChanged();
    emit documentEditedFromPreview();
    recomputeStats();
    if (modified() != m_lastModified) {
        m_lastModified = modified();
        emit modifiedChanged();
    }
    scheduleAutosave();
    if (m_proofreader)
        m_proofreader->scheduleCheck(m_text);
    return true;
}

bool Backend::applyRichTextFormat(QObject *quickTextDocument, int selStart, int selEnd,
                                  const QString &action) {
    auto *qtd = qobject_cast<QQuickTextDocument *>(quickTextDocument);
    if (!qtd || !qtd->textDocument())
        return false;

    QTextDocument *td = qtd->textDocument();
    const int docLen = td->characterCount() > 0 ? td->characterCount() - 1 : 0;
    const int s = qBound(0, qMin(selStart, selEnd), docLen);
    const int e = qBound(s, qMax(selStart, selEnd), docLen);

    QTextCursor cursor(td);
    cursor.setPosition(s);
    cursor.setPosition(e, QTextCursor::KeepAnchor);
    const QString selected = cursor.selectedText().replace(QChar::ParagraphSeparator, QChar('\n'));

    if (action == QStringLiteral("bold")) {
        QTextCharFormat fmt;
        const bool isBold = cursor.charFormat().fontWeight() >= QFont::Bold;
        fmt.setFontWeight(isBold ? QFont::Normal : QFont::Bold);
        if (s == e)
            cursor.insertText(QStringLiteral("bold text"), fmt);
        else
            cursor.mergeCharFormat(fmt);
    } else if (action == QStringLiteral("italic")) {
        QTextCharFormat fmt;
        fmt.setFontItalic(!cursor.charFormat().fontItalic());
        if (s == e)
            cursor.insertText(QStringLiteral("italic text"), fmt);
        else
            cursor.mergeCharFormat(fmt);
    } else if (action == QStringLiteral("strike")) {
        QTextCharFormat fmt;
        const bool isStrike = cursor.charFormat().fontStrikeOut();
        fmt.setFontStrikeOut(!isStrike);
        if (!isStrike)
            fmt.setForeground(m_palette.fgDim);
        else
            fmt.setForeground(m_palette.fg);
        if (s == e)
            cursor.insertText(QStringLiteral("strikethrough"), fmt);
        else
            cursor.mergeCharFormat(fmt);
    } else if (action == QStringLiteral("highlight")) {
        const QTextCharFormat cur = cursor.charFormat();
        const bool isMarked = cur.background().style() != Qt::NoBrush
                              && cur.background().color().rgb() == m_palette.fg.rgb();
        QTextCharFormat fmt;
        if (isMarked) {
            fmt.clearBackground();
            fmt.setForeground(m_palette.fg);
            fmt.setFontWeight(QFont::Normal);
        } else {
            fmt.setBackground(m_palette.fg);
            fmt.setForeground(m_palette.screenBg);
            fmt.setFontWeight(QFont::Bold);
        }
        if (s == e)
            cursor.insertText(QStringLiteral("highlighted"), fmt);
        else
            cursor.mergeCharFormat(fmt);
    } else if (action == QStringLiteral("code")) {
        const QTextCharFormat cur = cursor.charFormat();
        const bool isCode = cur.fontFixedPitch()
                            || (cur.background().style() != Qt::NoBrush
                                && cur.background().color().rgb() == m_palette.codeBg.rgb());
        QTextCharFormat fmt;
        if (isCode) {
            fmt.setFontFixedPitch(false);
            fmt.clearBackground();
            fmt.setForeground(m_palette.fg);
        } else {
            fmt.setFontFixedPitch(true);
            fmt.setBackground(m_palette.codeBg);
            fmt.setForeground(m_palette.fgBright);
        }
        if (s == e)
            cursor.insertText(QStringLiteral("code"), fmt);
        else
            cursor.mergeCharFormat(fmt);
    } else if (action == QStringLiteral("h1") || action == QStringLiteral("h2") || action == QStringLiteral("h3")) {
        const int targetLevel = action == QStringLiteral("h1") ? 1 : (action == QStringLiteral("h2") ? 2 : 3);
        const int curLevel = cursor.blockFormat().headingLevel();
        const int newLevel = (curLevel == targetLevel) ? 0 : targetLevel;
        QTextBlockFormat bf;
        bf.setHeadingLevel(newLevel);
        cursor.mergeBlockFormat(bf);
        QTextCharFormat cf;
        cf.setFontWeight(newLevel > 0 ? QFont::Bold : QFont::Normal);
        const int px = newLevel == 1 ? m_fontSize + 10
                     : newLevel == 2 ? m_fontSize + 6
                     : newLevel == 3 ? m_fontSize + 3
                                     : m_fontSize;
        cf.setProperty(QTextFormat::FontPixelSize, px);
        cf.setForeground(newLevel > 0 && newLevel <= 2 ? m_palette.fgBright : m_palette.fg);
        QTextCursor blockCursor = cursor;
        blockCursor.select(QTextCursor::BlockUnderCursor);
        blockCursor.mergeCharFormat(cf);
    } else if (action == QStringLiteral("bullet") || action == QStringLiteral("number")) {
        QTextListFormat listFmt;
        listFmt.setStyle(action == QStringLiteral("number") ? QTextListFormat::ListDecimal : QTextListFormat::ListDisc);
        cursor.createList(listFmt);
    } else if (action == QStringLiteral("quote")) {
        const QString body = (selected.isEmpty() ? QStringLiteral("quoted text") : selected).toHtmlEscaped().replace(QChar('\n'), QStringLiteral("<br/>"));
        cursor.insertHtml(QStringLiteral(
            "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:6px; margin-bottom:8px;\">"
            "<tr><td width=\"3\" bgcolor=\"%1\"></td>"
            "<td bgcolor=\"%2\" style=\"padding:6px 12px; color:%3; font-style:italic;\">%4</td></tr></table>")
                              .arg(hexColor(m_palette.fgBright), hexColor(m_palette.surfaceBg), hexColor(m_palette.fg), body));
    } else if (action == QStringLiteral("task")) {
        const QString body = (selected.isEmpty() ? QStringLiteral("task item") : selected).toHtmlEscaped();
        cursor.insertHtml(QStringLiteral(
            "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"2\" style=\"margin-top:4px; margin-bottom:6px;\">"
            "<tr><td width=\"32\" style=\"vertical-align:top; white-space:nowrap;\"><span style=\"color:%1;\">[ ]</span>&nbsp;</td>"
            "<td style=\"color:%2; vertical-align:top;\">%3</td></tr></table>")
                              .arg(hexColor(m_palette.fgBright), hexColor(m_palette.fg), body));
    } else if (action == QStringLiteral("codeblock")) {
        const QString body = (selected.isEmpty() ? QStringLiteral("echo \"WAR NEVER CHANGES\"") : selected).toHtmlEscaped().replace(QChar('\n'), QStringLiteral("<br/>"));
        cursor.insertHtml(QStringLiteral(
            "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:8px; margin-bottom:10px; border:1px solid %1; background-color:%2;\">"
            "<tr><td style=\"background-color:%3; color:%4; padding:3px 8px; font-size:%5px; font-weight:bold; border-bottom:1px solid %1;\">[ SH ]</td></tr>"
            "<tr><td style=\"padding:8px 10px; color:%6; font-family:monospace; font-size:%7px; white-space:pre;\">%8</td></tr></table>")
                              .arg(hexColor(m_palette.border), hexColor(m_palette.codeBg),
                                   hexColor(m_palette.surfaceBg), hexColor(m_palette.fgDim))
                              .arg(qMax(10, m_fontSize - 2))
                              .arg(hexColor(m_palette.fgBright))
                              .arg(qMax(11, m_fontSize - 1))
                              .arg(body));
    } else if (action == QStringLiteral("rule")) {
        cursor.insertHtml(QStringLiteral("<hr/>"));
    } else if (action == QStringLiteral("link")) {
        const QString label = (selected.isEmpty() ? QStringLiteral("link text") : selected).toHtmlEscaped();
        cursor.insertHtml(QStringLiteral("<a href=\"https://example.com\" style=\"color:%1; text-decoration:underline;\">%2</a>")
                              .arg(hexColor(m_palette.accent), label));
    } else if (action == QStringLiteral("image")) {
        const QString alt = selected.isEmpty() ? QStringLiteral("description") : selected;
        cursor.insertText(QStringLiteral("![%1](image.png)").arg(alt));
    } else if (action == QStringLiteral("table")) {
        cursor.insertHtml(QStringLiteral(
            "<table width=\"100%\" cellspacing=\"0\" cellpadding=\"5\" style=\"margin-top:8px; margin-bottom:10px; border-collapse:collapse; border:1px solid %1;\">"
            "<tr>"
            "<th align=\"left\" style=\"background-color:%2; color:%3; border:1px solid %1; font-weight:bold; padding:5px 8px;\">Column A</th>"
            "<th align=\"center\" style=\"background-color:%2; color:%3; border:1px solid %1; font-weight:bold; padding:5px 8px;\">Column B</th>"
            "<th align=\"right\" style=\"background-color:%2; color:%3; border:1px solid %1; font-weight:bold; padding:5px 8px;\">Column C</th>"
            "</tr>"
            "<tr>"
            "<td align=\"left\" style=\"border:1px solid %1; color:%4; padding:4px 8px;\">Alpha</td>"
            "<td align=\"center\" style=\"border:1px solid %1; color:%4; padding:4px 8px;\">Bravo</td>"
            "<td align=\"right\" style=\"border:1px solid %1; color:%4; padding:4px 8px;\">Charlie</td>"
            "</tr></table>")
                              .arg(hexColor(m_palette.border), hexColor(m_palette.surfaceBg),
                                   hexColor(m_palette.fgBright), hexColor(m_palette.fg)));
    } else if (action == QStringLiteral("footnote")) {
        cursor.insertHtml(QStringLiteral("<sup style=\"color:%1; font-size:small;\">[1]</sup>")
                              .arg(hexColor(m_palette.accent)));
    } else {
        return false;
    }

    updateTextFromPreviewDocument(quickTextDocument);
    return true;
}

void Backend::attachHighlighter(QObject *quickTextDocument) {
    auto *qtd = qobject_cast<QQuickTextDocument *>(quickTextDocument);
    if (!qtd || !qtd->textDocument())
        return;
    if (m_highlighter)
        m_highlighter->deleteLater();
    m_highlighter = new MarkdownHighlighter(qtd->textDocument());
    m_highlighter->setPalette(m_palette);
    if (m_proofreader)
        m_highlighter->setProofIssues(m_proofreader->issues());
}

void Backend::newDocument() {
    m_autosaveTimer.stop();
    m_filePath.clear();
    m_customAssetsDir.clear();
    clearPendingImage();
    m_defaultFileName = defaultNewFileName();
    m_text.clear();
    m_savedText.clear();
    m_lastModified = false;
    m_cursorLine = 1;
    m_cursorColumn = 1;
    emit fileChanged();
    emit textChanged();
    emit documentReplaced();
    emit modifiedChanged();
    emit cursorChanged();
    recomputeStats();
    recomputePreview();
    if (m_proofreader)
        m_proofreader->checkNow(m_text);
    if (m_folderManager)
        m_folderManager->setActiveFilePath({});
    setStatus(tr("New holotape initialized"));
}

void Backend::loadSampleDocument() {
    m_autosaveTimer.stop();
    m_filePath.clear();
    m_defaultFileName = defaultNewFileName();
    m_text = defaultSampleDocument();
    m_savedText = m_text;
    m_lastModified = false;
    m_cursorLine = 1;
    m_cursorColumn = 1;
    emit fileChanged();
    emit textChanged();
    emit documentReplaced();
    emit modifiedChanged();
    emit cursorChanged();
    recomputeStats();
    recomputePreview();
    if (m_proofreader)
        m_proofreader->checkNow(m_text);
}

void Backend::requestOpen() {
    QString folder = m_filePath.isEmpty()
        ? (m_defaultSaveDir.isEmpty() ? defaultSaveDirectoryPath() : m_defaultSaveDir)
        : QFileInfo(m_filePath).absolutePath();
    if (m_filePath.isEmpty()) {
        QString err;
        if (!ensureSaveDirectoryReady(folder, &err)) {
            setStatus(err, true);
            folder = QDir::homePath();
        }
    }
    m_filePicker->openFile(folder);
}

bool Backend::openPath(const QString &path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(tr("Could not open %1: %2").arg(QFileInfo(path).fileName(), file.errorString()), true);
        return false;
    }
    QString contents = QString::fromUtf8(file.readAll());
    contents.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    contents.replace(QChar('\r'), QChar('\n'));
    m_autosaveTimer.stop();
    m_filePath = QFileInfo(path).absoluteFilePath();
    m_customAssetsDir.clear();
    clearPendingImage();
    m_text = contents;
    m_savedText = contents;
    m_lastModified = false;
    m_cursorLine = 1;
    m_cursorColumn = 1;
    emit fileChanged();
    emit textChanged();
    emit documentReplaced();
    emit modifiedChanged();
    emit cursorChanged();
    recomputeStats();
    recomputePreview();
    if (m_proofreader)
        m_proofreader->checkNow(m_text);
    if (m_folderManager)
        m_folderManager->setActiveFilePath(m_filePath);
    setStatus(tr("Loaded %1").arg(fileName()));
    return true;
}

void Backend::loadInitialFile(const QString &path) {
    if (path.isEmpty())
        return;
    if (QFileInfo(path).isDir()) {
        openFolderPath(path);
        return;
    }
    openPath(path);
}

void Backend::save() {
    if (m_filePath.isEmpty()) {
        saveAs();
        return;
    }
    saveToPath(m_filePath);
}

void Backend::saveAs() {
    const QString suggestedName = m_defaultFileName.isEmpty() ? defaultNewFileName() : m_defaultFileName;
    if (m_filePath.isEmpty()) {
        QString saveDir = m_defaultSaveDir.isEmpty() ? defaultSaveDirectoryPath() : m_defaultSaveDir;
        QString err;
        if (!ensureSaveDirectoryReady(saveDir, &err)) {
            setStatus(err, true);
            saveDir = QDir::homePath();
        }
        m_filePicker->saveFile(QUrl::fromLocalFile(QDir(saveDir).filePath(suggestedName)));
        return;
    }
    m_filePicker->saveFile(QUrl::fromLocalFile(m_filePath));
}

bool Backend::saveToPath(const QString &path, bool isAutoSave) {
    const QString absPath = QFileInfo(path).absoluteFilePath();
    QSaveFile file(absPath);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        const QString msg = tr("Could not save %1: %2").arg(QFileInfo(absPath).fileName(), file.errorString());
        setStatus(msg, true);
        emit saveFailed(msg);
        return false;
    }
    const QByteArray bytes = m_text.toUtf8();
    if (file.write(bytes) != bytes.size() || !file.commit()) {
        const QString msg = tr("Could not save %1: %2").arg(QFileInfo(absPath).fileName(), file.errorString());
        setStatus(msg, true);
        emit saveFailed(msg);
        return false;
    }
    m_autosaveTimer.stop();
    const bool pathChanged = (m_filePath != absPath);
    m_filePath = absPath;
    m_savedText = m_text;
    if (pathChanged) {
        emit fileChanged();
        if (m_folderManager) {
            m_folderManager->setActiveFilePath(m_filePath);
            m_folderManager->refresh();
        }
        recomputePreview();
    } else if (m_folderManager && m_folderManager->hasGitRepo()) {
        m_folderManager->refreshGitStatus();
    }
    if (m_lastModified) {
        m_lastModified = false;
        emit modifiedChanged();
    }
    setStatus(isAutoSave ? tr("Autosaved %1").arg(fileName()) : tr("Saved %1").arg(fileName()));
    if (!isAutoSave)
        emit saveSucceeded();
    return true;
}

void Backend::openExternalLink(const QString &urlString) {
    const QUrl url(urlString);
    const QString scheme = url.scheme().toLower();
    if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")
        || scheme == QStringLiteral("mailto")) {
        QDesktopServices::openUrl(url);
        setStatus(tr("Opened link: %1").arg(urlString));
    } else {
        setStatus(tr("Link: %1").arg(urlString));
    }
}

void Backend::clearStatus() {
    if (m_statusMessage.isEmpty() && !m_statusIsError)
        return;
    m_statusMessage.clear();
    m_statusIsError = false;
    emit statusChanged();
}

void Backend::setStatus(const QString &message, bool isError) {
    m_statusMessage = message;
    m_statusIsError = isError;
    emit statusChanged();
    m_statusTimer.start();
}

void Backend::refreshPalette() {
    m_palette = paletteForId(m_paletteId, m_theme);
    emit paletteChanged();
    if (m_highlighter)
        m_highlighter->setPalette(m_palette);
    recomputePreview();
}

PipPalette Backend::paletteForId(const QString &id, const Theme *theme) {
    if (id == QStringLiteral("amber"))
        return makeAmberPalette();
    if (id == QStringLiteral("blue"))
        return makeBluePalette();
    if (id == QStringLiteral("white"))
        return makeWhitePalette();
    if (id == QStringLiteral("omarchy"))
        return makeOmarchyPalette(theme);
    return makeGreenPalette();
}

void Backend::recomputeStats() {
    const int chars = m_text.size();
    const int lines = m_text.isEmpty() ? 1 : m_text.count(QChar('\n')) + 1;
    static const QRegularExpression wordRe(QStringLiteral("\\S+"));
    int words = 0;
    for (auto it = wordRe.globalMatch(m_text); it.hasNext(); it.next())
        ++words;

    if (chars != m_charCount || words != m_wordCount || lines != m_lineCount) {
        m_charCount = chars;
        m_wordCount = words;
        m_lineCount = lines;
        emit statsChanged();
    }
}

void Backend::recomputePreview() {
    const QString baseDir = m_filePath.isEmpty() ? QString() : QFileInfo(m_filePath).absolutePath();
    m_renderedHtml = MarkdownRenderer::render(m_text, m_palette, m_fontSize, baseDir, m_previewWidth);
    emit renderedHtmlChanged();
}

QVariantMap Backend::computeFormatEdit(const QString &action, const QString &rawText,
                                       int selStart, int selEnd) const {
    const QString text = normalizeRawText(rawText);
    const int s = qBound(0, qMin(selStart, selEnd), text.size());
    const int e = qBound(s, qMax(selStart, selEnd), text.size());
    const QString selected = text.mid(s, e - s);

    if (action == QStringLiteral("h1"))
        return toggleHeading(text, s, e, 1);
    if (action == QStringLiteral("h2"))
        return toggleHeading(text, s, e, 2);
    if (action == QStringLiteral("h3"))
        return toggleHeading(text, s, e, 3);
    if (action == QStringLiteral("bold"))
        return wrapOrToggle(text, s, e, QStringLiteral("**"), QStringLiteral("**"), QStringLiteral("bold text"));
    if (action == QStringLiteral("italic"))
        return wrapOrToggle(text, s, e, QStringLiteral("*"), QStringLiteral("*"), QStringLiteral("italic text"));
    if (action == QStringLiteral("strike"))
        return wrapOrToggle(text, s, e, QStringLiteral("~~"), QStringLiteral("~~"), QStringLiteral("strikethrough"));
    if (action == QStringLiteral("highlight"))
        return wrapOrToggle(text, s, e, QStringLiteral("=="), QStringLiteral("=="), QStringLiteral("highlighted"));
    if (action == QStringLiteral("code"))
        return wrapOrToggle(text, s, e, QStringLiteral("`"), QStringLiteral("`"), QStringLiteral("code"));
    if (action == QStringLiteral("quote")) {
        static const QRegularExpression re(QStringLiteral("^>\\s?"));
        return toggleLinePrefix(text, s, e, QStringLiteral("> "), re);
    }
    if (action == QStringLiteral("bullet")) {
        static const QRegularExpression re(QStringLiteral("^[-*+]\\s+(?!\\[[ xX]\\])"));
        return toggleLinePrefix(text, s, e, QStringLiteral("- "), re);
    }
    if (action == QStringLiteral("number")) {
        static const QRegularExpression re(QStringLiteral("^\\d+\\.\\s+"));
        return toggleLinePrefix(text, s, e, QStringLiteral("1. "), re, true);
    }
    if (action == QStringLiteral("task")) {
        static const QRegularExpression re(QStringLiteral("^[-*+]\\s+\\[[ xX]\\]\\s+"));
        return toggleLinePrefix(text, s, e, QStringLiteral("- [ ] "), re);
    }
    if (action == QStringLiteral("codeblock")) {
        const QString body = selected.isEmpty() ? QStringLiteral("echo \"WAR NEVER CHANGES\"") : selected;
        const bool needLeading = s > 0 && text.at(s - 1) != QChar('\n');
        const bool needTrailing = e < text.size() && text.at(e) != QChar('\n');
        const QString rep = (needLeading ? QStringLiteral("\n") : QString())
                          + QStringLiteral("```sh\n") + body + QStringLiteral("\n```")
                          + (needTrailing ? QStringLiteral("\n") : QString());
        const int innerStart = s + (needLeading ? 1 : 0) + 6;
        return makeEdit(s, e, rep, innerStart, innerStart + body.size());
    }
    if (action == QStringLiteral("rule")) {
        const bool needLeading = s > 0 && text.at(s - 1) != QChar('\n');
        const QString rep = (needLeading ? QStringLiteral("\n\n") : QStringLiteral("\n"))
                          + QStringLiteral("---\n\n");
        const int pos = s + rep.size();
        return makeEdit(s, e, rep, pos, pos);
    }
    if (action == QStringLiteral("link")) {
        const QString label = selected.isEmpty() ? QStringLiteral("link text") : selected;
        const QString url = QStringLiteral("https://example.com");
        const QString rep = QStringLiteral("[") + label + QStringLiteral("](") + url + QStringLiteral(")");
        if (selected.isEmpty())
            return makeEdit(s, e, rep, s + 1, s + 1 + label.size());
        const int urlStart = s + label.size() + 3;
        return makeEdit(s, e, rep, urlStart, urlStart + url.size());
    }
    if (action == QStringLiteral("image")) {
        const QString alt = selected.isEmpty() ? QStringLiteral("description") : selected;
        const QString rep = QStringLiteral("![") + alt + QStringLiteral("](image.png)");
        const int urlStart = s + alt.size() + 4;
        return makeEdit(s, e, rep, urlStart, urlStart + 9);
    }
    if (action == QStringLiteral("table")) {
        const bool needLeading = s > 0 && text.at(s - 1) != QChar('\n');
        const QString tpl = QStringLiteral("| Column A | Column B | Column C |\n"
                                           "| :--- | :---: | ---: |\n"
                                           "| Alpha | Bravo | Charlie |\n"
                                           "| Delta | Echo | Foxtrot |\n");
        const QString rep = (needLeading ? QStringLiteral("\n\n") : QString()) + tpl;
        const int start = s + (needLeading ? 2 : 0) + 2;
        return makeEdit(s, e, rep, start, start + 8);
    }
    if (action == QStringLiteral("footnote")) {
        const QString ref = QStringLiteral("[^1]");
        const QString note = QStringLiteral("\n\n[^1]: Field note reference.");
        if (text.contains(QStringLiteral("[^1]:")))
            return makeEdit(s, e, ref, s + ref.size(), s + ref.size());
        const QString rep = selected + ref;
        if (e == text.size())
            return makeEdit(s, e, rep + note, s + rep.size(), s + rep.size());
        return makeEdit(s, e, rep, s + rep.size(), s + rep.size());
    }
    return {};
}

void Backend::rebuildMatches(const QString &query, bool caseSensitive) {
    m_matches.clear();
    m_lastQuery = query;
    m_lastCaseSensitive = caseSensitive;
    if (query.isEmpty()) {
        m_currentMatchIndex = -1;
        emit findChanged();
        return;
    }
    const Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    int pos = 0;
    while ((pos = m_text.indexOf(query, pos, cs)) >= 0) {
        m_matches.append(pos);
        pos += qMax(1, query.size());
    }
}

QVariantMap Backend::matchResult(int index) const {
    if (index < 0 || index >= m_matches.size())
        return {{QStringLiteral("found"), false}, {QStringLiteral("start"), -1}, {QStringLiteral("end"), -1}};
    return {
        {QStringLiteral("found"), true},
        {QStringLiteral("start"), m_matches[index]},
        {QStringLiteral("end"), m_matches[index] + m_lastQuery.size()},
    };
}

QVariantMap Backend::updateFind(const QString &query, bool caseSensitive, int fromPos) {
    rebuildMatches(query, caseSensitive);
    if (m_matches.isEmpty()) {
        m_currentMatchIndex = -1;
        emit findChanged();
        return matchResult(-1);
    }
    int best = 0;
    for (int i = 0; i < m_matches.size(); ++i) {
        if (m_matches[i] >= fromPos) {
            best = i;
            break;
        }
    }
    m_currentMatchIndex = best;
    emit findChanged();
    return matchResult(best);
}

QVariantMap Backend::findNext(const QString &query, bool caseSensitive, int afterPos) {
    if (query != m_lastQuery || caseSensitive != m_lastCaseSensitive)
        rebuildMatches(query, caseSensitive);
    if (m_matches.isEmpty()) {
        m_currentMatchIndex = -1;
        emit findChanged();
        return matchResult(-1);
    }
    int next = 0;
    for (int i = 0; i < m_matches.size(); ++i) {
        if (m_matches[i] > afterPos) {
            next = i;
            break;
        }
    }
    m_currentMatchIndex = next;
    emit findChanged();
    return matchResult(next);
}

QVariantMap Backend::findPrev(const QString &query, bool caseSensitive, int beforePos) {
    if (query != m_lastQuery || caseSensitive != m_lastCaseSensitive)
        rebuildMatches(query, caseSensitive);
    if (m_matches.isEmpty()) {
        m_currentMatchIndex = -1;
        emit findChanged();
        return matchResult(-1);
    }
    int prev = m_matches.size() - 1;
    for (int i = m_matches.size() - 1; i >= 0; --i) {
        if (m_matches[i] < beforePos) {
            prev = i;
            break;
        }
    }
    m_currentMatchIndex = prev;
    emit findChanged();
    return matchResult(prev);
}

QVariantMap Backend::replaceOne(const QString &query, const QString &replacement,
                                bool caseSensitive, int selStart, int selEnd) {
    if (query.isEmpty())
        return {{QStringLiteral("replaced"), false}, {QStringLiteral("found"), false}};

    const Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    const int s = qBound(0, qMin(selStart, selEnd), m_text.size());
    const int e = qBound(0, qMax(selStart, selEnd), m_text.size());

    if (e - s == query.size() && m_text.mid(s, query.size()).compare(query, cs) == 0) {
        setStatus(tr("Replaced 1 occurrence"));
        return {
            {QStringLiteral("replaced"), true},
            {QStringLiteral("start"), s},
            {QStringLiteral("end"), e},
            {QStringLiteral("replacement"), replacement},
            {QStringLiteral("nextFrom"), s + replacement.size()},
        };
    }

    const QVariantMap match = updateFind(query, caseSensitive, s);
    return {
        {QStringLiteral("replaced"), false},
        {QStringLiteral("found"), match.value(QStringLiteral("found")).toBool()},
        {QStringLiteral("start"), match.value(QStringLiteral("start")).toInt()},
        {QStringLiteral("end"), match.value(QStringLiteral("end")).toInt()},
    };
}

QVariantMap Backend::replaceAll(const QString &query, const QString &replacement,
                                bool caseSensitive) {
    if (query.isEmpty())
        return {{QStringLiteral("count"), 0}};

    const Qt::CaseSensitivity cs = caseSensitive ? Qt::CaseSensitive : Qt::CaseInsensitive;
    QList<int> hits;
    int pos = 0;
    while ((pos = m_text.indexOf(query, pos, cs)) >= 0) {
        hits.append(pos);
        pos += qMax(1, query.size());
    }
    if (hits.isEmpty()) {
        setStatus(tr("No matches found"));
        return {{QStringLiteral("count"), 0}};
    }

    // Build a single minimal span [spanStart, spanEnd) so QML's native undo stack
    // reverses the entire Replace All with one Ctrl+Z.
    const int spanStart = hits.first();
    const int spanEnd = hits.last() + query.size();
    QString spanReplacement;
    spanReplacement.reserve((spanEnd - spanStart)
                            + hits.size() * qMax(0, replacement.size() - query.size()));
    int cursor = spanStart;
    for (int hit : hits) {
        if (hit > cursor)
            spanReplacement.append(QStringView(m_text).mid(cursor, hit - cursor));
        spanReplacement.append(replacement);
        cursor = hit + query.size();
    }

    setStatus(tr("Replaced %Ln occurrence(s)", "", hits.size()));
    return {
        {QStringLiteral("count"), hits.size()},
        {QStringLiteral("start"), spanStart},
        {QStringLiteral("end"), spanEnd},
        {QStringLiteral("replacement"), spanReplacement},
    };
}

bool Backend::applyTextEdit(QObject *quickTextDocument, int start, int end,
                            const QString &replacement) {
    auto *quickDoc = qobject_cast<QQuickTextDocument *>(quickTextDocument);
    if (!quickDoc || !quickDoc->textDocument())
        return false;
    QTextDocument *doc = quickDoc->textDocument();
    const int maxPos = qMax(0, doc->characterCount() - 1);
    const int s = qBound(0, qMin(start, end), maxPos);
    const int e = qBound(0, qMax(start, end), maxPos);
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    cursor.setPosition(s);
    cursor.setPosition(e, QTextCursor::KeepAnchor);
    cursor.insertText(replacement);
    cursor.endEditBlock();
    return true;
}

void Backend::setSettingsFileForTesting(const QString &path) {
    m_settingsFileOverride = path;
    loadSettings();
    if (m_loadDemoOnStartup) {
        loadSampleDocument();
    } else {
        m_filePath.clear();
        m_defaultFileName = defaultNewFileName();
        m_text.clear();
        m_savedText.clear();
        m_lastModified = false;
        emit fileChanged();
        emit textChanged();
        emit documentReplaced();
        emit modifiedChanged();
        recomputeStats();
        recomputePreview();
    }
    emit settingsChanged();
}

void Backend::loadSettings() {
    m_defaultSaveDir = defaultSaveDirectoryPath();
    if (!m_persistSettings && m_settingsFileOverride.isEmpty())
        return;
    QSettings settings = m_settingsFileOverride.isEmpty()
        ? QSettings(QStringLiteral("omarchy"), QStringLiteral("pipmark"))
        : QSettings(m_settingsFileOverride, QSettings::IniFormat);
    m_viewMode = qBound(0, settings.value(QStringLiteral("viewMode"), SplitView).toInt(), 2);
    m_paletteId = settings.value(QStringLiteral("paletteId"), QStringLiteral("omarchy")).toString();
    if (!paletteOrder().contains(m_paletteId))
        m_paletteId = QStringLiteral("omarchy");
    m_scanlinesEnabled = settings.value(QStringLiteral("scanlines"), true).toBool();
    m_scrollSyncEnabled = settings.value(QStringLiteral("scrollSync"), true).toBool();
    double rawSpeed = settings.value(QStringLiteral("scrollSpeed"), 1.5).toDouble();
    // Migrate legacy percentage values (e.g. 150 -> 1.5x).
    if (rawSpeed > 5.0)
        rawSpeed /= 100.0;
    m_scrollSpeed = qBound(0.5, std::round(rawSpeed * 10.0) / 10.0, 5.0);
    m_reducedMotion = settings.value(QStringLiteral("reducedMotion"), false).toBool();
    m_loadDemoOnStartup = settings.value(QStringLiteral("loadDemoOnStartup"), true).toBool();
    m_windowWidth = qMax(720, settings.value(QStringLiteral("windowWidth"), 1180).toInt());
    m_windowHeight = qMax(460, settings.value(QStringLiteral("windowHeight"), 760).toInt());
    m_splitRatio = qBound(0.25, settings.value(QStringLiteral("splitRatio"), 0.5).toDouble(), 0.75);
    m_fontSize = qBound(10, settings.value(QStringLiteral("fontSize"), 14).toInt(), 28);
    m_autosaveEnabled = settings.value(QStringLiteral("autosaveEnabled"), true).toBool();
    m_autosaveDelaySeconds = qBound(1, settings.value(QStringLiteral("autosaveDelaySeconds"), 5).toInt(), 300);
    m_defaultSaveDir = expandDirectoryPath(
        settings.value(QStringLiteral("defaultSaveDir"), defaultSaveDirectoryPath()).toString());
    m_leftNavVisible = settings.value(QStringLiteral("leftNavVisible"), false).toBool();
    m_leftNavWidth = qBound(180, settings.value(QStringLiteral("leftNavWidth"), 248).toInt(), 420);
    m_autoUpdateCheckEnabled = settings.value(QStringLiteral("autoUpdateCheckEnabled"), true).toBool();
    const QString savedFolder = settings.value(QStringLiteral("workspaceFolder")).toString();
    if (!savedFolder.isEmpty() && QDir(savedFolder).exists())
        m_folderManager->openFolder(savedFolder);
    m_spellCheckEnabled = settings.value(QStringLiteral("spellCheckEnabled"), true).toBool();
    m_grammarCheckEnabled = settings.value(QStringLiteral("grammarCheckEnabled"), true).toBool();
}

void Backend::saveSettings() {
    if (!m_persistSettings && m_settingsFileOverride.isEmpty())
        return;
    QSettings settings = m_settingsFileOverride.isEmpty()
        ? QSettings(QStringLiteral("omarchy"), QStringLiteral("pipmark"))
        : QSettings(m_settingsFileOverride, QSettings::IniFormat);
    settings.setValue(QStringLiteral("viewMode"), m_viewMode);
    settings.setValue(QStringLiteral("paletteId"), m_paletteId);
    settings.setValue(QStringLiteral("scanlines"), m_scanlinesEnabled);
    settings.setValue(QStringLiteral("scrollSync"), m_scrollSyncEnabled);
    settings.setValue(QStringLiteral("scrollSpeed"), m_scrollSpeed);
    settings.setValue(QStringLiteral("reducedMotion"), m_reducedMotion);
    settings.setValue(QStringLiteral("loadDemoOnStartup"), m_loadDemoOnStartup);
    settings.setValue(QStringLiteral("windowWidth"), m_windowWidth);
    settings.setValue(QStringLiteral("windowHeight"), m_windowHeight);
    settings.setValue(QStringLiteral("splitRatio"), m_splitRatio);
    settings.setValue(QStringLiteral("fontSize"), m_fontSize);
    settings.setValue(QStringLiteral("autosaveEnabled"), m_autosaveEnabled);
    settings.setValue(QStringLiteral("autosaveDelaySeconds"), m_autosaveDelaySeconds);
    settings.setValue(QStringLiteral("defaultSaveDir"), m_defaultSaveDir);
    settings.setValue(QStringLiteral("leftNavVisible"), m_leftNavVisible);
    settings.setValue(QStringLiteral("leftNavWidth"), m_leftNavWidth);
    settings.setValue(QStringLiteral("autoUpdateCheckEnabled"), m_autoUpdateCheckEnabled);
    settings.setValue(QStringLiteral("workspaceFolder"), m_folderManager ? m_folderManager->rootPath() : QString());
    settings.setValue(QStringLiteral("spellCheckEnabled"), m_spellCheckEnabled);
    settings.setValue(QStringLiteral("grammarCheckEnabled"), m_grammarCheckEnabled);
}

QString Backend::defaultSampleDocument() {
    return QStringLiteral(
        "# VAULT-TEC FIELD LOG // 101\n"
        "\n"
        "> **STATUS:** Operational — ==Right-click anywhere== in the editor for the\n"
        "> full Markdown icon menu, or use the `EDIT | SPLIT | PREVIEW` tabs above.\n"
        "\n"
        "## Mission Checklist\n"
        "\n"
        "- [x] Boot Pip-Mark 3000 phosphor terminal\n"
        "- [x] Verify live split-view rendering\n"
        "- [ ] Pack purified water & RadAway\n"
        "- [ ] Chart signal relay near Sector 4[^1]\n"
        "\n"
        "## Formatting Testbed\n"
        "\n"
        "Standard *italic*, **bold**, ***bold italic***, ~~redacted~~, ==classified==,\n"
        "and inline `holotape --verify` commands. Press `Ctrl+Shift+P` to cycle\n"
        "phosphor colors (`GREEN`, `AMBER`, `BLUE`, `WHITE`, `OMARCHY`).\n"
        "\n"
        "```sh\n"
        "# Check local Vault diagnostics\n"
        "pip-diag --radiation --battery --sync\n"
        "```\n"
        "\n"
        "## Supply Manifest\n"
        "\n"
        "| Item | Condition | Qty |\n"
        "| :--- | :---: | ---: |\n"
        "| Stimpak | Fresh | 4 |\n"
        "| Fusion Cell | Charged | 28 |\n"
        "| Sugar Bombs | ~~Expired~~ Fine | 2 |\n"
        "\n"
        "---\n"
        "\n"
        "### Quick Notes\n"
        "\n"
        "1. Right-click inside the editor to open the icon toolbar.\n"
        "2. Drag the center divider to resize the split view (double-click to reset).\n"
        "3. Visit [RobCo Field Archive](https://fallout.fandom.com) for specs.\n"
        "\n"
        "[^1]: Signal strength peaks after dusk at 104.2 MHz.\n");
}
