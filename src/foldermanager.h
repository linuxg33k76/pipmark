#pragma once

#include <QFileSystemWatcher>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QSet>
#include <QTimer>
#include <QVariantList>

// Manages the opened workspace folder tree (collapsible left nav) and async
// Git status / pull / commit+push operations for git-enabled folders (including
// nested git repositories inside a parent container folder like ~/Journals).
class FolderManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString rootPath READ rootPath NOTIFY folderChanged)
    Q_PROPERTY(QString rootName READ rootName NOTIFY folderChanged)
    Q_PROPERTY(bool hasFolder READ hasFolder NOTIFY folderChanged)
    Q_PROPERTY(QVariantList entries READ entries NOTIFY entriesChanged)
    Q_PROPERTY(bool truncated READ truncated NOTIFY entriesChanged)
    Q_PROPERTY(bool gitAvailable READ gitAvailable CONSTANT)
    Q_PROPERTY(bool hasGitRepo READ hasGitRepo NOTIFY gitChanged)
    Q_PROPERTY(QString gitRepoRoot READ gitRepoRoot NOTIFY gitChanged)
    Q_PROPERTY(QString gitRepoName READ gitRepoName NOTIFY gitChanged)
    Q_PROPERTY(QString gitBranch READ gitBranch NOTIFY gitChanged)
    Q_PROPERTY(bool gitHasUpstream READ gitHasUpstream NOTIFY gitChanged)
    Q_PROPERTY(int gitDirtyCount READ gitDirtyCount NOTIFY gitChanged)
    Q_PROPERTY(int gitAhead READ gitAhead NOTIFY gitChanged)
    Q_PROPERTY(int gitBehind READ gitBehind NOTIFY gitChanged)
    Q_PROPERTY(bool gitBusy READ gitBusy NOTIFY gitChanged)
    Q_PROPERTY(QString gitActionLabel READ gitActionLabel NOTIFY gitChanged)
    Q_PROPERTY(QString gitStatusMessage READ gitStatusMessage NOTIFY gitChanged)
    Q_PROPERTY(bool gitStatusIsError READ gitStatusIsError NOTIFY gitChanged)

public:
    explicit FolderManager(QObject *parent = nullptr);
    ~FolderManager() override;

    QString rootPath() const { return m_rootPath; }
    QString rootName() const;
    bool hasFolder() const { return !m_rootPath.isEmpty(); }
    QVariantList entries() const { return m_entries; }
    bool truncated() const { return m_truncated; }

    bool gitAvailable() const { return m_gitAvailable; }
    bool hasGitRepo() const { return !m_gitRepoRoot.isEmpty(); }
    QString gitRepoRoot() const { return m_gitRepoRoot; }
    QString gitRepoName() const;
    QString gitBranch() const { return m_gitBranch; }
    bool gitHasUpstream() const { return m_gitHasUpstream; }
    int gitDirtyCount() const { return m_gitDirtyCount; }
    int gitAhead() const { return m_gitAhead; }
    int gitBehind() const { return m_gitBehind; }
    bool gitBusy() const { return m_gitBusy; }
    QString gitActionLabel() const { return m_gitActionLabel; }
    QString gitStatusMessage() const { return m_gitStatusMessage; }
    bool gitStatusIsError() const { return m_gitStatusIsError; }

    Q_INVOKABLE bool openFolder(const QString &path);
    Q_INVOKABLE void closeFolder();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void toggleExpanded(const QString &dirPath);
    Q_INVOKABLE void setExpanded(const QString &dirPath, bool expanded);
    Q_INVOKABLE void setActiveFilePath(const QString &filePath);
    Q_INVOKABLE void selectGitContextForPath(const QString &path);

    Q_INVOKABLE void refreshGitStatus();
    Q_INVOKABLE void gitPull();
    Q_INVOKABLE void gitPushOnly();
    Q_INVOKABLE void gitCommitAndPush(const QString &message);

    static bool isMarkdownFile(const QString &path);
    static bool isTextFile(const QString &path);
    static bool isImageFile(const QString &path);
    static QString findEnclosingGitRepo(const QString &path);
    static QString findFirstChildGitRepo(const QString &rootPath, int maxDepth = 2);

    // Parses `git status --porcelain=v1 -b` output (public for unit testing).
    struct ParsedGitStatus {
        QString branch;
        bool hasUpstream = false;
        int ahead = 0;
        int behind = 0;
        int dirtyCount = 0;
    };
    static ParsedGitStatus parseGitStatusOutput(const QString &output);

signals:
    void folderChanged();
    void entriesChanged();
    void gitChanged();
    void statusNotice(const QString &message, bool isError);
    void gitPullSucceeded(const QString &repoRoot);

private:
    enum class GitOp {
        None,
        Status,
        Pull,
        Add,
        Commit,
        Push
    };

    void rebuildEntries();
    void collectDirectory(const QString &dirPath, int depth, QStringList &watchedDirs);
    void updateWatches(const QStringList &dirs);
    void detectGitRepo();
    void startGitCommand(GitOp op, const QStringList &args, const QString &label);
    void finishGitOp(GitOp op, int exitCode, QProcess::ExitStatus exitStatus,
                     const QString &stdOut, const QString &stdErr);
    void setGitMessage(const QString &message, bool isError);
    void setGitBusy(bool busy, const QString &label = {});
    static QString firstUsefulLine(const QString &text);

    QString m_rootPath;
    QString m_activeFilePath;
    QSet<QString> m_expandedDirs;
    QVariantList m_entries;
    bool m_truncated = false;
    QFileSystemWatcher m_watcher;
    QTimer m_refreshTimer;

    bool m_gitAvailable = false;
    QString m_gitExecutable;
    QString m_gitRepoRoot;
    QString m_gitBranch;
    bool m_gitHasUpstream = false;
    int m_gitDirtyCount = 0;
    int m_gitAhead = 0;
    int m_gitBehind = 0;
    bool m_gitBusy = false;
    QString m_gitActionLabel;
    QString m_gitStatusMessage;
    bool m_gitStatusIsError = false;
    QString m_pendingCommitMessage;
    GitOp m_activeOp = GitOp::None;
    QPointer<QProcess> m_statusProc;
    QPointer<QProcess> m_opProc;
};
