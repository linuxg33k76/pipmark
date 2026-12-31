#pragma once

#include <QObject>
#include <QProcess>
#include <QSet>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVector>

// A single spelling or grammar issue inside the editor document.
struct ProofIssue {
    int start = 0;            // UTF-16 offset in full document
    int end = 0;              // Exclusive UTF-16 offset
    int line = 1;             // 1-based line number
    QString word;             // Original flagged snippet
    QString kind;             // "spelling" or "grammar"
    QString message;          // Human-readable explanation
    QStringList suggestions;  // Replacement candidates
};

// Markdown-aware spell checker (via async Hunspell pipe mode) and instant
// rule-based grammar checker, paired with a persistent user dictionary of
// ignored/accepted words.
class Proofreader : public QObject {
    Q_OBJECT

public:
    explicit Proofreader(const QString &dictionaryPath = {},
                         const QString &hunspellDictBase = {},
                         QObject *parent = nullptr);
    ~Proofreader() override;

    bool spellCheckEnabled() const { return m_spellCheckEnabled; }
    bool grammarCheckEnabled() const { return m_grammarCheckEnabled; }
    void setSpellCheckEnabled(bool enabled);
    void setGrammarCheckEnabled(bool enabled);

    bool hunspellAvailable() const { return !m_hunspellExecutable.isEmpty() && !m_hunspellDictBase.isEmpty(); }
    QString hunspellDictionaryPath() const { return m_hunspellDictBase; }
    QString dictionaryError() const { return m_dictionaryError; }
    QString userDictionaryPath() const { return m_userDictPath; }

    const QVector<ProofIssue> &issues() const { return m_issues; }
    QVariantList issuesAsVariantList() const;
    QStringList userDictionary() const;
    int spellingIssueCount() const;
    int grammarIssueCount() const;
    bool isChecking() const { return m_checking; }

    // Schedules a debounced proofread (for typing) or runs immediately.
    void scheduleCheck(const QString &text);
    void checkNow(const QString &text);

    // User dictionary & session ignore management.
    bool addWord(const QString &word);
    bool removeWord(const QString &word);
    void ignoreForSession(const QString &word);
    void clearSessionIgnores();
    bool isWordAccepted(const QString &word) const;

    // Returns the first issue covering or touching `pos`, or an empty map.
    QVariantMap issueAtPosition(int pos) const;

    // Exposed statically for direct unit testing.
    static QString maskMarkdown(const QString &text);
    static QVector<ProofIssue> analyzeGrammar(const QString &text, const QString &masked);
    static QString findHunspellDictionary(const QString &overrideBase = {});
    static int lineNumberAt(const QString &text, int pos);

signals:
    void issuesChanged();
    void checkingChanged();
    void userDictionaryChanged();
    void statusNotice(const QString &message, bool isError);

private:
    void loadUserDictionary();
    bool saveUserDictionary();
    void rebuildAndEmit();
    void startSpellCheck(const QString &text, const QString &masked);
    void handleSpellFinished(int exitCode, QProcess::ExitStatus exitStatus);
    QVector<ProofIssue> parseHunspellOutput(const QByteArray &output,
                                            const QString &text,
                                            const QStringList &lineOffsets,
                                            const QList<int> &sentLineStarts) const;
    QStringList extractUniqueLines(const QString &masked, QList<int> *lineStarts) const;

    bool m_spellCheckEnabled = true;
    bool m_grammarCheckEnabled = true;
    QString m_hunspellExecutable;
    QString m_hunspellDictBase;
    QString m_dictionaryError;
    QString m_userDictPath;

    QSet<QString> m_userWordsLower;
    QStringList m_userWordsSorted;
    QSet<QString> m_sessionIgnoredLower;

    QString m_pendingText;
    QString m_checkedText;
    QString m_spellInputText;
    QString m_spellMaskedText;
    QList<int> m_spellLineStarts;
    int m_generation = 0;
    int m_spellGeneration = 0;

    QVector<ProofIssue> m_grammarIssues;
    QVector<ProofIssue> m_spellIssues;
    QVector<ProofIssue> m_issues;

    QTimer m_debounce;
    QTimer m_loadingTimer;
    bool m_checking = false;
    QProcess *m_hunspellProcess = nullptr;
};
