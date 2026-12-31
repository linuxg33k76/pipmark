#include "foldermanager.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <algorithm>

namespace {

constexpr int kMaxTreeDepth = 8;
constexpr int kMaxTreeEntries = 5000;

bool hasDotGit(const QString &dirPath) {
    if (dirPath.isEmpty())
        return false;
    return QFileInfo::exists(QDir(dirPath).filePath(QStringLiteral(".git")));
}

QString suffixLower(const QString &path) {
    return QFileInfo(path).suffix().toLower();
}

} // namespace

FolderManager::FolderManager(QObject *parent)
    : QObject(parent) {
    m_gitExecutable = QStandardPaths::findExecutable(QStringLiteral("git"));
    m_gitAvailable = !m_gitExecutable.isEmpty();
    m_refreshTimer.setSingleShot(true);
    m_refreshTimer.setInterval(250);
    connect(&m_refreshTimer, &QTimer::timeout, this, &FolderManager::refresh);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        m_refreshTimer.start();
    });
}

FolderManager::~FolderManager() {
    if (m_statusProc) {
        m_statusProc->disconnect(this);
        m_statusProc->kill();
        m_statusProc->waitForFinished(500);
    }
    if (m_opProc) {
        m_opProc->disconnect(this);
        m_opProc->kill();
        m_opProc->waitForFinished(500);
    }
}

QString FolderManager::rootName() const {
    if (m_rootPath.isEmpty())
        return {};
    const QString name = QFileInfo(m_rootPath).fileName();
    return name.isEmpty() ? m_rootPath : name;
}

QString FolderManager::gitRepoName() const {
    if (m_gitRepoRoot.isEmpty())
        return {};
    const QString name = QFileInfo(m_gitRepoRoot).fileName();
    return name.isEmpty() ? m_gitRepoRoot : name;
}

bool FolderManager::isMarkdownFile(const QString &path) {
    const QString ext = suffixLower(path);
    return ext == QStringLiteral("md")
        || ext == QStringLiteral("markdown")
        || ext == QStringLiteral("mdx");
}

bool FolderManager::isImageFile(const QString &path) {
    const QString ext = suffixLower(path);
    return ext == QStringLiteral("png")
        || ext == QStringLiteral("jpg")
        || ext == QStringLiteral("jpeg")
        || ext == QStringLiteral("webp")
        || ext == QStringLiteral("gif")
        || ext == QStringLiteral("bmp");
}

bool FolderManager::isTextFile(const QString &path) {
    if (isMarkdownFile(path))
        return true;
    const QString ext = suffixLower(path);
    static const QSet<QString> textExts{
        QStringLiteral("txt"), QStringLiteral("json"), QStringLiteral("toml"),
        QStringLiteral("yaml"), QStringLiteral("yml"), QStringLiteral("ini"),
        QStringLiteral("cfg"), QStringLiteral("conf"), QStringLiteral("csv"),
        QStringLiteral("tsv"), QStringLiteral("xml"), QStringLiteral("html"),
        QStringLiteral("css"), QStringLiteral("js"), QStringLiteral("ts"),
        QStringLiteral("py"), QStringLiteral("sh"), QStringLiteral("rs"),
        QStringLiteral("go"), QStringLiteral("cpp"), QStringLiteral("h"),
        QStringLiteral("c"), QStringLiteral("log"), QStringLiteral("rst"),
        QStringLiteral("org"), QStringLiteral("tex"), QStringLiteral("bib"),
        QStringLiteral("sql"), QStringLiteral("qml"), QStringLiteral("cmake"),
    };
    return textExts.contains(ext);
}

QString FolderManager::findEnclosingGitRepo(const QString &path) {
    if (path.isEmpty())
        return {};
    QFileInfo fi(path);
    QDir dir = fi.isDir() ? QDir(fi.absoluteFilePath()) : fi.dir();
    while (true) {
        if (hasDotGit(dir.absolutePath()))
            return QDir::cleanPath(dir.absolutePath());
        const QString before = QDir::cleanPath(dir.absolutePath());
        if (!dir.cdUp() || QDir::cleanPath(dir.absolutePath()) == before)
            break;
    }
    return {};
}

