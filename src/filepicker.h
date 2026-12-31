#pragma once

#include <QObject>
#include <QUrl>

// Abstract file picker so the backend talks to xdg-desktop-portal in production
// while tests can substitute a fake without touching D-Bus.
class FilePicker : public QObject {
    Q_OBJECT

public:
    explicit FilePicker(QObject *parent = nullptr) : QObject(parent) {}
    ~FilePicker() override = default;

    virtual void openFile(const QString &folder = {}) = 0;
    virtual void saveFile(const QUrl &suggestedUrl) = 0;
    virtual void openFolder(const QString &folder = {}) { Q_UNUSED(folder); }

signals:
    void openSelected(const QUrl &url);
    void saveSelected(const QUrl &url);
    void folderSelected(const QUrl &url);
    void cancelled(bool forSave);
    void failed(const QString &message, bool forSave);
};
