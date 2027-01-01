#pragma once

#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QStringList>

// Async git-backed updater for source-installed PipMark checkouts.
// Checks remote commits via `git fetch` without blocking the UI, refuses to
// overwrite uncommitted local changes, and updates via pull -> build -> install.
class UpdateManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY stateChanged)
    Q_PROPERTY(bool updating READ updating NOTIFY stateChanged)
    Q_PROPERTY(bool updateAvailable READ updateAvailable NOTIFY stateChanged)
    Q_PROPERTY(bool restartRequired READ restartRequired NOTIFY stateChanged)
    Q_PROPERTY(bool canApplyUpdate READ canApplyUpdate NOTIFY stateChanged)
    Q_PROPERTY(int commitsBehind READ commitsBehind NOTIFY stateChanged)
    Q_PROPERTY(QString currentCommit READ currentCommit NOTIFY stateChanged)
    Q_PROPERTY(QString remoteCommit READ remoteCommit NOTIFY stateChanged)
    Q_PROPERTY(QString sourceDir READ sourceDir NOTIFY stateChanged)
    Q_PROPERTY(QString installPrefix READ installPrefix NOTIFY stateChanged)
    Q_PROPERTY(QString branch READ branch NOTIFY stateChanged)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY stateChanged)
    Q_PROPERTY(bool statusIsError READ statusIsError NOTIFY stateChanged)
    Q_PROPERTY(QString latestSummary READ latestSummary NOTIFY stateChanged)
    Q_PROPERTY(QString lastChecked READ lastChecked NOTIFY stateChanged)
    Q_PROPERTY(bool repoDirty READ repoDirty NOTIFY stateChanged)

public:
    explicit UpdateManager(const QString &sourceDirOverride = {},
                           const QString &installPrefixOverride = {},
                           QObject *parent = nullptr);
    ~UpdateManager() override;

    bool available() const { return !m_sourceDir.isEmpty() && !m_gitExecutable.isEmpty(); }
    bool checking() const { return m_checking; }
    bool updating() const { return m_updating; }
    bool updateAvailable() const { return m_commitsBehind > 0; }
    bool restartRequired() const { return m_restartRequired; }
    bool canApplyUpdate() const;
    int commitsBehind() const { return m_commitsBehind; }
    QString currentCommit() const { return m_currentCommit; }
    QString remoteCommit() const { return m_remoteCommit; }
    QString sourceDir() const { return m_sourceDir; }
    QString installPrefix() const { return m_installPrefix; }
    QString branch() const { return m_branch; }
    QString statusMessage() const { return m_statusMessage; }
    bool statusIsError() const { return m_statusIsError; }
    QString latestSummary() const { return m_latestSummary; }
    QString lastChecked() const { return m_lastChecked; }
    bool repoDirty() const { return m_repoDirty; }

    void setSourceDir(const QString &dirPath);
    void setInstallPrefix(const QString &prefix);
    void setSkipBuildForTesting(bool skip) { m_skipBuild = skip; }

    Q_INVOKABLE void checkForUpdates(bool silent = false);
    Q_INVOKABLE void applyUpdate();
    Q_INVOKABLE bool restartApplication();

    static QString detectSourceDir();
    static QString detectInstallPrefix();
    static QString sourceDirConfigPath();
    static bool isWritablePrefix(const QString &prefix);
    static int parseAheadBehindCount(const QString &output);

signals:
    void stateChanged();
    void statusNotice(const QString &message, bool isError);
    void updateApplied();

private:
    enum class Op {
        None,
        Fetch,
        Pull,
        Configure,
        Build,
        Install
    };

    void startProcess(Op op, const QString &program, const QStringList &args,
                      const QString &workingDir);
    void finishOp(Op op, int exitCode, QProcess::ExitStatus exitStatus,
                  const QString &stdOut, const QString &stdErr);
    QString runGitSync(const QStringList &args, bool *ok = nullptr) const;
    bool inspectLocalAndRemote(QString *errorOut);
    void setStatus(const QString &message, bool isError, bool notify = true);
    static QString firstUsefulLine(const QString &text);

    QString m_gitExecutable;
    QString m_cmakeExecutable;
    QString m_sourceDir;
    QString m_installPrefix;
    QString m_branch;
    QString m_currentCommit;
    QString m_remoteCommit;
    QString m_latestSummary;
    QString m_lastChecked;
    QString m_statusMessage;
    bool m_statusIsError = false;
    int m_commitsBehind = 0;
    bool m_repoDirty = false;
    bool m_checking = false;
    bool m_updating = false;
    bool m_restartRequired = false;
    bool m_silentCheck = false;
    bool m_skipBuild = false;

    QPointer<QProcess> m_process;
    Op m_activeOp = Op::None;
};
