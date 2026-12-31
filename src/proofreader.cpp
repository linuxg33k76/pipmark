#include "proofreader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <algorithm>

namespace {

QString defaultUserDictPath() {
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    const QString dir = base.isEmpty()
        ? QDir::home().filePath(QStringLiteral(".config/omarchy/pipmark"))
        : base;
    return QDir(dir).filePath(QStringLiteral("dictionary.txt"));
}

void maskSpan(QString &masked, qsizetype start, qsizetype len) {
    const qsizetype end = qMin(masked.size(), start + len);
    for (qsizetype i = qMax<qsizetype>(0, start); i < end; ++i) {
        if (masked[i] != QChar('\n'))
            masked[i] = QChar(' ');
    }
}

bool isValidCustomWord(const QString &word) {
    const QString w = word.trimmed();
    if (w.isEmpty() || w.size() > 64)
        return false;
    for (QChar c : w) {
        if (c.isSpace() || c.category() == QChar::Other_Control)
            return false;
    }
    return true;
}

bool isAcronymOrCodeToken(const QString &word) {
    if (word.size() <= 1)
        return false;
    bool hasDigit = false;
    bool allUpperOrSymbol = true;
    for (QChar c : word) {
        if (c.isDigit())
            hasDigit = true;
        if (c.isLetter() && !c.isUpper())
            allUpperOrSymbol = false;
    }
    if (hasDigit)
        return true;
    // Skip short ALL-CAPS acronyms (e.g. CRT, PNG, JPG, SRC, HTML, QTY).
    if (allUpperOrSymbol && word.size() <= 6)
        return true;
    return false;
}

bool isVowelSound(const QString &nextWord) {
    const QString w = nextWord.trimmed();
    if (w.isEmpty())
        return false;
    const QString lower = w.toLower();

    // Common silent-h words take "an".
    static const QStringList silentH = {
        QStringLiteral("hour"), QStringLiteral("honest"), QStringLiteral("honor"),
        QStringLiteral("honour"), QStringLiteral("heir"), QStringLiteral("herb")
    };
    for (const QString &prefix : silentH) {
        if (lower.startsWith(prefix))
            return true;
    }

    // Consonant-sound vowel openings take "a".
    static const QStringList ySoundPrefixes = {
        QStringLiteral("uni"), QStringLiteral("use"), QStringLiteral("usu"),
        QStringLiteral("euro"), QStringLiteral("one"), QStringLiteral("once"),
        QStringLiteral("ubiquit"), QStringLiteral("ukulel"), QStringLiteral("utensil"),
        QStringLiteral("util")
    };
    for (const QString &prefix : ySoundPrefixes) {
        if (lower.startsWith(prefix) && !lower.startsWith(QStringLiteral("unin"))
            && !lower.startsWith(QStringLiteral("unim")) && !lower.startsWith(QStringLiteral("unif"))
            && !lower.startsWith(QStringLiteral("unid"))) {
            // Refine: "unidentified" / "unimportant" / "uninteresting" take "an",
            // while "uniform" / "unique" / "unit" / "university" / "user" take "a".
            if (lower.startsWith(QStringLiteral("unif")))
                return false;
            return false;
        }
    }

    // Handle short uppercase acronyms spoken by letter name (e.g. "an HTML", "an FBI", "a URL").
    if (w.size() >= 2 && w.size() <= 5) {
        bool allUpper = true;
        for (QChar c : w) {
            if (!c.isUpper()) {
                allUpper = false;
                break;
            }
        }
        if (allUpper) {
            const QChar first = w[0];
            return QStringLiteral("AEFHILMNORSX").contains(first);
        }
    }

    const QChar first = lower[0];
    return QStringLiteral("aeiou").contains(first);
}

bool isAbbreviationBeforeDot(const QString &text, qsizetype dotPos) {
    qsizetype start = dotPos;
    while (start > 0 && (text[start - 1].isLetter() || text[start - 1] == QChar('.')))
        --start;
    const QString token = text.mid(start, dotPos - start).toLower();
    static const QSet<QString> abbrevs = {
        QStringLiteral("mr"), QStringLiteral("mrs"), QStringLiteral("ms"),
        QStringLiteral("dr"), QStringLiteral("prof"), QStringLiteral("sr"),
        QStringLiteral("jr"), QStringLiteral("st"), QStringLiteral("vs"),
        QStringLiteral("etc"), QStringLiteral("e.g"), QStringLiteral("i.e"),
        QStringLiteral("fig"), QStringLiteral("no"), QStringLiteral("vol"),
        QStringLiteral("approx"), QStringLiteral("dept"), QStringLiteral("inc")
    };
    return abbrevs.contains(token) || token.size() == 1;
}

QString capitalizeFirst(const QString &word) {
    if (word.isEmpty())
        return word;
    return word[0].toUpper() + word.mid(1);
}

QString matchCase(const QString &source, const QString &replacement) {
    if (source.isEmpty() || replacement.isEmpty())
        return replacement;
    if (source[0].isUpper())
        return capitalizeFirst(replacement);
    return replacement;
}

bool overlapsAny(const QVector<ProofIssue> &list, int start, int end) {
    for (const ProofIssue &it : list) {
        if (start < it.end && end > it.start)
            return true;
    }
    return false;
}

} // namespace

