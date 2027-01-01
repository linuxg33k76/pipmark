#include "updatemanager.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QThread>

namespace {

bool isPipMarkSourceCheckout(const QString &path) {
    if (path.isEmpty())
        return false;
    const QDir dir(path);
    return dir.exists(QStringLiteral(".git"))
        && dir.exists(QStringLiteral("CMakeLists.txt"))
        && dir.exists(QStringLiteral("src/backend.h"));
}

} // namespace

UpdateManager::UpdateManager(const QString &sourceDirOverride,
                             const QString &installPrefixOverride,
                             QObject *parent)
    : QObject(parent) {
    m_gitExecutable = QStandardPaths::findExecutable(QStringLiteral("git"));
    m_cmakeExecutable = QStandardPaths::findExecutable(QStringLiteral("cmake"));

    const QString resolvedSource = sourceDirOverride.isEmpty()
        ? detectSourceDir()
        : QDir::cleanPath(sourceDirOverride);
    m_sourceDir = isPipMarkSourceCheckout(resolvedSource) ? resolvedSource : QString();
    m_installPrefix = installPrefixOverride.isEmpty()
        ? detectInstallPrefix()
        : QDir::cleanPath(installPrefixOverride);

    if (!available()) {
        if (m_gitExecutable.isEmpty())
            m_statusMessage = tr("Git is not installed.");
        else
            m_statusMessage = tr("No local PipMark source repository found. Run ./install.sh to link updates.");
        m_statusIsError = false;
    } else {
        m_currentCommit = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--short"), QStringLiteral("HEAD")}).trimmed();
        m_branch = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--abbrev-ref"), QStringLiteral("HEAD")}).trimmed();
        m_statusMessage = tr("Ready to check for updates.");
    }
}

UpdateManager::~UpdateManager() {
    if (m_process) {
        m_process->disconnect(this);
        if (m_process->state() != QProcess::NotRunning) {
            m_process->kill();
            m_process->waitForFinished(1500);
        }
    }
}

QString UpdateManager::sourceDirConfigPath() {
    const QString configBase = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    return QDir(configBase).filePath(QStringLiteral("omarchy/pipmark/source_dir"));
}

QString UpdateManager::detectSourceDir() {
    // 1. Path recorded by ./install.sh.
    QFile cfg(sourceDirConfigPath());
    if (cfg.open(QIODevice::ReadOnly)) {
        const QString saved = QDir::cleanPath(QString::fromUtf8(cfg.readAll()).trimmed());
        if (isPipMarkSourceCheckout(saved))
            return saved;
    }

    // 2. Running directly out of <repo>/build/pipmark.
    const QString appDir = QCoreApplication::applicationDirPath();
    if (!appDir.isEmpty()) {
        const QString parent = QDir::cleanPath(appDir + QStringLiteral("/.."));
        if (isPipMarkSourceCheckout(parent))
            return parent;
    }

    // 3. Common local development checkout location.
    const QString homeRepo = QDir::home().filePath(QStringLiteral("code/pipmark"));
    if (isPipMarkSourceCheckout(homeRepo))
        return QDir::cleanPath(homeRepo);

    return {};
}

QString UpdateManager::detectInstallPrefix() {
    const QString appPath = QCoreApplication::applicationFilePath();
    if (!appPath.isEmpty()) {
        const QFileInfo fi(appPath);
        const QDir binDir = fi.dir();
        if (binDir.dirName() == QStringLiteral("bin")) {
            QDir prefixDir = binDir;
            if (prefixDir.cdUp()) {
                const QString prefix = QDir::cleanPath(prefixDir.absolutePath());
                if (!prefix.isEmpty() && prefix != QStringLiteral("/"))
                    return prefix;
            }
        }
    }
    return QDir::cleanPath(QDir::home().filePath(QStringLiteral(".local")));
}

bool UpdateManager::isWritablePrefix(const QString &prefix) {
    if (prefix.isEmpty())
        return false;
    const QString clean = QDir::cleanPath(prefix);
    if (clean == QStringLiteral("/usr") || clean == QStringLiteral("/opt"))
        return false;
    QFileInfo binInfo(clean + QStringLiteral("/bin"));
    if (binInfo.exists())
        return binInfo.isWritable();
    QFileInfo rootInfo(clean);
    if (rootInfo.exists())
        return rootInfo.isWritable();
    QDir parent(clean);
    while (parent.cdUp()) {
        QFileInfo pi(parent.absolutePath());
        if (pi.exists())
            return pi.isWritable();
    }
    return false;
}

