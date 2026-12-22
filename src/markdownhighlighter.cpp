#include "markdownhighlighter.h"

#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCharFormat>

namespace {
constexpr int StateNormal = 0;
constexpr int StateCodeFenceBacktick = 1;
constexpr int StateCodeFenceTilde = 2;
constexpr int MaxHighlightedLineLength = 4096;

QTextCharFormat makeFormat(const QColor &fg, bool bold = false, bool italic = false,
                           bool strike = false, const QColor &bg = {}) {
    QTextCharFormat fmt;
    fmt.setForeground(fg);
    if (bg.isValid())
        fmt.setBackground(bg);
    if (bold)
        fmt.setFontWeight(QFont::Bold);
    if (italic)
        fmt.setFontItalic(true);
    if (strike)
        fmt.setFontStrikeOut(true);
    return fmt;
}
} // namespace

MarkdownHighlighter::MarkdownHighlighter(QTextDocument *document)
    : QSyntaxHighlighter(document) {}

void MarkdownHighlighter::setPalette(const PipPalette &palette) {
    m_palette = palette;
    rehighlight();
}

void MarkdownHighlighter::setProofIssues(const QVector<ProofIssue> &issues) {
    m_proofIssues = issues;
    rehighlight();
}

void MarkdownHighlighter::applyProofUnderlines(int blockPosition, int blockLength) {
    if (m_proofIssues.isEmpty() || blockLength <= 0)
        return;
    const int blockEnd = blockPosition + blockLength;
    const QColor spellColor = m_palette.light ? QColor(QStringLiteral("#D62828"))
                                              : QColor(QStringLiteral("#FF5C5C"));
    const QColor grammarColor = m_palette.light ? QColor(QStringLiteral("#0077B6"))
                                                : m_palette.accent;
    for (const ProofIssue &issue : m_proofIssues) {
        if (issue.end <= blockPosition || issue.start >= blockEnd)
            continue;
        const int s = qMax(issue.start, blockPosition) - blockPosition;
        const int e = qMin(issue.end, blockEnd) - blockPosition;
        const QColor underline = (issue.kind == QStringLiteral("spelling")) ? spellColor : grammarColor;
        for (int i = s; i < e; ++i) {
            QTextCharFormat fmt = format(i);
            fmt.setUnderlineStyle(QTextCharFormat::WaveUnderline);
            fmt.setUnderlineColor(underline);
            setFormat(i, 1, fmt);
        }
    }
}