Proofreader::Proofreader(const QString &dictionaryPath,
                         const QString &hunspellDictBase,
                         QObject *parent)
    : QObject(parent)
    , m_userDictPath(dictionaryPath.isEmpty() ? defaultUserDictPath() : dictionaryPath) {
    m_hunspellExecutable = QStandardPaths::findExecutable(QStringLiteral("hunspell"));
    m_hunspellDictBase = findHunspellDictionary(hunspellDictBase);

    if (m_hunspellExecutable.isEmpty()) {
        m_dictionaryError = tr("Hunspell not found — install hunspell for spell checking");
    } else if (m_hunspellDictBase.isEmpty()) {
        m_dictionaryError = tr("No Hunspell dictionary found — install hunspell-en_us");
    }

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(380);
    connect(&m_debounce, &QTimer::timeout, this, [this] {
        checkNow(m_pendingText);
    });

    // Only show a checking indicator after 300ms so fast checks never flicker.
    m_loadingTimer.setSingleShot(true);
    m_loadingTimer.setInterval(300);
    connect(&m_loadingTimer, &QTimer::timeout, this, [this] {
        if (!m_checking && m_hunspellProcess && m_hunspellProcess->state() != QProcess::NotRunning) {
            m_checking = true;
            emit checkingChanged();
        }
    });

    loadUserDictionary();
}

Proofreader::~Proofreader() {
    if (m_hunspellProcess) {
        m_hunspellProcess->disconnect(this);
        if (m_hunspellProcess->state() != QProcess::NotRunning) {
            m_hunspellProcess->kill();
            m_hunspellProcess->waitForFinished(500);
        }
    }
}

QString Proofreader::findHunspellDictionary(const QString &overrideBase) {
    if (!overrideBase.isEmpty()) {
        if (QFileInfo::exists(overrideBase + QStringLiteral(".dic"))
            && QFileInfo::exists(overrideBase + QStringLiteral(".aff"))) {
            return overrideBase;
        }
        return {};
    }

    const QStringList searchDirs = {
        QDir::home().filePath(QStringLiteral(".local/share/hunspell")),
        QStringLiteral("/usr/local/share/hunspell"),
        QStringLiteral("/usr/share/hunspell"),
        QStringLiteral("/usr/share/myspell"),
        QStringLiteral("/usr/share/myspell/dicts"),
        // Fallback if a bundled English Hunspell dictionary is already installed on disk.
        QStringLiteral("/usr/share/typora/resources/node_modules/spellchecker/vendor/hunspell_dictionaries"),
        QStringLiteral("/usr/share/typora/resources/packages/node-spellchecker/vendor/hunspell_dictionaries")
    };

    const QStringList preferredNames = {
        QStringLiteral("en_US"),
        QStringLiteral("en_GB"),
        QStringLiteral("en_CA"),
        QStringLiteral("en_AU"),
        QStringLiteral("en")
    };

    for (const QString &dirPath : searchDirs) {
        QDir dir(dirPath);
        if (!dir.exists())
            continue;
        for (const QString &name : preferredNames) {
            const QString base = dir.filePath(name);
            if (QFileInfo::exists(base + QStringLiteral(".dic"))
                && QFileInfo::exists(base + QStringLiteral(".aff"))) {
                return base;
            }
        }
    }

    for (const QString &dirPath : searchDirs) {
        QDir dir(dirPath);
        if (!dir.exists())
            continue;
        const QStringList dics = dir.entryList({QStringLiteral("*.dic")}, QDir::Files);
        for (const QString &dic : dics) {
            const QString base = dir.filePath(dic.left(dic.size() - 4));
            if (QFileInfo::exists(base + QStringLiteral(".aff")))
                return base;
        }
    }

    return {};
}

int Proofreader::lineNumberAt(const QString &text, int pos) {
    const int clamped = qBound(0, pos, text.size());
    return text.left(clamped).count(QChar('\n')) + 1;
}