int UpdateManager::parseAheadBehindCount(const QString &output) {
    bool ok = false;
    const int n = output.trimmed().toInt(&ok);
    return ok && n >= 0 ? n : 0;
}

bool UpdateManager::canApplyUpdate() const {
    return available()
        && !m_checking
        && !m_updating
        && m_commitsBehind > 0
        && !m_repoDirty
        && (m_skipBuild || (!m_cmakeExecutable.isEmpty() && isWritablePrefix(m_installPrefix)));
}

void UpdateManager::setSourceDir(const QString &dirPath) {
    const QString clean = QDir::cleanPath(dirPath);
    m_sourceDir = isPipMarkSourceCheckout(clean) ? clean : QString();
    m_commitsBehind = 0;
    m_latestSummary.clear();
    m_remoteCommit.clear();
    m_repoDirty = false;
    m_restartRequired = false;
    if (available()) {
        m_currentCommit = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--short"), QStringLiteral("HEAD")}).trimmed();
        m_branch = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--abbrev-ref"), QStringLiteral("HEAD")}).trimmed();
        setStatus(tr("Ready to check for updates."), false, false);
    } else {
        m_currentCommit.clear();
        m_branch.clear();
        setStatus(tr("No local PipMark source repository found. Run ./install.sh to link updates."), false, false);
    }
    emit stateChanged();
}

void UpdateManager::setInstallPrefix(const QString &prefix) {
    m_installPrefix = QDir::cleanPath(prefix);
    emit stateChanged();
}

QString UpdateManager::runGitSync(const QStringList &args, bool *ok) const {
    if (m_gitExecutable.isEmpty() || m_sourceDir.isEmpty()) {
        if (ok)
            *ok = false;
        return {};
    }
    QProcess proc;
    proc.setWorkingDirectory(m_sourceDir);
    proc.start(m_gitExecutable, args);
    if (!proc.waitForFinished(5000) || proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        if (ok)
            *ok = false;
        return {};
    }
    if (ok)
        *ok = true;
    return QString::fromUtf8(proc.readAllStandardOutput());
}

void UpdateManager::checkForUpdates(bool silent) {
    if (m_checking || m_updating)
        return;
    if (!available()) {
        if (!silent)
            setStatus(tr("No local PipMark source repository found. Run ./install.sh to link updates."), false, true);
        return;
    }
    m_silentCheck = silent;
    m_checking = true;
    setStatus(tr("Checking for updates..."), false, false);
    startProcess(Op::Fetch, m_gitExecutable,
                 {QStringLiteral("fetch"), QStringLiteral("--quiet")}, m_sourceDir);
}

void UpdateManager::applyUpdate() {
    if (m_checking || m_updating)
        return;
    if (!available()) {
        setStatus(tr("No local PipMark source repository found. Run ./install.sh to link updates."), true, true);
        return;
    }
    if (m_repoDirty) {
        setStatus(tr("Local source changes detected. Commit or stash them before updating."), true, true);
        return;
    }
    if (!m_skipBuild && !isWritablePrefix(m_installPrefix)) {
        setStatus(tr("Install prefix %1 is not writable. Update with your package manager.").arg(m_installPrefix),
                  true, true);
        return;
    }
    if (!m_skipBuild && m_cmakeExecutable.isEmpty()) {
        setStatus(tr("CMake is required to build updates."), true, true);
        return;
    }
    m_updating = true;
    setStatus(tr("Pulling latest updates..."), false, true);
    startProcess(Op::Pull, m_gitExecutable,
                 {QStringLiteral("pull"), QStringLiteral("--ff-only")}, m_sourceDir);
}

bool UpdateManager::restartApplication() {
    const QString appPath = QCoreApplication::applicationFilePath();
    if (appPath.isEmpty())
        return false;
    QStringList args = QCoreApplication::arguments();
    if (!args.isEmpty())
        args.removeFirst();
    const bool started = QProcess::startDetached(appPath, args);
    if (started)
        QCoreApplication::quit();
    return started;
}

