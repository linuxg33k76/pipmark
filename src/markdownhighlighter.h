#pragma once

#include <QSyntaxHighlighter>
#include <QVector>

#include "markdownrenderer.h"
#include "proofreader.h"

// Highlights Markdown syntax using the active Pip-Boy phosphor palette.
// Leaves extremely long lines uncolored (while preserving fence state) so
// Qt's quadratic line-format layout never stalls typing.
class MarkdownHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit MarkdownHighlighter(QTextDocument *document = nullptr);

    void setPalette(const PipPalette &palette);
    void setProofIssues(const QVector<ProofIssue> &issues);

protected:
    void highlightBlock(const QString &text) override;

private:
    void applyProofUnderlines(int blockPosition, int blockLength);

    PipPalette m_palette;
    QVector<ProofIssue> m_proofIssues;
};