QString Proofreader::maskMarkdown(const QString &text) {
    QString masked = text;

    // 1. Mask fenced code blocks line-by-line (preserve newlines so offsets stay identical).
    {
        QString activeFence;
        qsizetype pos = 0;
        while (pos < masked.size()) {
            qsizetype nl = masked.indexOf(QChar('\n'), pos);
            const qsizetype end = (nl < 0) ? masked.size() : nl;
            const QString line = text.mid(pos, end - pos);
            const QString trimmed = line.trimmed();
            if (!activeFence.isEmpty()) {
                maskSpan(masked, pos, end - pos);
                if (trimmed.startsWith(activeFence))
                    activeFence.clear();
            } else if (trimmed.startsWith(QStringLiteral("```"))) {
                activeFence = QStringLiteral("```");
                maskSpan(masked, pos, end - pos);
            } else if (trimmed.startsWith(QStringLiteral("~~~"))) {
                activeFence = QStringLiteral("~~~");
                maskSpan(masked, pos, end - pos);
            } else {
                // Mask Markdown table separator lines (| :--- | :---: |).
                static const QRegularExpression tableSepRe(QStringLiteral("^\\s*\\|?\\s*:?-{1,}:?\\s*(\\|\\s*:?-{1,}:?\\s*)+\\|?\\s*$"));
                if (tableSepRe.match(line).hasMatch())
                    maskSpan(masked, pos, end - pos);
            }
            if (nl < 0)
                break;
            pos = nl + 1;
        }
    }

    // 2. Inline code spans.
    static const QRegularExpression codeSpanRe(QStringLiteral("(`+)([^`]|[^`].*?[^`])\\1(?!`)"));
    for (auto it = codeSpanRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        maskSpan(masked, m.capturedStart(), m.capturedLength());
    }

    // 3. Link/image target URLs inside (...), keeping the visible label/alt text checkable.
    static const QRegularExpression linkTargetRe(QStringLiteral("\\]\\((?:<[^>]+>|[^)\\n]+)\\)"));
    for (auto it = linkTargetRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        // Leave the closing bracket and parentheses masked cleanly.
        maskSpan(masked, m.capturedStart() + 1, m.capturedLength() - 1);
    }

    // 4. Bare URLs and emails.
    static const QRegularExpression urlRe(QStringLiteral("https?://[^\\s)<>]+|file://[^\\s)<>]+|mailto:[^\\s)<>]+|[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\\.[A-Za-z]{2,}"));
    for (auto it = urlRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        maskSpan(masked, m.capturedStart(), m.capturedLength());
    }

    // 5. Footnote markers ([^1], [^note]).
    static const QRegularExpression footnoteRe(QStringLiteral("\\[\\^[A-Za-z0-9_-]+\\]:?"));
    for (auto it = footnoteRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        maskSpan(masked, m.capturedStart(), m.capturedLength());
    }

    // 6. Task checkboxes ([x], [ ]).
    static const QRegularExpression taskRe(QStringLiteral("^(\\s*[-*+]\\s+)(\\[[ xX]\\])"), QRegularExpression::MultilineOption);
    for (auto it = taskRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        maskSpan(masked, m.capturedStart(2), m.capturedLength(2));
    }

    return masked;
}

