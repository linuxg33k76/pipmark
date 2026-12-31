#pragma once

#include <QDBusConnection>
#include <QVariantMap>

#include "filepicker.h"

class QDBusPendingCallWatcher;

// Adapted from Omawrite/Omacut's PortalFilePicker: open and save dialogs go
// through xdg-desktop-portal's FileChooser so they always use the desktop's
// native out-of-process chooser rather than falling back to Qt's own dialog.
class PortalFilePicker : public FilePicker {
    Q_OBJECT

public:
    explicit PortalFilePicker(QObject *parent = nullptr,
                              const QDBusConnection &bus = QDBusConnection::sessionBus());
    ~PortalFilePicker() override;

    void openFile(const QString &folder = {}) override;
    void saveFile(const QUrl &suggestedUrl) override;
    void openFolder(const QString &folder = {}) override;

private slots:
    void handleResponse(uint response, const QVariantMap &results);

private:
    enum class Action { None, Open, Save, Folder };

    void requestFile(const QString &method, const QString &title, QVariantMap options, Action action);
    bool connectToRequestPath(const QString &path);
    void clearPending();
    void closePendingRequest();

    QDBusConnection m_bus;
    QString m_pendingPath;
    Action m_pendingAction = Action::None;
    // Bumped per request so a late reply for a replaced request is ignored.
    int m_pendingGeneration = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;
};