void UpdateManager::startProcess(Op op, const QString &program, const QStringList &args,
                                 const QString &workingDir) {
    if (m_process) {
        m_process->disconnect(this);
        m_process->deleteLater();
    }
    m_activeOp = op;
    auto *proc = new QProcess(this);
    m_process = proc;
    proc->setWorkingDirectory(workingDir);
    proc->setProcessChannelMode(QProcess::SeparateChannels);

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, op](int exitCode, QProcess::ExitStatus status) {
        const QString out = QString::fromUtf8(proc->readAllStandardOutput());
        const QString err = QString::fromUtf8(proc->readAllStandardError());
        proc->deleteLater();
        if (m_process == proc)
            m_process.clear();
        m_activeOp = Op::None;
        finishOp(op, exitCode, status, out, err);
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc, op](QProcess::ProcessError) {
        if (proc->state() != QProcess::NotRunning)
            return;
        const QString err = proc->errorString();
        proc->deleteLater();
        if (m_process == proc)
            m_process.clear();
        m_activeOp = Op::None;
        finishOp(op, -1, QProcess::CrashExit, {}, err);
    });

    proc->start(program, args);
}

bool UpdateManager::inspectLocalAndRemote(QString *errorOut) {
    bool ok = false;
    m_currentCommit = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--short"), QStringLiteral("HEAD")}).trimmed();
    m_branch = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--abbrev-ref"), QStringLiteral("HEAD")}).trimmed();

    const QString dirtyOut = runGitSync({QStringLiteral("status"), QStringLiteral("--porcelain")}, &ok);
    m_repoDirty = ok && !dirtyOut.trimmed().isEmpty();

    QString upstream = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--abbrev-ref"),
                                   QStringLiteral("--symbolic-full-name"), QStringLiteral("@{u}")}, &ok).trimmed();
    if (!ok || upstream.isEmpty()) {
        // Fall back to origin/<current-branch> if upstream tracking isn't set.
        if (!m_branch.isEmpty() && m_branch != QStringLiteral("HEAD")) {
            const QString candidate = QStringLiteral("origin/") + m_branch;
            runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--verify"), candidate}, &ok);
            if (ok)
                upstream = candidate;
        }
    }
    if (upstream.isEmpty()) {
        if (errorOut)
            *errorOut = tr("No upstream branch configured for updates.");
        return false;
    }

    m_remoteCommit = runGitSync({QStringLiteral("rev-parse"), QStringLiteral("--short"), upstream}).trimmed();
    const QString countOut = runGitSync({QStringLiteral("rev-list"), QStringLiteral("--count"),
                                         QStringLiteral("HEAD..") + upstream}, &ok);
    if (!ok) {
        if (errorOut)
            *errorOut = tr("Could not compare local and remote commits.");
        return false;
    }
    m_commitsBehind = parseAheadBehindCount(countOut);
    if (m_commitsBehind > 0) {
        const QString logOut = runGitSync({QStringLiteral("log"), QStringLiteral("--oneline"),
                                           QStringLiteral("-n"), QStringLiteral("1"),
                                           QStringLiteral("HEAD..") + upstream});
        m_latestSummary = logOut.trimmed();
    } else {
        m_latestSummary.clear();
    }
    return true;
}

