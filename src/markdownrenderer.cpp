#include "markdownrenderer.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QRegularExpression>
#include <QStringList>
#include <QUrl>

namespace {

QString esc(const QString &text) {
    return text.toHtmlEscaped();
}

QString hex(const QColor &color) {
    return color.name(QColor::HexRgb);
}

bool isSafeUrl(const QString &url) {
    const QString trimmed = url.trimmed();
    if (trimmed.isEmpty())
        return false;
    const QString lower = trimmed.toLower();
    if (lower.startsWith(QStringLiteral("javascript:")) || lower.startsWith(QStringLiteral("data:"))
        || lower.startsWith(QStringLiteral("vbscript:")))
        return false;
    return true;
}

bool isSupportedImageExtension(const QString &pathOrUrl) {
    QString clean = pathOrUrl;
    const qsizetype qIdx = clean.indexOf(QChar('?'));
    if (qIdx >= 0)
        clean.truncate(qIdx);
    const qsizetype hIdx = clean.indexOf(QChar('#'));
    if (hIdx >= 0)
        clean.truncate(hIdx);
    const QString lower = clean.trimmed().toLower();
    return lower.endsWith(QStringLiteral(".png"))
        || lower.endsWith(QStringLiteral(".jpg"))
        || lower.endsWith(QStringLiteral(".jpeg"));
}

QString resolveLocalImagePath(const QString &rawSrc, const QString &baseDir) {
    QString src = rawSrc.trimmed();
    if (src.isEmpty())
        return {};
    if (src.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        const QUrl url(src);
        return url.isLocalFile() ? QFileInfo(url.toLocalFile()).absoluteFilePath() : QString();
    }
    const QString lower = src.toLower();
    if (lower.startsWith(QStringLiteral("http://")) || lower.startsWith(QStringLiteral("https://"))
        || lower.startsWith(QStringLiteral("data:")) || lower.startsWith(QStringLiteral("javascript:")))
        return {};
    if (src.startsWith(QStringLiteral("~/")))
        src = QDir::homePath() + src.mid(1);
    // Decode percent-encoded paths (e.g. "my%20photo.png") when the literal name doesn't exist.
    const QString decoded = QUrl::fromPercentEncoding(src.toUtf8());
    const auto resolveCandidate = [&](const QString &candidate) -> QString {
        QFileInfo info(candidate);
        if (info.isRelative() && !baseDir.isEmpty())
            info = QFileInfo(QDir(baseDir).filePath(candidate));
        return info.absoluteFilePath();
    };
    const QString primary = resolveCandidate(src);
    if (QFileInfo::exists(primary))
        return primary;
    if (decoded != src) {
        const QString altPath = resolveCandidate(decoded);
        if (QFileInfo::exists(altPath))
            return altPath;
    }
    return primary;
}

QString renderImageHtml(const QString &rawAlt, const QString &rawSrc, const PipPalette &p,
                        const QString &baseDir, int maxImageWidth, int fontSize) {
    const QString alt = rawAlt.trimmed().isEmpty() ? QStringLiteral("IMAGE") : rawAlt.trimmed();
    const QString src = rawSrc.trimmed();
    const QString lower = src.toLower();

    if (lower.startsWith(QStringLiteral("http://")) || lower.startsWith(QStringLiteral("https://"))) {
        return QStringLiteral("<span style=\"background-color:%1; color:%2; font-family:monospace;\">&nbsp;[REMOTE IMG: %3]&nbsp;</span>")
            .arg(hex(p.surfaceBg), hex(p.accent), esc(alt));
    }

    if (!isSupportedImageExtension(src)) {
        return QStringLiteral("<span style=\"background-color:%1; color:%2; font-family:monospace;\">&nbsp;[IMG: %3]&nbsp;</span>")
            .arg(hex(p.surfaceBg), hex(p.accent), esc(alt));
    }

    const QString localPath = resolveLocalImagePath(src, baseDir);
    const QFileInfo info(localPath);
    if (localPath.isEmpty() || !info.exists() || !info.isFile()) {
        return QStringLiteral("<span style=\"background-color:%1; color:%2; font-family:monospace;\">&nbsp;[IMG NOT FOUND: %3]&nbsp;</span>")
            .arg(hex(p.surfaceBg), hex(p.accent), esc(src));
    }

    QImageReader reader(localPath);
    reader.setAutoTransform(true);
    const QSize natural = reader.size();
    if (!natural.isValid() || natural.width() <= 0 || natural.height() <= 0) {
        return QStringLiteral("<span style=\"background-color:%1; color:%2; font-family:monospace;\">&nbsp;[IMG INVALID: %3]&nbsp;</span>")
            .arg(hex(p.surfaceBg), hex(p.accent), esc(info.fileName()));
    }

    const int maxW = qMax(120, maxImageWidth);
    int drawW = natural.width();
    int drawH = natural.height();
    if (drawW > maxW) {
        drawH = qMax(1, qRound(static_cast<double>(drawH) * maxW / drawW));
        drawW = maxW;
    }

    const QString fileUrl = QUrl::fromLocalFile(localPath).toString(QUrl::FullyEncoded);
    const QString caption = rawAlt.trimmed().isEmpty() ? info.fileName() : rawAlt.trimmed();
    return QStringLiteral("<table cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:6px; margin-bottom:8px; border:1px solid %1; background-color:%2;\">"
                          "<tr><td style=\"padding:6px; background-color:%3;\">"
                          "<img src=\"%4\" width=\"%5\" height=\"%6\" alt=\"%7\"/>"
                          "</td></tr>"
                          "<tr><td style=\"padding:3px 8px; border-top:1px solid %1; color:%8; font-size:%9px; font-family:monospace;\">[IMG] %10 &nbsp;(%11&times;%12)</td></tr>"
                          "</table>")
        .arg(hex(p.border), hex(p.surfaceBg), hex(p.codeBg),
             esc(fileUrl))
        .arg(drawW)
        .arg(drawH)
        .arg(esc(caption), hex(p.fgDim))
        .arg(qMax(10, fontSize - 2))
        .arg(esc(caption))
        .arg(natural.width())
        .arg(natural.height());
}

QString renderInline(const QString &raw, const PipPalette &p, const QHash<QString, QString> &footnotes,
                     const QString &baseDir = {}, int maxImageWidth = 520, int fontSize = 14) {
    // Protect inline code spans first so markdown delimiters inside backticks
    // remain literal.
    QStringList placeholders;
    auto stash = [&](const QString &html) {
        const QString token = QStringLiteral("\x01%1\x02").arg(placeholders.size());
        placeholders.append(html);
        return token;
    };

    QString out = raw;

    // Extract both code spans and image markdown against the unescaped source
    // so image paths with '&' or spaces resolve accurately before HTML escaping.
    static const QRegularExpression codeSpanRe(QStringLiteral("(`+)([^`]|[^`].*?[^`])\\1(?!`)"));
    static const QRegularExpression imgRe(QStringLiteral("!\\[([^\\]]*)\\]\\((?:<([^>]+)>|([^)\"\\n]+?))(?:\\s+\"([^\"]*)\")?\\s*\\)"));
    {
        QString rebuilt;
        qsizetype pos = 0;
        while (pos < raw.size()) {
            const auto cm = codeSpanRe.match(raw, pos);
            const auto im = imgRe.match(raw, pos);
            const bool hasCode = cm.hasMatch();
            const bool hasImg = im.hasMatch();
            if (!hasCode && !hasImg) {
                rebuilt += esc(raw.mid(pos));
                break;
            }
            if (hasCode && (!hasImg || cm.capturedStart() <= im.capturedStart())) {
                rebuilt += esc(raw.mid(pos, cm.capturedStart() - pos));
                const QString codeText = esc(cm.captured(2));
                rebuilt += stash(QStringLiteral("<code style=\"background-color:%1; color:%2; font-family:monospace;\">&nbsp;%3&nbsp;</code>")
                                     .arg(hex(p.codeBg), hex(p.fgBright), codeText));
                pos = cm.capturedEnd();
            } else {
                rebuilt += esc(raw.mid(pos, im.capturedStart() - pos));
                const QString alt = im.captured(1);
                const QString src = !im.captured(2).isEmpty() ? im.captured(2) : im.captured(3);
                rebuilt += stash(renderImageHtml(alt, src, p, baseDir, maxImageWidth, fontSize));
                pos = im.capturedEnd();
            }
        }
        out = rebuilt;
    }

    // Links: [label](url)
    static const QRegularExpression linkRe(QStringLiteral("\\[([^\\]]+)\\]\\(([^)\\s]+)(?:\\s+\"([^\"]*)\")?\\)"));
    {
        QString rebuilt;
        qsizetype pos = 0;
        auto it = linkRe.globalMatch(out);
        while (it.hasNext()) {
            const auto m = it.next();
            rebuilt += out.mid(pos, m.capturedStart() - pos);
            const QString label = m.captured(1);
            const QString url = m.captured(2);
            if (isSafeUrl(url)) {
                rebuilt += stash(QStringLiteral("<a href=\"%1\" style=\"color:%2; text-decoration:underline;\">%3</a>")
                                     .arg(url, hex(p.accent), label));
            } else {
                rebuilt += label;
            }
            pos = m.capturedEnd();
        }
        rebuilt += out.mid(pos);
        out = rebuilt;
    }

    // Autolinks: <https://...> or bare https://...
    static const QRegularExpression autoLinkRe(QStringLiteral("&lt;(https?://[^\\s&]+)&gt;"));
    {
        QString rebuilt;
        qsizetype pos = 0;
        auto it = autoLinkRe.globalMatch(out);
        while (it.hasNext()) {
            const auto m = it.next();
            rebuilt += out.mid(pos, m.capturedStart() - pos);
            const QString url = m.captured(1);
            rebuilt += stash(QStringLiteral("<a href=\"%1\" style=\"color:%2; text-decoration:underline;\">%1</a>")
                                 .arg(url, hex(p.accent)));
            pos = m.capturedEnd();
        }
        rebuilt += out.mid(pos);
        out = rebuilt;
    }

    // Footnote references: [^id]
    static const QRegularExpression footnoteRefRe(QStringLiteral("\\[\\^([A-Za-z0-9_-]+)\\]"));
    {
        QString rebuilt;
        qsizetype pos = 0;
        auto it = footnoteRefRe.globalMatch(out);
        while (it.hasNext()) {
            const auto m = it.next();
            rebuilt += out.mid(pos, m.capturedStart() - pos);
            const QString id = m.captured(1);
            const QString tip = footnotes.contains(id) ? id : id;
            rebuilt += stash(QStringLiteral("<sup style=\"color:%1; font-size:small;\">[%2]</sup>")
                                 .arg(hex(p.accent), tip));
            pos = m.capturedEnd();
        }
        rebuilt += out.mid(pos);
        out = rebuilt;
    }

    // Bold + italic: ***text*** or ___text___
    static const QRegularExpression boldItalicRe(QStringLiteral("(\\*\\*\\*|___)(.+?)\\1"));
    out.replace(boldItalicRe,
                QStringLiteral("<b style=\"color:%1;\"><i>\\2</i></b>").arg(hex(p.fgBright)));

    // Bold: **text** or __text__
    static const QRegularExpression boldRe(QStringLiteral("(\\*\\*|__)(.+?)\\1"));
    out.replace(boldRe, QStringLiteral("<b style=\"color:%1;\">\\2</b>").arg(hex(p.fgBright)));

    // Italic: *text* or _text_ (avoid intraword underscores)
    static const QRegularExpression italicStarRe(QStringLiteral("(?<!\\*)\\*([^*\\n]+)\\*(?!\\*)"));
    out.replace(italicStarRe, QStringLiteral("<i>\\1</i>"));
    static const QRegularExpression italicUnderRe(QStringLiteral("(?<![A-Za-z0-9_])_([^_\\n]+)_(?![A-Za-z0-9_])"));
    out.replace(italicUnderRe, QStringLiteral("<i>\\1</i>"));

    // Strikethrough: ~~text~~
    static const QRegularExpression strikeRe(QStringLiteral("~~(.+?)~~"));
    out.replace(strikeRe, QStringLiteral("<s style=\"color:%1;\">\\1</s>").arg(hex(p.fgDim)));

    // Highlight: ==text== (classic phosphor inverted band!)
    static const QRegularExpression markRe(QStringLiteral("==(.+?)=="));
    out.replace(markRe,
                QStringLiteral("<span style=\"background-color:%1; color:%2; font-weight:bold;\">&nbsp;\\1&nbsp;</span>")
                    .arg(hex(p.fg), hex(p.screenBg)));

    // Restore stashed tokens (in reverse order in case of nesting).
    for (qsizetype i = placeholders.size() - 1; i >= 0; --i) {
        out.replace(QStringLiteral("\x01%1\x02").arg(i), placeholders[i]);
    }
    return out;
}

bool isHorizontalRule(const QString &line) {
    const QString t = line.trimmed();
    if (t.size() < 3)
        return false;
    QChar ch;
    int count = 0;
    for (QChar c : t) {
        if (c.isSpace())
            continue;
        if (ch.isNull()) {
            if (c != '-' && c != '*' && c != '_')
                return false;
            ch = c;
        } else if (c != ch) {
            return false;
        }
        ++count;
    }
    return count >= 3;
}

bool isTableSeparator(const QString &line) {
    const QString t = line.trimmed();
    if (!t.contains('|') || !t.contains('-'))
        return false;
    const QStringList parts = t.split('|', Qt::KeepEmptyParts);
    int cells = 0;
    for (int i = 0; i < parts.size(); ++i) {
        const QString cell = parts[i].trimmed();
        if (cell.isEmpty() && (i == 0 || i == parts.size() - 1))
            continue;
        static const QRegularExpression sepCellRe(QStringLiteral("^:?-{1,}:?$"));
        if (!sepCellRe.match(cell).hasMatch())
            return false;
        ++cells;
    }
    return cells > 0;
}

QStringList splitTableRow(const QString &line) {
    QString t = line.trimmed();
    if (t.startsWith('|'))
        t.remove(0, 1);
    if (t.endsWith('|'))
        t.chop(1);
    QStringList cells;
    QString current;
    bool escaped = false;
    for (QChar c : t) {
        if (escaped) {
            current += c;
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '|') {
            cells.append(current.trimmed());
            current.clear();
        } else {
            current += c;
        }
    }
    cells.append(current.trimmed());
    return cells;
}

QStringList parseAlignments(const QString &sepLine) {
    QStringList aligns;
    for (const QString &cell : splitTableRow(sepLine)) {
        const bool left = cell.startsWith(':');
        const bool right = cell.endsWith(':');
        if (left && right)
            aligns.append(QStringLiteral("center"));
        else if (right)
            aligns.append(QStringLiteral("right"));
        else
            aligns.append(QStringLiteral("left"));
    }
    return aligns;
}

bool isBlockStart(const QStringList &lines, int index) {
    const QString &line = lines[index];
    const QString t = line.trimmed();
    if (t.isEmpty())
        return true;
    static const QRegularExpression headingRe(QStringLiteral("^#{1,6}\\s+"));
    static const QRegularExpression fenceRe(QStringLiteral("^```|^~~~"));
    static const QRegularExpression ulRe(QStringLiteral("^[-*+]\\s+"));
    static const QRegularExpression olRe(QStringLiteral("^\\d+\\.\\s+"));
    static const QRegularExpression fnDefRe(QStringLiteral("^\\[\\^([A-Za-z0-9_-]+)\\]:\\s*"));
    if (headingRe.match(t).hasMatch() || fenceRe.match(t).hasMatch()
        || t.startsWith('>') || ulRe.match(t).hasMatch()
        || olRe.match(t).hasMatch() || isHorizontalRule(t)
        || fnDefRe.match(t).hasMatch())
        return true;
    if (line.contains('|') && index + 1 < lines.size() && isTableSeparator(lines[index + 1]))
        return true;
    return false;
}

} // namespace