QVector<ProofIssue> Proofreader::analyzeGrammar(const QString &text, const QString &masked) {
    QVector<ProofIssue> found;

    // 1. Repeated consecutive words ("the the", "is is").
    static const QRegularExpression dupWordRe(QStringLiteral("\\b([A-Za-z]{2,})([ \\t]+)\\1\\b"),
                                              QRegularExpression::CaseInsensitiveOption);
    for (auto it = dupWordRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        const int s = m.capturedStart();
        const int e = m.capturedEnd();
        const QString w1 = text.mid(m.capturedStart(1), m.capturedLength(1));
        ProofIssue issue;
        issue.start = s;
        issue.end = e;
        issue.line = lineNumberAt(text, s);
        issue.word = text.mid(s, e - s);
        issue.kind = QStringLiteral("grammar");
        issue.message = tr("Repeated word \"%1\"").arg(w1);
        issue.suggestions = {w1};
        found.append(issue);
    }

    // 2. Indefinite article mismatch ("a apple" -> "an apple", "an cat" -> "a cat").
    static const QRegularExpression articleRe(QStringLiteral("\\b(a|an)([ \\t]+)([A-Za-z][A-Za-z'-]*)\\b"),
                                              QRegularExpression::CaseInsensitiveOption);
    for (auto it = articleRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        const QString article = text.mid(m.capturedStart(1), m.capturedLength(1));
        const QString nextWord = text.mid(m.capturedStart(3), m.capturedLength(3));
        const QString lowerArt = article.toLower();
        // Skip single-letter labels like "a B" unless clearly a word.
        if (nextWord.size() == 1 && nextWord != QStringLiteral("a") && nextWord != QStringLiteral("A"))
            continue;
        const bool needsAn = isVowelSound(nextWord);
        if (needsAn && lowerArt == QStringLiteral("a")) {
            const QString fix = matchCase(article, QStringLiteral("an"));
            ProofIssue issue;
            issue.start = m.capturedStart(1);
            issue.end = m.capturedEnd(1);
            issue.line = lineNumberAt(text, issue.start);
            issue.word = article + QChar(' ') + nextWord;
            issue.kind = QStringLiteral("grammar");
            issue.message = tr("Use \"an\" before \"%1\"").arg(nextWord);
            issue.suggestions = {fix};
            if (!overlapsAny(found, issue.start, issue.end))
                found.append(issue);
        } else if (!needsAn && lowerArt == QStringLiteral("an")) {
            const QString fix = matchCase(article, QStringLiteral("a"));
            ProofIssue issue;
            issue.start = m.capturedStart(1);
            issue.end = m.capturedEnd(1);
            issue.line = lineNumberAt(text, issue.start);
            issue.word = article + QChar(' ') + nextWord;
            issue.kind = QStringLiteral("grammar");
            issue.message = tr("Use \"a\" before \"%1\"").arg(nextWord);
            issue.suggestions = {fix};
            if (!overlapsAny(found, issue.start, issue.end))
                found.append(issue);
        }
    }

    // 3. Common grammar / confusion pairs.
    struct PhraseRule {
        QRegularExpression re;
        QString replacement;
        QString note;
    };
    static const QVector<PhraseRule> phraseRules = {
        {QRegularExpression(QStringLiteral("\\balot\\b"), QRegularExpression::CaseInsensitiveOption),
         QStringLiteral("a lot"), QStringLiteral("Write \"a lot\" as two words")},
        {QRegularExpression(QStringLiteral("\\b(could|should|would)\\s+of\\b"), QRegularExpression::CaseInsensitiveOption),
         QString(), QStringLiteral("Use \"have\" instead of \"of\"")},
        {QRegularExpression(QStringLiteral("\\btheir\\s+(is|are|was|were)\\b"), QRegularExpression::CaseInsensitiveOption),
         QString(), QStringLiteral("Use \"there\" here instead of \"their\"")},
        {QRegularExpression(QStringLiteral("\\byour\\s+welcome\\b"), QRegularExpression::CaseInsensitiveOption),
         QStringLiteral("you're welcome"), QStringLiteral("Use \"you're\" (you are)")},
    };
    for (const PhraseRule &rule : phraseRules) {
        for (auto it = rule.re.globalMatch(masked); it.hasNext();) {
            const auto m = it.next();
            const int s = m.capturedStart();
            const int e = m.capturedEnd();
            const QString snippet = text.mid(s, e - s);
            QString suggestion;
            if (!rule.replacement.isEmpty()) {
                suggestion = matchCase(snippet, rule.replacement);
            } else if (snippet.toLower().startsWith(QStringLiteral("their"))) {
                suggestion = matchCase(snippet, QStringLiteral("there") + snippet.mid(5));
            } else {
                const QString modal = m.captured(1);
                suggestion = modal + QStringLiteral(" have");
            }
            ProofIssue issue;
            issue.start = s;
            issue.end = e;
            issue.line = lineNumberAt(text, s);
            issue.word = snippet;
            issue.kind = QStringLiteral("grammar");
            issue.message = rule.note;
            issue.suggestions = {suggestion};
            if (!overlapsAny(found, s, e))
                found.append(issue);
        }
    }

    // 4. Standalone lowercase pronoun "i".
    static const QRegularExpression lowerIRe(QStringLiteral("(^|[\\s([\"'])i(?=[\\s.,!?;:)'\"]|$)"),
                                             QRegularExpression::MultilineOption);
    for (auto it = lowerIRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        const int s = m.capturedStart() + m.capturedLength(1);
        const int e = s + 1;
        // Skip roman numeral patterns like "(i)" inside lists.
        if (s > 0 && text[s - 1] == QChar('(') && e < text.size() && text[e] == QChar(')'))
            continue;
        ProofIssue issue;
        issue.start = s;
        issue.end = e;
        issue.line = lineNumberAt(text, s);
        issue.word = QStringLiteral("i");
        issue.kind = QStringLiteral("grammar");
        issue.message = tr("Capitalize pronoun \"I\"");
        issue.suggestions = {QStringLiteral("I")};
        if (!overlapsAny(found, s, e))
            found.append(issue);
    }

    // 5. Lowercase start after sentence-ending punctuation (. ! ?).
    static const QRegularExpression sentCapRe(QStringLiteral("([.!?])([ \\t]+)([a-z][a-zA-Z]*)"));
    for (auto it = sentCapRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        const int punctPos = m.capturedStart(1);
        if (text[punctPos] == QChar('.') && isAbbreviationBeforeDot(text, punctPos))
            continue;
        // Skip ellipsis ("... word").
        if (punctPos > 0 && text[punctPos - 1] == QChar('.'))
            continue;
        const int ws = m.capturedStart(3);
        const int we = m.capturedEnd(3);
        const QString word = text.mid(ws, we - ws);
        ProofIssue issue;
        issue.start = ws;
        issue.end = we;
        issue.line = lineNumberAt(text, ws);
        issue.word = word;
        issue.kind = QStringLiteral("grammar");
        issue.message = tr("Capitalize start of sentence");
        issue.suggestions = {capitalizeFirst(word)};
        if (!overlapsAny(found, ws, we))
            found.append(issue);
    }

    // 6. Extra space before punctuation ("word ," or "word .").
    static const QRegularExpression spaceBeforePunctRe(QStringLiteral("([A-Za-z0-9])([ \\t]+)([,.;:!?])(?=\\s|$)"));
    for (auto it = spaceBeforePunctRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        const int s = m.capturedStart(2);
        const int e = m.capturedEnd(3);
        // Ignore Markdown divider / table / heading tokens or " : ".
        const QString punct = text.mid(m.capturedStart(3), 1);
        if (punct == QStringLiteral(":") && e < text.size() && text[e] == QChar(' ')) {
            // Allow spaced colons in titles like "LN 001 : COL 01".
            continue;
        }
        ProofIssue issue;
        issue.start = s;
        issue.end = e;
        issue.line = lineNumberAt(text, s);
        issue.word = text.mid(m.capturedStart(1), m.capturedEnd(3) - m.capturedStart(1));
        issue.kind = QStringLiteral("grammar");
        issue.message = tr("Remove space before \"%1\"").arg(punct);
        issue.suggestions = {punct};
        if (!overlapsAny(found, s, e))
            found.append(issue);
    }

    // 7. Missing space after comma or semicolon (",word" -> ", word").
    static const QRegularExpression missingSpaceRe(QStringLiteral("([,;])([A-Za-z])"));
    for (auto it = missingSpaceRe.globalMatch(masked); it.hasNext();) {
        const auto m = it.next();
        const int s = m.capturedStart();
        const int e = m.capturedEnd();
        const QString snippet = text.mid(s, e - s);
        ProofIssue issue;
        issue.start = s;
        issue.end = e;
        issue.line = lineNumberAt(text, s);
        issue.word = snippet;
        issue.kind = QStringLiteral("grammar");
        issue.message = tr("Add space after \"%1\"").arg(snippet[0]);
        issue.suggestions = {snippet.left(1) + QChar(' ') + snippet.mid(1)};
        if (!overlapsAny(found, s, e))
            found.append(issue);
    }

    // 8. Double spaces inside prose lines (skip indentation and table rows).
    {
        qsizetype pos = 0;
        while (pos < masked.size()) {
            qsizetype nl = masked.indexOf(QChar('\n'), pos);
            const qsizetype end = (nl < 0) ? masked.size() : nl;
            const QString line = text.mid(pos, end - pos);
            const QString mline = masked.mid(pos, end - pos);
            if (!line.contains('|')) {
                static const QRegularExpression dblSpaceRe(QStringLiteral("(\\S)( {2,})(\\S)"));
                for (auto it = dblSpaceRe.globalMatch(mline); it.hasNext();) {
                    const auto m = it.next();
                    // Skip spaces created by masking code spans or URLs.
                    const QString rawBetween = text.mid(pos + m.capturedStart(2), m.capturedLength(2));
                    if (rawBetween.trimmed().isEmpty() && rawBetween.size() >= 2) {
                        const int s = static_cast<int>(pos + m.capturedStart(2));
                        const int e = static_cast<int>(pos + m.capturedEnd(2));
                        ProofIssue issue;
                        issue.start = s;
                        issue.end = e;
                        issue.line = lineNumberAt(text, s);
                        issue.word = QStringLiteral("  ");
                        issue.kind = QStringLiteral("grammar");
                        issue.message = tr("Multiple consecutive spaces");
                        issue.suggestions = {QStringLiteral(" ")};
                        if (!overlapsAny(found, s, e))
                            found.append(issue);
                    }
                }
            }
            if (nl < 0)
                break;
            pos = nl + 1;
        }
    }

    return found;
}