void MarkdownHighlighter::highlightBlock(const QString &text) {
    const QString trimmed = text.trimmed();
    const int prevState = previousBlockState();

    static const QRegularExpression fenceStartRe(QStringLiteral("^\\s*(```|~~~)"));
    const auto fenceMatch = fenceStartRe.match(text);

    // Track multi-line fenced code blocks even on huge lines so following
    // paragraphs stay accurately colored.
    if (prevState == StateCodeFenceBacktick || prevState == StateCodeFenceTilde) {
        const QString closing = prevState == StateCodeFenceBacktick
            ? QStringLiteral("```")
            : QStringLiteral("~~~");
        setCurrentBlockState(trimmed.startsWith(closing) ? StateNormal : prevState);
        if (text.size() <= MaxHighlightedLineLength) {
            if (trimmed.startsWith(closing)) {
                setFormat(0, text.size(), makeFormat(m_palette.fgDim, false, false, false, m_palette.codeBg));
            } else {
                setFormat(0, text.size(), makeFormat(m_palette.fgBright, false, false, false, m_palette.codeBg));
            }
        }
        return;
    }

    if (fenceMatch.hasMatch()) {
        const int nextState = fenceMatch.captured(1) == QStringLiteral("```")
            ? StateCodeFenceBacktick
            : StateCodeFenceTilde;
        setCurrentBlockState(nextState);
        if (text.size() <= MaxHighlightedLineLength) {
            setFormat(0, text.size(), makeFormat(m_palette.accent, true, false, false, m_palette.codeBg));
        }
        return;
    }

    setCurrentBlockState(StateNormal);
    if (text.size() > MaxHighlightedLineLength || text.isEmpty())
        return;

    const QTextCharFormat markerFmt = makeFormat(m_palette.fgDim);
    const QTextCharFormat headingFmt = makeFormat(m_palette.fgBright, true);
    const QTextCharFormat boldFmt = makeFormat(m_palette.fgBright, true);
    const QTextCharFormat italicFmt = makeFormat(m_palette.fg, false, true);
    const QTextCharFormat boldItalicFmt = makeFormat(m_palette.fgBright, true, true);
    const QTextCharFormat strikeFmt = makeFormat(m_palette.fgDim, false, false, true);
    const QTextCharFormat codeFmt = makeFormat(m_palette.fgBright, false, false, false, m_palette.codeBg);
    const QTextCharFormat highlightFmt = makeFormat(m_palette.screenBg, true, false, false, m_palette.fg);
    const QTextCharFormat accentFmt = makeFormat(m_palette.accent, true);
    const QTextCharFormat linkTextFmt = makeFormat(m_palette.accent);
    const QTextCharFormat linkUrlFmt = makeFormat(m_palette.fgDim, false, true);
    const QTextCharFormat quoteFmt = makeFormat(m_palette.fgDim, false, true);
    const QTextCharFormat ruleFmt = makeFormat(m_palette.borderBright, true);

    // Horizontal rule.
    static const QRegularExpression hrRe(QStringLiteral("^\\s*([-*_])(\\s*\\1){2,}\\s*$"));
    if (hrRe.match(text).hasMatch()) {
        setFormat(0, text.size(), ruleFmt);
        return;
    }

    // Headings.
    static const QRegularExpression headingRe(QStringLiteral("^(#{1,6})(\\s+.*)$"));
    if (const auto m = headingRe.match(text); m.hasMatch()) {
        setFormat(m.capturedStart(1), m.capturedLength(1), markerFmt);
        setFormat(m.capturedStart(2), m.capturedLength(2), headingFmt);
        applyProofUnderlines(currentBlock().position(), text.size());
        return;
    }

    // Blockquotes.
    static const QRegularExpression quoteRe(QStringLiteral("^(\\s*>+\\s?)(.*)$"));
    if (const auto m = quoteRe.match(text); m.hasMatch()) {
        setFormat(m.capturedStart(1), m.capturedLength(1), accentFmt);
        setFormat(m.capturedStart(2), m.capturedLength(2), quoteFmt);
    }

    // Task checkboxes.
    static const QRegularExpression taskRe(QStringLiteral("^(\\s*[-*+]\\s+)(\\[[ xX]\\])"));
    if (const auto m = taskRe.match(text); m.hasMatch()) {
        setFormat(m.capturedStart(1), m.capturedLength(1), markerFmt);
        setFormat(m.capturedStart(2), m.capturedLength(2), accentFmt);
    } else {
        // Bullet & ordered list markers.
        static const QRegularExpression listRe(QStringLiteral("^(\\s*(?:[-*+]|\\d+\\.)\\s+)"));
        if (const auto m = listRe.match(text); m.hasMatch())
            setFormat(m.capturedStart(1), m.capturedLength(1), accentFmt);
    }

    // Table pipes.
    if (text.contains('|')) {
        static const QRegularExpression pipeRe(QStringLiteral("\\|"));
        for (auto it = pipeRe.globalMatch(text); it.hasNext();) {
            const auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), ruleFmt);
        }
    }

    // Inline formatting rules (applied in order of visual priority).
    static const QRegularExpression boldItalicRe(QStringLiteral("(\\*\\*\\*|___)(.+?)\\1"));
    for (auto it = boldItalicRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(2), m.capturedLength(2), boldItalicFmt);
        setFormat(m.capturedStart(1), m.capturedLength(1), markerFmt);
        setFormat(m.capturedEnd(2), m.capturedLength(1), markerFmt);
    }

    static const QRegularExpression boldRe(QStringLiteral("(\\*\\*|__)([^*_\\n].*?)\\1"));
    for (auto it = boldRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(2), m.capturedLength(2), boldFmt);
        setFormat(m.capturedStart(1), m.capturedLength(1), markerFmt);
        setFormat(m.capturedEnd(2), m.capturedLength(1), markerFmt);
    }

    static const QRegularExpression italicRe(QStringLiteral("(?<!\\*)\\*([^*\\n]+)\\*(?!\\*)"));
    for (auto it = italicRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(1), m.capturedLength(1), italicFmt);
        setFormat(m.capturedStart(), 1, markerFmt);
        setFormat(m.capturedEnd() - 1, 1, markerFmt);
    }

    static const QRegularExpression strikeRe(QStringLiteral("(~~)(.+?)(~~)"));
    for (auto it = strikeRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(2), m.capturedLength(2), strikeFmt);
        setFormat(m.capturedStart(1), 2, markerFmt);
        setFormat(m.capturedStart(3), 2, markerFmt);
    }

    static const QRegularExpression markRe(QStringLiteral("(==)(.+?)(==)"));
    for (auto it = markRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(2), m.capturedLength(2), highlightFmt);
        setFormat(m.capturedStart(1), 2, markerFmt);
        setFormat(m.capturedStart(3), 2, markerFmt);
    }

    static const QRegularExpression linkRe(QStringLiteral("(!?\\[)([^\\]]*)(\\]\\()([^)]+)(\\))"));
    for (auto it = linkRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(1), m.capturedLength(1), markerFmt);
        setFormat(m.capturedStart(2), m.capturedLength(2), linkTextFmt);
        setFormat(m.capturedStart(3), m.capturedLength(3), markerFmt);
        setFormat(m.capturedStart(4), m.capturedLength(4), linkUrlFmt);
        setFormat(m.capturedStart(5), m.capturedLength(5), markerFmt);
    }

    static const QRegularExpression footnoteRe(QStringLiteral("\\[\\^[A-Za-z0-9_-]+\\]:?"));
    for (auto it = footnoteRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(), m.capturedLength(), accentFmt);
    }

    // Inline code spans last so delimiters inside backticks stay literal.
    static const QRegularExpression codeSpanRe(QStringLiteral("(`+)([^`]|[^`].*?[^`])\\1(?!`)"));
    for (auto it = codeSpanRe.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        setFormat(m.capturedStart(), m.capturedLength(), codeFmt);
        setFormat(m.capturedStart(1), m.capturedLength(1), markerFmt);
        setFormat(m.capturedEnd() - m.capturedLength(1), m.capturedLength(1), markerFmt);
    }

    applyProofUnderlines(currentBlock().position(), text.size());
}