QString FolderManager::findFirstChildGitRepo(const QString &rootPath, int maxDepth) {
    if (rootPath.isEmpty() || maxDepth <= 0)
        return {};
    QDir root(rootPath);
    const QFileInfoList subdirs = root.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo &sub : subdirs) {
        const QString name = sub.fileName();
        if (name.startsWith('.'))
            continue;
        const QString abs = QDir::cleanPath(sub.absoluteFilePath());
        if (hasDotGit(abs))
            return abs;
    }
    if (maxDepth > 1) {
        for (const QFileInfo &sub : subdirs) {
            if (sub.fileName().startsWith('.'))
                continue;
            const QString nested = findFirstChildGitRepo(sub.absoluteFilePath(), maxDepth - 1);
            if (!nested.isEmpty())
                return nested;
        }
    }
    return {};
}

FolderManager::ParsedGitStatus FolderManager::parseGitStatusOutput(const QString &output) {
    ParsedGitStatus res;
    const QStringList lines = output.split(QChar('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        if (line.startsWith(QStringLiteral("## "))) {
            QString header = line.mid(3).trimmed();
            // Examples:
            //   "main...origin/main [ahead 2, behind 1]"
            //   "No commits yet on main"
            //   "HEAD (no branch)"
            if (header.startsWith(QStringLiteral("No commits yet on "))) {
                res.branch = header.mid(18).trimmed();
                continue;
            }
            const qsizetype bracketIdx = header.indexOf(QStringLiteral(" ["));
            QString trackPart;
            if (bracketIdx >= 0) {
                trackPart = header.mid(bracketIdx + 2);
                header = header.left(bracketIdx).trimmed();
                if (trackPart.endsWith(']'))
                    trackPart.chop(1);
            }
            const qsizetype dotsIdx = header.indexOf(QStringLiteral("..."));
            if (dotsIdx >= 0) {
                res.branch = header.left(dotsIdx).trimmed();
                res.hasUpstream = true;
            } else {
                res.branch = header;
                res.hasUpstream = false;
            }
            static const QRegularExpression aheadRe(QStringLiteral("ahead\\s+(\\d+)"));
            static const QRegularExpression behindRe(QStringLiteral("behind\\s+(\\d+)"));
            if (const auto am = aheadRe.match(trackPart); am.hasMatch())
                res.ahead = am.captured(1).toInt();
            if (const auto bm = behindRe.match(trackPart); bm.hasMatch())
                res.behind = bm.captured(1).toInt();
            continue;
        }
        // Any non-header status line represents a modified, staged, or untracked path.
        if (!line.trimmed().isEmpty())
            ++res.dirtyCount;
    }
    return res;
}

bool FolderManager::openFolder(const QString &path) {
    const QFileInfo fi(path.trimmed());
    if (!fi.exists() || !fi.isDir()) {
        emit statusNotice(tr("Folder not found: %1").arg(path), true);
        return false;
    }
    const QString clean = QDir::cleanPath(fi.absoluteFilePath());
    const bool changedRoot = (m_rootPath != clean);
    m_rootPath = clean;
    if (changedRoot) {
        m_expandedDirs.clear();
        m_gitStatusMessage.clear();
        m_gitStatusIsError = false;
    }
    // Expand the root's direct visible folder automatically when there's only
    // a single subfolder (e.g. ~/Journals -> private-journal-2027).
    const QDir rootDir(m_rootPath);
    QFileInfoList topDirs;
    for (const QFileInfo &child : rootDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!child.fileName().startsWith('.'))
            topDirs.append(child);
    }
    if (topDirs.size() == 1)
        m_expandedDirs.insert(QDir::cleanPath(topDirs.first().absoluteFilePath()));

    if (!m_activeFilePath.isEmpty() && m_activeFilePath.startsWith(m_rootPath + QLatin1Char('/'))) {
        QDir anc = QFileInfo(m_activeFilePath).dir();
        while (QDir::cleanPath(anc.absolutePath()).startsWith(m_rootPath)
               && QDir::cleanPath(anc.absolutePath()) != m_rootPath) {
            m_expandedDirs.insert(QDir::cleanPath(anc.absolutePath()));
            anc.cdUp();
        }
    }

    emit folderChanged();
    rebuildEntries();
    detectGitRepo();
    refreshGitStatus();
    emit statusNotice(tr("Opened folder: %1").arg(rootName()), false);
    return true;
}

void FolderManager::closeFolder() {
    if (m_rootPath.isEmpty())
        return;
    m_rootPath.clear();
    m_expandedDirs.clear();
    m_entries.clear();
    m_truncated = false;
    updateWatches({});
    m_gitRepoRoot.clear();
    m_gitBranch.clear();
    m_gitHasUpstream = false;
    m_gitDirtyCount = 0;
    m_gitAhead = 0;
    m_gitBehind = 0;
    m_gitStatusMessage.clear();
    m_gitStatusIsError = false;
    emit folderChanged();
    emit entriesChanged();
    emit gitChanged();
}