void Proofreader::setSpellCheckEnabled(bool enabled) {
    if (m_spellCheckEnabled == enabled)
        return;
    m_spellCheckEnabled = enabled;
    if (!enabled) {
        m_spellIssues.clear();
        if (m_hunspellProcess && m_hunspellProcess->state() != QProcess::NotRunning)
            m_hunspellProcess->kill();
        rebuildAndEmit();
    } else if (!m_checkedText.isEmpty()) {
        checkNow(m_checkedText);
    }
}

void Proofreader::setGrammarCheckEnabled(bool enabled) {
    if (m_grammarCheckEnabled == enabled)
        return;
    m_grammarCheckEnabled = enabled;
    if (!enabled) {
        m_grammarIssues.clear();
        rebuildAndEmit();
    } else if (!m_checkedText.isEmpty()) {
        checkNow(m_checkedText);
    }
}

void Proofreader::scheduleCheck(const QString &text) {
    m_pendingText = text;
    if (!m_spellCheckEnabled && !m_grammarCheckEnabled) {
        m_checkedText = text;
        if (!m_issues.isEmpty()) {
            m_grammarIssues.clear();
            m_spellIssues.clear();
            rebuildAndEmit();
        }
        return;
    }
    m_debounce.start();
}

void Proofreader::checkNow(const QString &text) {
    m_debounce.stop();
    m_pendingText = text;
    m_checkedText = text;
    ++m_generation;

    const QString masked = maskMarkdown(text);

    if (m_grammarCheckEnabled)
        m_grammarIssues = analyzeGrammar(text, masked);
    else
        m_grammarIssues.clear();

    if (m_spellCheckEnabled && hunspellAvailable()) {
        startSpellCheck(text, masked);
    } else {
        m_spellIssues.clear();
    }

    rebuildAndEmit();
}