QString MarkdownRenderer::render(const QString &markdown, const PipPalette &p, int fontSize,
                                 const QString &baseDir, int maxImageWidth) {
    QString normalized = markdown;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QChar('\r'), QChar('\n'));
    const QStringList lines = normalized.split(QChar('\n'));

    // First pass: gather footnote definitions so inline refs know them.
    QHash<QString, QString> footnotes;
    QStringList footnoteOrder;
    static const QRegularExpression fnDefRe(QStringLiteral("^\\[\\^([A-Za-z0-9_-]+)\\]:\\s*(.*)$"));
    for (const QString &line : lines) {
        const auto m = fnDefRe.match(line.trimmed());
        if (m.hasMatch()) {
            const QString id = m.captured(1);
            if (!footnotes.contains(id))
                footnoteOrder.append(id);
            footnotes.insert(id, m.captured(2));
        }
    }

    QString html;
    html += QStringLiteral("<html><body style=\"background-color:%1; color:%2; font-family:monospace; font-size:%3px; margin:0; padding:0;\">")
                .arg(hex(p.screenBg), hex(p.fg))
                .arg(fontSize);

    static const QRegularExpression headingRe(QStringLiteral("^(#{1,6})\\s+(.*)$"));
    static const QRegularExpression fenceRe(QStringLiteral("^\\s*(```|~~~)\\s*([^\\s`~]*)"));
    static const QRegularExpression taskRe(QStringLiteral("^(\\s*)[-*+]\\s+\\[([ xX])\\]\\s+(.*)$"));
    static const QRegularExpression ulRe(QStringLiteral("^(\\s*)[-*+]\\s+(.*)$"));
    static const QRegularExpression olRe(QStringLiteral("^(\\s*)(\\d+)\\.\\s+(.*)$"));

    int i = 0;
    while (i < lines.size()) {
        const QString &line = lines[i];
        const QString trimmed = line.trimmed();

        if (trimmed.isEmpty()) {
            ++i;
            continue;
        }

        // Skip footnote definition blocks here; render them at the bottom.
        if (fnDefRe.match(trimmed).hasMatch()) {
            ++i;
            continue;
        }

        // Fenced code block.
        if (const auto fm = fenceRe.match(line); fm.hasMatch()) {
            const QString fence = fm.captured(1);
            const QString lang = fm.captured(2).toUpper();
            QStringList codeLines;
            ++i;
            while (i < lines.size() && !lines[i].trimmed().startsWith(fence)) {
                codeLines.append(esc(lines[i]));
                ++i;
            }
            if (i < lines.size())
                ++i;

            html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:8px; margin-bottom:10px; border:1px solid %1; background-color:%2;\">")
                        .arg(hex(p.border), hex(p.codeBg));
            if (!lang.isEmpty()) {
                html += QStringLiteral("<tr><td style=\"background-color:%1; color:%2; padding:3px 8px; font-size:%3px; font-weight:bold; border-bottom:1px solid %4;\">[ %5 ]</td></tr>")
                            .arg(hex(p.surfaceBg), hex(p.fgDim))
                            .arg(qMax(10, fontSize - 2))
                            .arg(hex(p.border), esc(lang));
            }
            const QString body = codeLines.isEmpty() ? QStringLiteral("&nbsp;") : codeLines.join(QStringLiteral("<br/>"));
            html += QStringLiteral("<tr><td style=\"padding:8px 10px; color:%1; font-family:monospace; font-size:%2px; white-space:pre;\">%3</td></tr></table>")
                        .arg(hex(p.fgBright))
                        .arg(qMax(11, fontSize - 1))
                        .arg(body);
            continue;
        }

        // Heading (# .. ######).
        if (const auto hm = headingRe.match(trimmed); hm.hasMatch()) {
            const int level = hm.captured(1).size();
            const QString content = renderInline(hm.captured(2).trimmed(), p, footnotes, baseDir, maxImageWidth, fontSize);
            const int scale = level == 1 ? fontSize + 10
                            : level == 2 ? fontSize + 6
                            : level == 3 ? fontSize + 3
                            : level == 4 ? fontSize + 1
                                         : fontSize;
            const QString color = level <= 2 ? hex(p.fgBright) : (level == 3 ? hex(p.fg) : hex(p.accent));
            if (level == 1) {
                html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:10px; margin-bottom:8px;\">"
                                       "<tr><td style=\"color:%1; font-size:%2px; font-weight:bold; padding-bottom:4px; border-bottom:2px solid %3;\">%4</td></tr></table>")
                            .arg(color).arg(scale).arg(hex(p.borderBright), content);
            } else if (level == 2) {
                html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:10px; margin-bottom:6px;\">"
                                       "<tr><td style=\"color:%1; font-size:%2px; font-weight:bold; padding-bottom:3px; border-bottom:1px solid %3;\">&gt; %4</td></tr></table>")
                            .arg(color).arg(scale).arg(hex(p.border), content);
            } else {
                const QString prefix = QString(level - 2, QChar('>'));
                html += QStringLiteral("<p style=\"margin-top:8px; margin-bottom:4px; color:%1; font-size:%2px; font-weight:bold;\">%3 %4</p>")
                            .arg(color).arg(scale).arg(esc(prefix), content);
            }
            ++i;
            continue;
        }

        // Horizontal rule.
        if (isHorizontalRule(trimmed)) {
            html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:10px; margin-bottom:10px;\">"
                                   "<tr><td style=\"border-top:1px solid %1; font-size:2px;\">&nbsp;</td></tr></table>")
                        .arg(hex(p.borderBright));
            ++i;
            continue;
        }

        // Table.
        if (line.contains('|') && i + 1 < lines.size() && isTableSeparator(lines[i + 1])) {
            const QStringList headers = splitTableRow(line);
            const QStringList aligns = parseAlignments(lines[i + 1]);
            i += 2;
            html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"5\" style=\"margin-top:8px; margin-bottom:10px; border-collapse:collapse; border:1px solid %1;\">")
                        .arg(hex(p.border));
            html += QStringLiteral("<tr>");
            for (int c = 0; c < headers.size(); ++c) {
                const QString align = c < aligns.size() ? aligns[c] : QStringLiteral("left");
                html += QStringLiteral("<th align=\"%1\" style=\"background-color:%2; color:%3; border:1px solid %4; font-weight:bold; padding:5px 8px;\">%5</th>")
                            .arg(align, hex(p.surfaceBg), hex(p.fgBright), hex(p.border),
                                 renderInline(headers[c], p, footnotes, baseDir, maxImageWidth, fontSize));
            }
            html += QStringLiteral("</tr>");
            while (i < lines.size() && lines[i].contains('|') && !lines[i].trimmed().isEmpty()) {
                const QStringList row = splitTableRow(lines[i]);
                html += QStringLiteral("<tr>");
                for (int c = 0; c < headers.size(); ++c) {
                    const QString align = c < aligns.size() ? aligns[c] : QStringLiteral("left");
                    const QString cellText = c < row.size() ? row[c] : QString();
                    html += QStringLiteral("<td align=\"%1\" style=\"border:1px solid %2; color:%3; padding:4px 8px;\">%4</td>")
                                .arg(align, hex(p.border), hex(p.fg),
                                     renderInline(cellText, p, footnotes, baseDir, maxImageWidth, fontSize));
                }
                html += QStringLiteral("</tr>");
                ++i;
            }
            html += QStringLiteral("</table>");
            continue;
        }

        // Blockquote.
        if (trimmed.startsWith('>')) {
            QStringList quoteLines;
            while (i < lines.size() && lines[i].trimmed().startsWith('>')) {
                QString ql = lines[i].trimmed().mid(1);
                if (ql.startsWith(' '))
                    ql.remove(0, 1);
                quoteLines.append(ql);
                ++i;
            }
            QString inner;
            for (int q = 0; q < quoteLines.size(); ++q) {
                if (quoteLines[q].trimmed().isEmpty()) {
                    inner += QStringLiteral("<br/>");
                } else {
                    if (q > 0 && !quoteLines[q - 1].trimmed().isEmpty())
                        inner += QStringLiteral("<br/>");
                    inner += renderInline(quoteLines[q], p, footnotes, baseDir, maxImageWidth, fontSize);
                }
            }
            html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:6px; margin-bottom:8px; background-color:%1; border-left:3px solid %2;\">"
                                   "<tr><td style=\"padding:6px 12px; color:%3; font-style:italic;\">%4</td></tr></table>")
                        .arg(hex(p.surfaceBg), hex(p.fgBright), hex(p.fg), inner);
            continue;
        }

        // Task list / Bullet list.
        if (taskRe.match(line).hasMatch() || ulRe.match(line).hasMatch()) {
            html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"2\" style=\"margin-top:4px; margin-bottom:6px;\">");
            while (i < lines.size()) {
                const auto tm = taskRe.match(lines[i]);
                if (tm.hasMatch()) {
                    const int indent = tm.captured(1).size() / 2 * 16;
                    const bool checked = tm.captured(2).toLower() == QStringLiteral("x");
                    const QString marker = checked
                        ? QStringLiteral("<span style=\"background-color:%1; color:%2; font-weight:bold;\">[X]</span>").arg(hex(p.fg), hex(p.screenBg))
                        : QStringLiteral("<span style=\"color:%1;\">[ ]</span>").arg(hex(p.fgBright));
                    const QString textHtml = checked
                        ? QStringLiteral("<s style=\"color:%1;\">%2</s>").arg(hex(p.fgDim), renderInline(tm.captured(3), p, footnotes, baseDir, maxImageWidth, fontSize))
                        : renderInline(tm.captured(3), p, footnotes, baseDir, maxImageWidth, fontSize);
                    html += QStringLiteral("<tr><td width=\"%1\" style=\"padding-left:%2px; vertical-align:top; white-space:nowrap;\">%3&nbsp;</td>"
                                           "<td style=\"color:%4; vertical-align:top;\">%5</td></tr>")
                                .arg(32 + indent).arg(indent).arg(marker, hex(p.fg), textHtml);
                    ++i;
                    continue;
                }
                const auto um = ulRe.match(lines[i]);
                if (um.hasMatch()) {
                    const int indent = um.captured(1).size() / 2 * 16;
                    html += QStringLiteral("<tr><td width=\"%1\" style=\"padding-left:%2px; color:%3; vertical-align:top; white-space:nowrap;\">&#9632;&nbsp;</td>"
                                           "<td style=\"color:%4; vertical-align:top;\">%5</td></tr>")
                                .arg(20 + indent).arg(indent).arg(hex(p.fgBright), hex(p.fg),
                                                                 renderInline(um.captured(2), p, footnotes, baseDir, maxImageWidth, fontSize));
                    ++i;
                    continue;
                }
                break;
            }
            html += QStringLiteral("</table>");
            continue;
        }

        // Ordered list.
        if (olRe.match(line).hasMatch()) {
            html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"2\" style=\"margin-top:4px; margin-bottom:6px;\">");
            while (i < lines.size()) {
                const auto om = olRe.match(lines[i]);
                if (!om.hasMatch())
                    break;
                const int indent = om.captured(1).size() / 2 * 16;
                html += QStringLiteral("<tr><td width=\"%1\" style=\"padding-left:%2px; color:%3; font-weight:bold; vertical-align:top; white-space:nowrap;\">%4.&nbsp;</td>"
                                       "<td style=\"color:%5; vertical-align:top;\">%6</td></tr>")
                            .arg(28 + indent).arg(indent).arg(hex(p.fgBright), om.captured(2), hex(p.fg),
                                                             renderInline(om.captured(3), p, footnotes, baseDir, maxImageWidth, fontSize));
                ++i;
            }
            html += QStringLiteral("</table>");
            continue;
        }

        // Paragraph (joins consecutive non-block lines).
        QStringList paraLines;
        while (i < lines.size() && !isBlockStart(lines, i)) {
            paraLines.append(lines[i]);
            ++i;
        }
        if (paraLines.isEmpty()) {
            paraLines.append(line);
            ++i;
        }
        QString joined;
        for (int k = 0; k < paraLines.size(); ++k) {
            if (k > 0)
                joined += QStringLiteral("<br/>");
            joined += renderInline(paraLines[k], p, footnotes, baseDir, maxImageWidth, fontSize);
        }
        html += QStringLiteral("<p style=\"margin-top:4px; margin-bottom:8px; line-height:132%; color:%1;\">%2</p>")
                    .arg(hex(p.fg), joined);
    }

    // Footnote section at the bottom if any definitions exist.
    if (!footnoteOrder.isEmpty()) {
        html += QStringLiteral("<table width=\"100%\" cellspacing=\"0\" cellpadding=\"0\" style=\"margin-top:16px; border-top:1px solid %1;\">")
                    .arg(hex(p.border));
        for (const QString &id : footnoteOrder) {
            html += QStringLiteral("<tr><td style=\"padding-top:4px; color:%1; font-size:%2px;\"><b style=\"color:%3;\">[^%4]:</b> %5</td></tr>")
                        .arg(hex(p.fgDim))
                        .arg(qMax(10, fontSize - 2))
                        .arg(hex(p.accent), esc(id), renderInline(footnotes.value(id), p, footnotes, baseDir, maxImageWidth, fontSize));
        }
        html += QStringLiteral("</table>");
    }

    html += QStringLiteral("</body></html>");
    return html;
}