void FolderManager::refresh() {
    if (m_rootPath.isEmpty())
        return;
    rebuildEntries();
    if (!m_gitRepoRoot.isEmpty() && !QFileInfo::exists(m_gitRepoRoot))
        detectGitRepo();
    refreshGitStatus();
}

void FolderManager::toggleExpanded(const QString &dirPath) {
    const QString clean = QDir::cleanPath(dirPath);
    if (m_expandedDirs.contains(clean))
        m_expandedDirs.remove(clean);
    else
        m_expandedDirs.insert(clean);
    rebuildEntries();
    selectGitContextForPath(clean);
}

void FolderManager::setExpanded(const QString &dirPath, bool expanded) {
    const QString clean = QDir::cleanPath(dirPath);
    if (expanded) {
        if (m_expandedDirs.contains(clean))
            return;
        m_expandedDirs.insert(clean);
    } else {
        if (!m_expandedDirs.contains(clean))
            return;
        m_expandedDirs.remove(clean);
    }
    rebuildEntries();
}

void FolderManager::setActiveFilePath(const QString &filePath) {
    const QString clean = filePath.isEmpty() ? QString() : QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
    if (m_activeFilePath == clean)
        return;
    m_activeFilePath = clean;
    if (!m_rootPath.isEmpty()) {
        if (!m_activeFilePath.isEmpty() && m_activeFilePath.startsWith(m_rootPath + QLatin1Char('/'))) {
            QDir anc = QFileInfo(m_activeFilePath).dir();
            while (QDir::cleanPath(anc.absolutePath()).startsWith(m_rootPath)
                   && QDir::cleanPath(anc.absolutePath()) != m_rootPath) {
                m_expandedDirs.insert(QDir::cleanPath(anc.absolutePath()));
                anc.cdUp();
            }
        }
        rebuildEntries();
        selectGitContextForPath(m_activeFilePath);
    }
}

void FolderManager::selectGitContextForPath(const QString &path) {
    if (path.isEmpty())
        return;
    const QString enclosing = findEnclosingGitRepo(path);
    if (enclosing.isEmpty() || enclosing == m_gitRepoRoot)
        return;
    // Only switch away from a repo if the newly clicked path is inside our workspace.
    if (!m_rootPath.isEmpty()
        && !QDir::cleanPath(path).startsWith(m_rootPath))
        return;
    m_gitRepoRoot = enclosing;
    m_gitStatusMessage.clear();
    m_gitStatusIsError = false;
    emit gitChanged();
    refreshGitStatus();
}

void FolderManager::rebuildEntries() {
    m_entries.clear();
    m_truncated = false;
    QStringList watched;
    if (!m_rootPath.isEmpty() && QDir(m_rootPath).exists())
        collectDirectory(m_rootPath, 0, watched);
    updateWatches(watched);
    emit entriesChanged();
}

void FolderManager::collectDirectory(const QString &dirPath, int depth, QStringList &watchedDirs) {
    if (depth > kMaxTreeDepth || m_entries.size() >= kMaxTreeEntries) {
        m_truncated = true;
        return;
    }
    watchedDirs.append(dirPath);
    QDir dir(dirPath);
    QFileInfoList items = dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot);
    std::sort(items.begin(), items.end(), [](const QFileInfo &a, const QFileInfo &b) {
        if (a.isDir() != b.isDir())
            return a.isDir();
        return a.fileName().compare(b.fileName(), Qt::CaseInsensitive) < 0;
    });

    const QDir rootDir(m_rootPath);
    for (const QFileInfo &fi : items) {
        const QString name = fi.fileName();
        if (name.startsWith('.'))
            continue;
        if (m_entries.size() >= kMaxTreeEntries) {
            m_truncated = true;
            return;
        }
        const QString abs = QDir::cleanPath(fi.absoluteFilePath());
        const bool isDir = fi.isDir();
        const bool expanded = isDir && m_expandedDirs.contains(abs);
        const bool gitRepo = isDir && hasDotGit(abs);
        QVariantMap row{
            {QStringLiteral("name"), name},
            {QStringLiteral("path"), abs},
            {QStringLiteral("relativePath"), QDir::fromNativeSeparators(rootDir.relativeFilePath(abs))},
            {QStringLiteral("isDir"), isDir},
            {QStringLiteral("isGitRepo"), gitRepo},
            {QStringLiteral("isExpanded"), expanded},
            {QStringLiteral("depth"), depth},
            {QStringLiteral("isMarkdown"), !isDir && isMarkdownFile(abs)},
            {QStringLiteral("isText"), !isDir && isTextFile(abs)},
            {QStringLiteral("isImage"), !isDir && isImageFile(abs)},
            {QStringLiteral("isActive"), !isDir && abs == m_activeFilePath},
        };
        m_entries.append(row);
        if (expanded)
            collectDirectory(abs, depth + 1, watchedDirs);
    }
}