QStringList Proofreader::extractUniqueLines(const QString &masked, QList<int> *lineStarts) const {
    lineStarts->clear();
    QStringList out;
    qsizetype pos = 0;
    while (pos <= masked.size()) {
        qsizetype nl = masked.indexOf(QChar('\n'), pos);
        const qsizetype end = (nl < 0) ? masked.size() : nl;
        QString line = masked.mid(pos, end - pos);
        if (!line.trimmed().isEmpty()) {
            lineStarts->append(static_cast<int>(pos));
            // Prefixing with '^' activates Hunspell's data-mode escape so words
            // starting with '-', '+', '*', etc. are never parsed as commands.
            out.append(QChar('^') + line);
        }
        if (nl < 0)
            break;
        pos = nl + 1;
    }
    return out;
}

void Proofreader::startSpellCheck(const QString &text, const QString &masked) {
    if (m_hunspellProcess) {
        m_hunspellProcess->disconnect(this);
        if (m_hunspellProcess->state() != QProcess::NotRunning) {
            m_hunspellProcess->kill();
            m_hunspellProcess->waitForFinished(100);
        }
        m_hunspellProcess->deleteLater();
        m_hunspellProcess = nullptr;
    }

    QList<int> lineStarts;
    const QStringList lines = extractUniqueLines(masked, &lineStarts);
    m_loadingTimer.stop();
    if (m_checking) {
        m_checking = false;
        emit checkingChanged();
    }
    if (lines.isEmpty()) {
        m_spellIssues.clear();
        rebuildAndEmit();
        return;
    }

    m_spellGeneration = m_generation;
    m_spellInputText = text;
    m_spellMaskedText = masked;
    m_spellLineStarts = lineStarts;

    auto *proc = new QProcess(this);
    m_hunspellProcess = proc;
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &Proofreader::handleSpellFinished);
    proc->start(m_hunspellExecutable,
                {QStringLiteral("-i"), QStringLiteral("UTF-8"),
                 QStringLiteral("-d"), m_hunspellDictBase,
                 QStringLiteral("-a")});
    if (!proc->waitForStarted(1000)) {
        m_dictionaryError = tr("Could not start hunspell: %1").arg(proc->errorString());
        proc->deleteLater();
        if (m_hunspellProcess == proc)
            m_hunspellProcess = nullptr;
        return;
    }
    const QByteArray payload = (lines.join(QChar('\n')) + QChar('\n')).toUtf8();
    proc->write(payload);
    proc->closeWriteChannel();
    m_loadingTimer.start();
}

