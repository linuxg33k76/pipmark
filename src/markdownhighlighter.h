#pragma once

#include <QSyntaxHighlighter>

#include "markdownrenderer.h"

// Highlights Markdown syntax using the active Pip-Boy phosphor palette.
// Leaves extremely long lines uncolored (while preserving fence state) so
// Qt's quadratic line-format layout never stalls typing.
class MarkdownHighlighter : public QSyntaxHighlighter {
    Q_OBJECT

public:
    explicit MarkdownHighlighter(QTextDocument *document = nullptr);

    void setPalette(const PipPalette &palette);

protected:
    void highlightBlock(const QString &text) override;

private:
    PipPalette m_palette;
};
