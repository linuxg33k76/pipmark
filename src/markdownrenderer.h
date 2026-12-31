#pragma once

#include <QColor>
#include <QString>

// Color palette shared by the QML chrome, syntax highlighter, and HTML preview.
struct PipPalette {
    QString id;
    QString label;
    QColor screenBg;      // Deep CRT screen background
    QColor surfaceBg;     // Elevated panels, code blocks, menus
    QColor bezelBg;       // Outer metallic Pip-Boy frame
    QColor fg;            // Primary phosphor text
    QColor fgBright;      // Headings, bold, active states
    QColor fgDim;         // Muted text, markdown markers, line numbers
    QColor border;        // Phosphor hairlines and boxes
    QColor borderBright;  // Focused / active border
    QColor selectionBg;   // Selection & active row fill
    QColor accent;        // Links / highlights / active controls
    QColor accentFg;      // Readable text on accent fill
    QColor error;         // Errors and spelling indicators
    QColor onError;       // Readable text on error fill
    QColor warning;       // Warnings and grammar indicators
    QColor success;       // Positive confirmations
    QColor codeBg;        // Inline and fenced code background
    bool light = false;
};

class QTextDocument;

// Converts Markdown to Qt RichText HTML styled with the active Pip-Boy palette.
// Uses HTML tables and inline styles that render predictably in Qt Quick's
// TextEdit RichText engine, and round-trips edited RichText back to Markdown.
class MarkdownRenderer {
public:
    // baseDir resolves relative local image paths (.png/.jpg/.jpeg). maxImageWidth
    // constrains embedded image width so large photos fit inside the preview pane.
    static QString render(const QString &markdown, const PipPalette &palette, int fontSize = 14,
                          const QString &baseDir = {}, int maxImageWidth = 520);

    // Converts an edited Qt RichText preview document back to Markdown while
    // preserving extra blank lines, formatting, tables, lists, code blocks,
    // blockquotes, footnotes, and relative Assets/ image paths.
    static QString documentToMarkdown(const QTextDocument *doc, const QString &baseDir = {},
                                      const PipPalette &palette = {});
};