void Proofreader::handleSpellFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    auto *proc = qobject_cast<QProcess *>(sender());
    if (!proc)
        return;
    const QByteArray output = proc->readAllStandardOutput();
    if (m_hunspellProcess == proc)
        m_hunspellProcess = nullptr;
    proc->deleteLater();

    m_loadingTimer.stop();
    if (m_checking) {
        m_checking = false;
        emit checkingChanged();
    }

    if (m_spellGeneration != m_generation || !m_spellCheckEnabled)
        return;
    if (exitStatus != QProcess::NormalExit || exitCode != 0)
        return;

    m_spellIssues = parseHunspellOutput(output, m_spellInputText, {}, m_spellLineStarts);
    rebuildAndEmit();
}

QVector<ProofIssue> Proofreader::parseHunspellOutput(const QByteArray &output,
                                                     const QString &text,
                                                     const QStringList &,
                                                     const QList<int> &sentLineStarts) const {
    QVector<ProofIssue> found;
    const QString textOut = QString::fromUtf8(output);
    const QStringList lines = textOut.split(QChar('\n'));

    // First line of `hunspell -a` is the version banner (@(#) ...).
    int lineIdx = 0;
    bool sawBanner = false;
    for (const QString &rawLine : lines) {
        if (!sawBanner) {
            sawBanner = true;
            if (rawLine.startsWith(QChar('@')))
                continue;
        }
        if (rawLine.isEmpty()) {
            ++lineIdx;
            continue;
        }
        if (lineIdx >= sentLineStarts.size())
            break;

        const QChar tag = rawLine[0];
        if (tag != QChar('&') && tag != QChar('#'))
            continue;

        QString word;
        int offset = 0;
        QStringList suggestions;

        if (tag == QChar('&')) {
            const qsizetype colon = rawLine.indexOf(QChar(':'));
            const QString header = (colon >= 0 ? rawLine.left(colon) : rawLine).trimmed();
            const QStringList parts = header.split(QChar(' '), Qt::SkipEmptyParts);
            if (parts.size() < 4)
                continue;
            word = parts[1];
            // Offset accounts for our leading '^' prefix (subtract 1 when >= 1).
            offset = qMax(0, parts[3].toInt() - 1);
            if (colon >= 0) {
                const QString sugText = rawLine.mid(colon + 1).trimmed();
                for (const QString &s : sugText.split(QChar(','), Qt::SkipEmptyParts)) {
                    const QString clean = s.trimmed();
                    if (!clean.isEmpty() && suggestions.size() < 6)
                        suggestions.append(clean);
                }
            }
        } else {
            const QStringList parts = rawLine.split(QChar(' '), Qt::SkipEmptyParts);
            if (parts.size() < 3)
                continue;
            word = parts[1];
            offset = qMax(0, parts[2].toInt() - 1);
        }

        if (word.size() <= 1 || isAcronymOrCodeToken(word) || isWordAccepted(word))
            continue;

        const int baseOffset = sentLineStarts[lineIdx];
        int pos = baseOffset + offset;
        // Guard against any minor character-vs-byte offset drift on multibyte UTF-8.
        if (pos < 0 || pos + word.size() > text.size() || text.mid(pos, word.size()) != word) {
            const qsizetype lineEnd = text.indexOf(QChar('\n'), baseOffset);
            const qsizetype searchEnd = (lineEnd < 0) ? text.size() : lineEnd;
            const qsizetype fallback = text.mid(baseOffset, searchEnd - baseOffset).indexOf(word, qMax(0, offset - 4));
            if (fallback < 0)
                continue;
            pos = baseOffset + static_cast<int>(fallback);
        }

        ProofIssue issue;
        issue.start = pos;
        issue.end = pos + word.size();
        issue.line = lineNumberAt(text, pos);
        issue.word = word;
        issue.kind = QStringLiteral("spelling");
        issue.message = tr("Unknown word \"%1\"").arg(word);
        issue.suggestions = suggestions;
        found.append(issue);
    }

    return found;
}

void Proofreader::rebuildAndEmit() {
    QVector<ProofIssue> merged;
    if (m_grammarCheckEnabled)
        merged += m_grammarIssues;

    if (m_spellCheckEnabled) {
        for (const ProofIssue &s : m_spellIssues) {
            if (isWordAccepted(s.word))
                continue;
            if (overlapsAny(merged, s.start, s.end))
                continue;
            merged.append(s);
        }
    }

    std::sort(merged.begin(), merged.end(), [](const ProofIssue &a, const ProofIssue &b) {
        if (a.start != b.start)
            return a.start < b.start;
        return a.end < b.end;
    });

    m_issues = merged;
    emit issuesChanged();
}

QVariantList Proofreader::issuesAsVariantList() const {
    QVariantList list;
    list.reserve(m_issues.size());
    for (const ProofIssue &i : m_issues) {
        list.append(QVariantMap{
            {QStringLiteral("start"), i.start},
            {QStringLiteral("end"), i.end},
            {QStringLiteral("line"), i.line},
            {QStringLiteral("word"), i.word},
            {QStringLiteral("kind"), i.kind},
            {QStringLiteral("message"), i.message},
            {QStringLiteral("suggestions"), i.suggestions},
        });
    }
    return list;
}