void UpdateManager::finishOp(Op op, int exitCode, QProcess::ExitStatus exitStatus,
                             const QString &stdOut, const QString &stdErr) {
    const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
    const QString detail = firstUsefulLine(stdErr.isEmpty() ? stdOut : stdErr);

    if (op == Op::Fetch) {
        m_checking = false;
        m_lastChecked = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm"));
        if (!ok) {
            const QString msg = detail.isEmpty()
                ? tr("Update check failed.")
                : tr("Update check failed: %1").arg(detail);
            setStatus(msg, true, !m_silentCheck);
            return;
        }
        QString inspectErr;
        if (!inspectLocalAndRemote(&inspectErr)) {
            setStatus(inspectErr, true, !m_silentCheck);
            return;
        }
        if (m_commitsBehind > 0) {
            QString msg = tr("%Ln update(s) available.", "", m_commitsBehind);
            if (m_repoDirty)
                msg = tr("%Ln update(s) available (local edits detected).", "", m_commitsBehind);
            else if (!isWritablePrefix(m_installPrefix) && !m_skipBuild)
                msg = tr("%Ln update(s) available (managed externally).", "", m_commitsBehind);
            setStatus(msg, false, true);
        } else {
            setStatus(tr("PipMark is up to date (%1).").arg(m_currentCommit), false, !m_silentCheck);
        }
        return;
    }

    if (op == Op::Pull) {
        if (!ok) {
            m_updating = false;
            const QString msg = detail.isEmpty()
                ? tr("Update pull failed.")
                : tr("Update pull failed: %1").arg(detail);
            setStatus(msg, true, true);
            return;
        }
        if (m_skipBuild) {
            m_updating = false;
            inspectLocalAndRemote(nullptr);
            m_restartRequired = true;
            setStatus(tr("Update complete (%1). Restart PipMark to apply.").arg(m_currentCommit), false, true);
            emit updateApplied();
            return;
        }
        const QString buildDir = m_sourceDir + QStringLiteral("/build");
        if (!QFileInfo::exists(buildDir + QStringLiteral("/CMakeCache.txt"))) {
            setStatus(tr("Configuring update build..."), false, false);
            startProcess(Op::Configure, m_cmakeExecutable,
                         {QStringLiteral("-S"), m_sourceDir,
                          QStringLiteral("-B"), buildDir,
                          QStringLiteral("-DCMAKE_BUILD_TYPE=Release")},
                         m_sourceDir);
            return;
        }
        setStatus(tr("Building update..."), false, false);
        const int jobs = qMax(1, QThread::idealThreadCount());
        startProcess(Op::Build, m_cmakeExecutable,
                     {QStringLiteral("--build"), buildDir,
                      QStringLiteral("-j"), QString::number(jobs)},
                     m_sourceDir);
        return;
    }

    if (op == Op::Configure) {
        if (!ok) {
            m_updating = false;
            const QString msg = detail.isEmpty()
                ? tr("Update configure failed.")
                : tr("Update configure failed: %1").arg(detail);
            setStatus(msg, true, true);
            return;
        }
        setStatus(tr("Building update..."), false, false);
        const int jobs = qMax(1, QThread::idealThreadCount());
        startProcess(Op::Build, m_cmakeExecutable,
                     {QStringLiteral("--build"), m_sourceDir + QStringLiteral("/build"),
                      QStringLiteral("-j"), QString::number(jobs)},
                     m_sourceDir);
        return;
    }

    if (op == Op::Build) {
        if (!ok) {
            m_updating = false;
            const QString msg = detail.isEmpty()
                ? tr("Update build failed.")
                : tr("Update build failed: %1").arg(detail);
            setStatus(msg, true, true);
            return;
        }
        setStatus(tr("Installing update..."), false, false);
        startProcess(Op::Install, m_cmakeExecutable,
                     {QStringLiteral("--install"), m_sourceDir + QStringLiteral("/build"),
                      QStringLiteral("--prefix"), m_installPrefix},
                     m_sourceDir);
        return;
    }

    if (op == Op::Install) {
        m_updating = false;
        if (!ok) {
            const QString msg = detail.isEmpty()
                ? tr("Update install failed.")
                : tr("Update install failed: %1").arg(detail);
            setStatus(msg, true, true);
            return;
        }
        // Keep desktop entry Exec= pointed at the installed binary if off PATH.
        const QString desktopPath = m_installPrefix + QStringLiteral("/share/applications/pipmark.desktop");
        const QString pathEnv = qEnvironmentVariable("PATH");
        const QString binDir = m_installPrefix + QStringLiteral("/bin");
        if (!pathEnv.split(QLatin1Char(':')).contains(binDir) && QFileInfo::exists(desktopPath)) {
            QFile f(desktopPath);
            if (f.open(QIODevice::ReadOnly)) {
                QString txt = QString::fromUtf8(f.readAll());
                f.close();
                const QString updated = txt.replace(QStringLiteral("Exec=pipmark "),
                                                    QStringLiteral("Exec=%1/pipmark ").arg(binDir));
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    f.write(updated.toUtf8());
                    f.close();
                }
            }
        }
        inspectLocalAndRemote(nullptr);
        m_restartRequired = true;
        setStatus(tr("Update complete (%1). Restart PipMark to apply.").arg(m_currentCommit), false, true);
        emit updateApplied();
    }
}

void UpdateManager::setStatus(const QString &message, bool isError, bool notify) {
    m_statusMessage = message;
    m_statusIsError = isError;
    emit stateChanged();
    if (notify && !message.isEmpty())
        emit statusNotice(message, isError);
}

QString UpdateManager::firstUsefulLine(const QString &text) {
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty())
            return trimmed.left(140);
    }
    return {};
}