void FolderManager::updateWatches(const QStringList &dirs) {
    const QStringList current = m_watcher.directories();
    if (!current.isEmpty())
        m_watcher.removePaths(current);
    if (!dirs.isEmpty())
        m_watcher.addPaths(dirs);
}

void FolderManager::detectGitRepo() {
    QString found = findEnclosingGitRepo(m_rootPath);
    if (found.isEmpty() && !m_activeFilePath.isEmpty()) {
        const QString fileRepo = findEnclosingGitRepo(m_activeFilePath);
        if (!fileRepo.isEmpty() && fileRepo.startsWith(m_rootPath))
            found = fileRepo;
    }
    if (found.isEmpty())
        found = findFirstChildGitRepo(m_rootPath, 2);

    if (found == m_gitRepoRoot)
        return;
    m_gitRepoRoot = found;
    m_gitBranch.clear();
    m_gitHasUpstream = false;
    m_gitDirtyCount = 0;
    m_gitAhead = 0;
    m_gitBehind = 0;
    emit gitChanged();
}

void FolderManager::refreshGitStatus() {
    if (!m_gitAvailable || m_gitRepoRoot.isEmpty() || m_gitBusy)
        return;
    if (m_statusProc) {
        m_statusProc->disconnect(this);
        m_statusProc->kill();
        m_statusProc->deleteLater();
    }

    auto *proc = new QProcess(this);
    m_statusProc = proc;
    const QString repo = m_gitRepoRoot;
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, repo](int exitCode, QProcess::ExitStatus exitStatus) {
        const QString out = QString::fromUtf8(proc->readAllStandardOutput());
        proc->deleteLater();
        if (m_statusProc == proc)
            m_statusProc = nullptr;
        if (repo != m_gitRepoRoot)
            return;
        if (exitStatus != QProcess::NormalExit || exitCode != 0)
            return;
        const ParsedGitStatus parsed = parseGitStatusOutput(out);
        m_gitBranch = parsed.branch;
        m_gitHasUpstream = parsed.hasUpstream;
        m_gitAhead = parsed.ahead;
        m_gitBehind = parsed.behind;
        m_gitDirtyCount = parsed.dirtyCount;
        emit gitChanged();
    });
    proc->start(m_gitExecutable, {QStringLiteral("-C"), repo, QStringLiteral("status"),
                                  QStringLiteral("--porcelain=v1"), QStringLiteral("-b")});
}

void FolderManager::gitPull() {
    if (!m_gitAvailable) {
        setGitMessage(tr("Git is not installed."), true);
        return;
    }
    if (m_gitRepoRoot.isEmpty()) {
        setGitMessage(tr("No git repository found in this folder."), true);
        return;
    }
    if (m_gitBusy)
        return;
    startGitCommand(GitOp::Pull,
                    {QStringLiteral("-C"), m_gitRepoRoot, QStringLiteral("pull"), QStringLiteral("--ff-only")},
                    tr("PULLING..."));
}

void FolderManager::gitPushOnly() {
    if (!m_gitAvailable) {
        setGitMessage(tr("Git is not installed."), true);
        return;
    }
    if (m_gitRepoRoot.isEmpty()) {
        setGitMessage(tr("No git repository found in this folder."), true);
        return;
    }
    if (m_gitBusy)
        return;
    startGitCommand(GitOp::Push,
                    {QStringLiteral("-C"), m_gitRepoRoot, QStringLiteral("push")},
                    tr("PUSHING..."));
}