int Proofreader::spellingIssueCount() const {
    int count = 0;
    for (const ProofIssue &i : m_issues) {
        if (i.kind == QStringLiteral("spelling"))
            ++count;
    }
    return count;
}

int Proofreader::grammarIssueCount() const {
    int count = 0;
    for (const ProofIssue &i : m_issues) {
        if (i.kind == QStringLiteral("grammar"))
            ++count;
    }
    return count;
}

QVariantMap Proofreader::issueAtPosition(int pos) const {
    for (const ProofIssue &i : m_issues) {
        if (pos >= i.start && pos <= i.end) {
            return {
                {QStringLiteral("found"), true},
                {QStringLiteral("start"), i.start},
                {QStringLiteral("end"), i.end},
                {QStringLiteral("line"), i.line},
                {QStringLiteral("word"), i.word},
                {QStringLiteral("kind"), i.kind},
                {QStringLiteral("message"), i.message},
                {QStringLiteral("suggestions"), i.suggestions},
            };
        }
    }
    return {{QStringLiteral("found"), false}};
}

bool Proofreader::isWordAccepted(const QString &word) const {
    const QString lower = word.trimmed().toLower();
    return m_userWordsLower.contains(lower) || m_sessionIgnoredLower.contains(lower);
}

QStringList Proofreader::userDictionary() const {
    return m_userWordsSorted;
}

bool Proofreader::addWord(const QString &word) {
    const QString clean = word.trimmed();
    if (!isValidCustomWord(clean))
        return false;
    const QString lower = clean.toLower();
    if (m_userWordsLower.contains(lower))
        return false;

    m_userWordsLower.insert(lower);
    m_userWordsSorted.append(clean);
    m_userWordsSorted.sort(Qt::CaseInsensitive);
    m_sessionIgnoredLower.remove(lower);

    if (!saveUserDictionary()) {
        emit statusNotice(tr("Could not save dictionary file"), true);
        return false;
    }
    emit userDictionaryChanged();
    rebuildAndEmit();
    emit statusNotice(tr("Added \"%1\" to dictionary").arg(clean), false);
    return true;
}

bool Proofreader::removeWord(const QString &word) {
    const QString lower = word.trimmed().toLower();
    if (!m_userWordsLower.contains(lower))
        return false;

    m_userWordsLower.remove(lower);
    m_userWordsSorted.removeIf([&](const QString &w) { return w.toLower() == lower; });
    if (!saveUserDictionary()) {
        emit statusNotice(tr("Could not save dictionary file"), true);
        return false;
    }
    emit userDictionaryChanged();
    if (!m_checkedText.isEmpty())
        checkNow(m_checkedText);
    else
        rebuildAndEmit();
    emit statusNotice(tr("Removed \"%1\" from dictionary").arg(word.trimmed()), false);
    return true;
}

void Proofreader::ignoreForSession(const QString &word) {
    const QString clean = word.trimmed();
    if (clean.isEmpty())
        return;
    m_sessionIgnoredLower.insert(clean.toLower());
    rebuildAndEmit();
    emit statusNotice(tr("Ignored \"%1\" for session").arg(clean), false);
}

void Proofreader::clearSessionIgnores() {
    if (m_sessionIgnoredLower.isEmpty())
        return;
    m_sessionIgnoredLower.clear();
    rebuildAndEmit();
}

void Proofreader::loadUserDictionary() {
    m_userWordsLower.clear();
    m_userWordsSorted.clear();

    QFile file(m_userDictPath);
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
        return;

    const QString content = QString::fromUtf8(file.readAll());
    for (const QString &line : content.split(QChar('\n'))) {
        const QString w = line.trimmed();
        if (!isValidCustomWord(w))
            continue;
        const QString lower = w.toLower();
        if (!m_userWordsLower.contains(lower)) {
            m_userWordsLower.insert(lower);
            m_userWordsSorted.append(w);
        }
    }
    m_userWordsSorted.sort(Qt::CaseInsensitive);
}

bool Proofreader::saveUserDictionary() {
    const QFileInfo info(m_userDictPath);
    QDir().mkpath(info.absolutePath());

    QSaveFile file(m_userDictPath);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return false;

    const QByteArray bytes = (m_userWordsSorted.join(QChar('\n'))
                              + (m_userWordsSorted.isEmpty() ? QString() : QStringLiteral("\n"))).toUtf8();
    return file.write(bytes) == bytes.size() && file.commit();
}