void FolderManager::gitCommitAndPush(const QString &message) {
    if (!m_gitAvailable) {
        setGitMessage(tr("Git is not installed."), true);
        return;
    }
    if (m_gitRepoRoot.isEmpty()) {
        setGitMessage(tr("No git repository found in this folder."), true);
        return;
    }
    if (m_gitBusy)
        return;
    const QString trimmed = message.trimmed();
    if (trimmed.isEmpty()) {
        setGitMessage(tr("Enter a commit message before pushing."), true);
        return;
    }
    m_pendingCommitMessage = trimmed;
    startGitCommand(GitOp::Add,
                    {QStringLiteral("-C"), m_gitRepoRoot, QStringLiteral("add"), QStringLiteral("-A")},
                    tr("STAGING..."));
}

void FolderManager::startGitCommand(GitOp op, const QStringList &args, const QString &label) {
    if (m_opProc) {
        m_opProc->disconnect(this);
        m_opProc->kill();
        m_opProc->deleteLater();
    }
    m_activeOp = op;
    setGitBusy(true, label);
    auto *proc = new QProcess(this);
    m_opProc = proc;
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, proc, op](int exitCode, QProcess::ExitStatus exitStatus) {
        const QString out = QString::fromUtf8(proc->readAllStandardOutput());
        const QString err = QString::fromUtf8(proc->readAllStandardError());
        proc->deleteLater();
        if (m_opProc == proc)
            m_opProc = nullptr;
        finishGitOp(op, exitCode, exitStatus, out, err);
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError) {
        if (m_opProc != proc)
            return;
        const QString err = proc->errorString();
        m_opProc = nullptr;
        proc->deleteLater();
        m_activeOp = GitOp::None;
        setGitBusy(false);
        setGitMessage(tr("Git failed: %1").arg(err), true);
    });
    proc->start(m_gitExecutable, args);
}

void FolderManager::finishGitOp(GitOp op, int exitCode, QProcess::ExitStatus exitStatus,
                                const QString &stdOut, const QString &stdErr) {
    const bool ok = (exitStatus == QProcess::NormalExit && exitCode == 0);
    const QString detail = firstUsefulLine(!stdErr.trimmed().isEmpty() ? stdErr : stdOut);

    if (op == GitOp::Add) {
        if (!ok) {
            m_activeOp = GitOp::None;
            setGitBusy(false);
            setGitMessage(tr("Git stage failed: %1").arg(detail), true);
            return;
        }
        startGitCommand(GitOp::Commit,
                        {QStringLiteral("-C"), m_gitRepoRoot, QStringLiteral("commit"),
                         QStringLiteral("-m"), m_pendingCommitMessage},
                        tr("COMMITTING..."));
        return;
    }

    if (op == GitOp::Commit) {
        if (!ok) {
            m_activeOp = GitOp::None;
            setGitBusy(false);
            setGitMessage(tr("Git commit failed: %1").arg(detail), true);
            refreshGitStatus();
            return;
        }
        startGitCommand(GitOp::Push,
                        {QStringLiteral("-C"), m_gitRepoRoot, QStringLiteral("push")},
                        tr("PUSHING..."));
        return;
    }

    m_activeOp = GitOp::None;
    setGitBusy(false);

    if (op == GitOp::Pull) {
        if (!ok) {
            setGitMessage(tr("Git pull failed: %1").arg(detail), true);
        } else {
            const QString msg = detail.isEmpty() ? tr("Git pull complete") : tr("Pull: %1").arg(detail);
            setGitMessage(msg, false);
            rebuildEntries();
            emit gitPullSucceeded(m_gitRepoRoot);
        }
        refreshGitStatus();
        return;
    }

    if (op == GitOp::Push) {
        if (!ok) {
            setGitMessage(tr("Git push failed: %1").arg(detail), true);
        } else {
            setGitMessage(tr("Git push complete (%1)").arg(gitRepoName()), false);
        }
        refreshGitStatus();
        return;
    }
}

void FolderManager::setGitMessage(const QString &message, bool isError) {
    m_gitStatusMessage = message;
    m_gitStatusIsError = isError;
    emit gitChanged();
    emit statusNotice(message, isError);
}

void FolderManager::setGitBusy(bool busy, const QString &label) {
    m_gitBusy = busy;
    m_gitActionLabel = label;
    emit gitChanged();
}

QString FolderManager::firstUsefulLine(const QString &text) {
    const QStringList lines = text.split(QChar('\n'), Qt::SkipEmptyParts);
    for (const QString &l : lines) {
        const QString t = l.trimmed();
        if (!t.isEmpty())
            return t.size() > 120 ? (t.left(117) + QStringLiteral("...")) : t;
    }
    return {};
}
