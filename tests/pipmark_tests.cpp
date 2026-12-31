#include <QClipboard>
#include <QDir>
#include <QFile>
#include <cmath>
#include <QGuiApplication>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QMimeData>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QWheelEvent>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "foldermanager.h"
#include "journalservice.h"
#include "markdownrenderer.h"
#include "proofreader.h"
#include "theme.h"
#include "translator.h"

namespace {

class FakeFilePicker : public FilePicker {
    Q_OBJECT
public:
    explicit FakeFilePicker(QObject *parent = nullptr) : FilePicker(parent) {}
    void openFile(const QString &folder = {}) override {
        lastOpenFolder = folder;
        if (!nextOpen.isEmpty())
            emit openSelected(QUrl::fromLocalFile(nextOpen));
    }
    void saveFile(const QUrl &suggestedUrl) override {
        lastSuggestedUrl = suggestedUrl;
        if (!nextSave.isEmpty())
            emit saveSelected(QUrl::fromLocalFile(nextSave));
    }
    void openFolder(const QString &folder = {}) override {
        lastFolderRequest = folder;
        if (!nextFolder.isEmpty())
            emit folderSelected(QUrl::fromLocalFile(nextFolder));
    }
    QString nextOpen;
    QString nextSave;
    QString nextFolder;
    QString lastOpenFolder;
    QString lastFolderRequest;
    QUrl lastSuggestedUrl;
};

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class PipMarkTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

    void backendFileRoundTripAndDirtyTracking() {
        QTemporaryDir dir;
        auto *picker = new FakeFilePicker;
        Backend backend(nullptr, picker, false);
        picker->setParent(&backend);

        const QString docPath = dir.filePath("note.md");
        QVERIFY(write(docPath, "Hello\xC2\xA0World\nLine 2\n"));
        QVERIFY(backend.openPath(docPath));
        QCOMPARE(backend.fileName(), QString("note.md"));
        QVERIFY(!backend.modified());
        QVERIFY(backend.text().contains(QChar(0x00A0)));

        const QString original = backend.text();
        backend.updateTextFromEditor(original + "Extra");
        QVERIFY(backend.modified());

        // Reverting to the exact saved text clears modified state.
        backend.updateTextFromEditor(original);
        QVERIFY(!backend.modified());

        backend.updateTextFromEditor("# Saved\nContent\xC2\xA0stays");
        const QString savePath = dir.filePath("out.md");
        picker->nextSave = savePath;
        backend.saveAs();
        QVERIFY(!backend.modified());
        QCOMPARE(backend.filePath(), QFileInfo(savePath).absoluteFilePath());

        QFile saved(savePath);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(saved.readAll()), QString("# Saved\nContent\xC2\xA0stays"));
    }

    void markdownRendererCoversElementsAndEscapesHtml() {
        const PipPalette p = Backend::paletteForId("green", nullptr);
        const QString md = QStringLiteral(
            "# Title\n\n"
            "Text with **bold**, *italic*, ~~strike~~, ==mark==, `code`, "
            "[link](https://example.com), ![img](a.png), and <script>alert(1)</script>.\n\n"
            "> Quoted line\n\n"
            "- [x] Done task\n"
            "- [ ] Open task\n"
            "- Bullet\n\n"
            "1. First\n"
            "2. Second\n\n"
            "| A | B |\n| :--- | ---: |\n| 1 | 2 |\n\n"
            "```sh\necho <hi>\n```\n\n"
            "---\n\n"
            "Ref[^1]\n\n"
            "[^1]: Footnote body\n");
        const QString html = MarkdownRenderer::render(md, p, 14);
        QVERIFY(html.contains("Title"));
        QVERIFY(html.contains("<b style="));
        QVERIFY(html.contains("<i>italic</i>"));
        QVERIFY(html.contains("<s style="));
        QVERIFY(html.contains("mark"));
        QVERIFY(html.contains("<code style="));
        QVERIFY(html.contains("href=\"https://example.com\""));
        QVERIFY(html.contains("[IMG NOT FOUND: a.png]"));
        QVERIFY(!html.contains("<script>"));
        QVERIFY(html.contains("&lt;script&gt;"));
        QVERIFY(html.contains("[X]"));
        QVERIFY(html.contains("[ ]"));
        QVERIFY(html.contains("<th align=\"left\""));
        QVERIFY(html.contains("<td align=\"right\""));
        QVERIFY(html.contains("&lt;hi&gt;"));
        QVERIFY(html.contains("Footnote body"));
    }

    void formatEditsWrapUnwrapAndToggleLines() {
        Backend backend(nullptr, nullptr, false);

        // Bold wrap then unwrap.
        auto wrap = backend.computeFormatEdit("bold", "hello world", 6, 11);
        QCOMPARE(wrap.value("replacement").toString(), QString("**world**"));

        auto unwrap = backend.computeFormatEdit("bold", "hello **world**", 8, 13);
        QCOMPARE(unwrap.value("start").toInt(), 6);
        QCOMPARE(unwrap.value("end").toInt(), 15);
        QCOMPARE(unwrap.value("replacement").toString(), QString("world"));

        // Heading switch and toggle off.
        auto h1 = backend.computeFormatEdit("h1", "hello", 0, 0);
        QCOMPARE(h1.value("replacement").toString(), QString("# hello"));
        auto h2 = backend.computeFormatEdit("h2", "# hello", 0, 0);
        QCOMPARE(h2.value("replacement").toString(), QString("## hello"));
        auto h2Off = backend.computeFormatEdit("h2", "## hello", 0, 0);
        QCOMPARE(h2Off.value("replacement").toString(), QString("hello"));

        // Multi-line task list and numbered list.
        auto tasks = backend.computeFormatEdit("task", "one\ntwo", 0, 7);
        QCOMPARE(tasks.value("replacement").toString(), QString("- [ ] one\n- [ ] two"));
        auto numbered = backend.computeFormatEdit("number", "one\ntwo", 0, 7);
        QCOMPARE(numbered.value("replacement").toString(), QString("1. one\n2. two"));

        // Link, image, table, codeblock, rule, footnote.
        QVERIFY(backend.computeFormatEdit("link", "docs", 0, 4).value("replacement").toString().startsWith("[docs]("));
        QVERIFY(backend.computeFormatEdit("image", "", 0, 0).value("replacement").toString().startsWith("!["));
        QVERIFY(backend.computeFormatEdit("table", "", 0, 0).value("replacement").toString().contains("| Column A |"));
        QVERIFY(backend.computeFormatEdit("codeblock", "ls", 0, 2).value("replacement").toString().contains("```sh\nls\n```"));
        QVERIFY(backend.computeFormatEdit("rule", "abc", 3, 3).value("replacement").toString().contains("---"));
        QVERIFY(backend.computeFormatEdit("footnote", "note", 4, 4).value("replacement").toString().contains("[^1]"));
    }

    void findSearchesAndWrapsAround() {
        Backend backend(nullptr, nullptr, false);
        backend.updateTextFromEditor("Alpha beta alpha ALPHA");

        auto r1 = backend.updateFind("alpha", false, 0);
        QVERIFY(r1.value("found").toBool());
        QCOMPARE(backend.matchCount(), 3);
        QCOMPARE(r1.value("start").toInt(), 0);

        auto r2 = backend.findNext("alpha", false, 0);
        QCOMPARE(r2.value("start").toInt(), 11);

        auto r3 = backend.findPrev("alpha", false, 0);
        QCOMPARE(r3.value("start").toInt(), 17);

        auto cs = backend.updateFind("alpha", true, 0);
        QVERIFY(cs.value("found").toBool());
        QCOMPARE(backend.matchCount(), 1);
        QCOMPARE(cs.value("start").toInt(), 11);
    }

    void paletteCyclesAndFollowsOmarchyTheme() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\nbg = \"#fafafa\"\nforeground = \"#202020\"\n"));
        Theme theme(dir.path());
        Backend backend(&theme, nullptr, false);

        QCOMPARE(backend.paletteId(), QString("omarchy"));
        const QVariantMap map = backend.paletteMap();
        QCOMPARE(map.value("screenBg").value<QColor>(), QColor("#fafafa"));
        QCOMPARE(map.value("accent").value<QColor>(), QColor("#112233"));
        QVERIFY(map.value("error").value<QColor>().isValid());
        QVERIFY(map.value("onError").value<QColor>().isValid());
        QVERIFY(map.value("warning").value<QColor>().isValid());
        QVERIFY(map.value("success").value<QColor>().isValid());
        backend.cyclePalette();
        QCOMPARE(backend.paletteId(), QString("green"));
        backend.cyclePalette();
        QCOMPARE(backend.paletteId(), QString("amber"));
    }

    void builtinPalettesMeetWcagAaContrast() {
        auto relLum = [](const QColor &c) {
            auto ch = [](double v) {
                return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * ch(c.redF()) + 0.7152 * ch(c.greenF()) + 0.0722 * ch(c.blueF());
        };
        auto contrast = [&](const QColor &a, const QColor &b) {
            const double la = relLum(a);
            const double lb = relLum(b);
            return (qMax(la, lb) + 0.05) / (qMin(la, lb) + 0.05);
        };

        for (const QString &id : QStringList{"green", "amber", "blue", "white"}) {
            const PipPalette p = Backend::paletteForId(id, nullptr);
            auto check = [&](const char *label, const QColor &fg, const QColor &bg, double minRatio) {
                const double ratio = contrast(fg, bg);
                QVERIFY2(ratio >= minRatio,
                         qPrintable(QString("%1 %2: %3 < %4").arg(id, label).arg(ratio, 0, 'f', 2).arg(minRatio)));
            };
            check("fg/screenBg", p.fg, p.screenBg, 4.5);
            check("fg/surfaceBg", p.fg, p.surfaceBg, 4.5);
            check("fgBright/screenBg", p.fgBright, p.screenBg, 4.5);
            check("fgDim/screenBg", p.fgDim, p.screenBg, 4.5);
            check("fgDim/surfaceBg", p.fgDim, p.surfaceBg, 4.5);
            check("fgDim/codeBg", p.fgDim, p.codeBg, 4.5);
            check("accent/screenBg", p.accent, p.screenBg, 4.5);
            check("accentFg/accent", p.accentFg, p.accent, 4.5);
            check("error/screenBg", p.error, p.screenBg, 4.5);
            check("error/surfaceBg", p.error, p.surfaceBg, 4.5);
            check("onError/error", p.onError, p.error, 4.5);
            check("warning/screenBg", p.warning, p.screenBg, 4.5);
            check("success/screenBg", p.success, p.screenBg, 4.5);
            check("border/screenBg", p.border, p.screenBg, 3.0);
            check("border/surfaceBg", p.border, p.surfaceBg, 3.0);
            check("borderBright/screenBg", p.borderBright, p.screenBg, 3.0);
        }
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void englishCatalogListsEveryString() {
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void autosaveSavesAfterDelayRespectsPauseAndToggle() {
        QTemporaryDir dir;
        Backend backend(nullptr, nullptr, false);

        // Defaults: enabled with a 5-second delay.
        QVERIFY(backend.autosaveEnabled());
        QCOMPARE(backend.autosaveDelaySeconds(), 5);

        // Clamps out-of-range delays cleanly.
        backend.setAutosaveDelaySeconds(0);
        QCOMPARE(backend.autosaveDelaySeconds(), 1);
        backend.setAutosaveDelaySeconds(999);
        QCOMPARE(backend.autosaveDelaySeconds(), 300);

        // Use a 1-second delay for fast deterministic testing.
        backend.setAutosaveDelaySeconds(1);

        // Untitled documents never trigger autosave.
        backend.newDocument();
        backend.updateTextFromEditor("untitled draft");
        QVERIFY(!backend.isAutosavePending());

        // Open a real file and edit it.
        const QString docPath = dir.filePath("auto.md");
        QVERIFY(write(docPath, "initial"));
        QVERIFY(backend.openPath(docPath));
        backend.updateTextFromEditor("updated via autosave");
        QVERIFY(backend.modified());
        QVERIFY(backend.isAutosavePending());

        // Pausing cancels the pending autosave until resumed.
        backend.setAutosavePaused(true);
        QVERIFY(!backend.isAutosavePending());
        backend.setAutosavePaused(false);
        QVERIFY(backend.isAutosavePending());

        // Wait for autosave to commit atomically to disk.
        QTRY_VERIFY_WITH_TIMEOUT(!backend.modified(), 3000);
        QFile disk(docPath);
        QVERIFY(disk.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(disk.readAll()), QString("updated via autosave"));
        QVERIFY(backend.statusMessage().contains("Autosaved"));

        // Disabling autosave cancels any pending write.
        backend.updateTextFromEditor("after disable");
        QVERIFY(backend.isAutosavePending());
        backend.setAutosaveEnabled(false);
        QVERIFY(!backend.isAutosavePending());
        QTest::qWait(1200);
        QVERIFY(backend.modified());
    }

    void markdownRendererEmbedsPngJpgAndJpegImages() {
        QTemporaryDir dir;
        const QString pngPath = dir.filePath("shot.png");
        const QString jpgPath = dir.filePath("my photo.jpg");
        const QString jpegPath = dir.filePath("WIDE.JPEG");

        QImage small(120, 60, QImage::Format_RGB32);
        small.fill(Qt::green);
        QVERIFY(small.save(pngPath, "PNG"));

        QImage photo(160, 100, QImage::Format_RGB32);
        photo.fill(Qt::yellow);
        QVERIFY(photo.save(jpgPath, "JPG"));

        QImage wide(1000, 500, QImage::Format_RGB32);
        wide.fill(Qt::cyan);
        QVERIFY(wide.save(jpegPath, "JPEG"));

        const PipPalette p = Backend::paletteForId("green", nullptr);
        const QString md = QStringLiteral(
            "![PNG Shot](shot.png)\n\n"
            "![Space Photo](<my photo.jpg>)\n\n"
            "![Wide JPEG](WIDE.JPEG)\n\n"
            "![Missing](nope.png)\n\n"
            "![Remote](https://example.com/pic.png)\n\n"
            "![Other](anim.gif)\n");
        const QString html = MarkdownRenderer::render(md, p, 14, dir.path(), 400);

        QVERIFY(html.contains("<img src=\"file://"));
        QVERIFY(html.contains("shot.png"));
        QVERIFY(html.contains("width=\"120\" height=\"60\""));
        QVERIFY(html.contains("my%20photo.jpg"));
        QVERIFY(html.contains("width=\"160\" height=\"100\""));
        // 1000x500 constrained to maxImageWidth=400 scales proportionally to 400x200.
        QVERIFY(html.contains("width=\"400\" height=\"200\""));
        QVERIFY(html.contains("[IMG NOT FOUND: nope.png]"));
        QVERIFY(html.contains("[REMOTE IMG: Remote]"));
        QVERIFY(html.contains("[IMG: Other]"));

        // Backend resolves relative images from the opened document's directory.
        const QString docPath = dir.filePath("doc.md");
        QVERIFY(write(docPath, "![Demo](shot.png)\n"));
        Backend backend(nullptr, nullptr, false);
        QVERIFY(backend.openPath(docPath));
        QVERIFY(backend.renderedHtml().contains("<img src=\"file://"));
        QVERIFY(backend.renderedHtml().contains("shot.png"));
    }

    void defaultNewFileNameUsesTimestampFormat() {
        const QDateTime fixed(QDate(2026, 12, 23), QTime(7, 21, 5));
        QCOMPARE(Backend::defaultNewFileName(fixed), QString("2026-12-23_072105.md"));

        auto *picker = new FakeFilePicker;
        Backend backend(nullptr, picker, false);
        picker->setParent(&backend);

        static const QRegularExpression stampRe("^\\d{4}-\\d{2}-\\d{2}_\\d{6}\\.md$");
        backend.newDocument();
        QVERIFY2(stampRe.match(backend.fileName()).hasMatch(), qPrintable(backend.fileName()));

        picker->nextSave.clear();
        backend.saveAs();
        QCOMPARE(QFileInfo(picker->lastSuggestedUrl.toLocalFile()).fileName(), backend.fileName());
    }

    void proofreaderMasksMarkdownAndDetectsGrammar() {
        const QString md = QStringLiteral(
            "This is the the test with a apple and an cat.\n"
            "First sentence. second sentence with i and alot of ideas.\n"
            "It could of worked,right ? Check  spaces.\n"
            "Valid: an hour and a university and e.g. this stays fine.\n"
            "```sh\n"
            "the the recieve a apple\n"
            "```\n"
            "Inline `the the` and [link](a_apple.png) and https://example.com/the\n");
        const QString masked = Proofreader::maskMarkdown(md);
        QVERIFY(!masked.contains("recieve"));
        QVERIFY(!masked.contains("a_apple.png"));
        QVERIFY(!masked.contains("https://"));

        const QVector<ProofIssue> issues = Proofreader::analyzeGrammar(md, masked);
        auto hasMsg = [&](const QString &needle) {
            for (const ProofIssue &i : issues) {
                if (i.message.contains(needle, Qt::CaseInsensitive))
                    return true;
            }
            return false;
        };
        QVERIFY(hasMsg("Repeated word"));
        QVERIFY(hasMsg("Use \"an\" before \"apple\""));
        QVERIFY(hasMsg("Use \"a\" before \"cat\""));
        QVERIFY(hasMsg("Capitalize start of sentence"));
        QVERIFY(hasMsg("Capitalize pronoun \"I\""));
        QVERIFY(hasMsg("a lot"));
        QVERIFY(hasMsg("have"));
        QVERIFY(hasMsg("Add space after"));
        QVERIFY(hasMsg("Remove space before"));
        QVERIFY(hasMsg("Multiple consecutive spaces"));
        // Verify code-block lines and exceptions were not falsely flagged.
        QVERIFY(!hasMsg("hour"));
        QVERIFY(!hasMsg("university"));
        QVERIFY(!hasMsg("this"));
    }

    void proofreaderDictionaryAndSpellCheckWork() {
        QTemporaryDir dir;
        const QString dictPath = dir.filePath("dict.txt");
        Proofreader proof(dictPath);

        // Add, dedupe case-insensitively, persist, and reload.
        QVERIFY(proof.addWord("PipMark"));
        QVERIFY(!proof.addWord("pipmark"));
        QCOMPARE(proof.userDictionary(), QStringList{"PipMark"});

        Proofreader reloaded(dictPath);
        QCOMPARE(reloaded.userDictionary(), QStringList{"PipMark"});
        QVERIFY(reloaded.isWordAccepted("pipmark"));

        // Ignore for session does not persist.
        reloaded.ignoreForSession("RadAway");
        QVERIFY(reloaded.isWordAccepted("radaway"));
        reloaded.clearSessionIgnores();
        QVERIFY(!reloaded.isWordAccepted("radaway"));

        // Run real async Hunspell check when a dictionary is installed on the machine.
        if (reloaded.hunspellAvailable()) {
            reloaded.checkNow("Please recieve PipMark and Zorkblat.");
            QTRY_VERIFY_WITH_TIMEOUT(reloaded.spellingIssueCount() >= 2, 3000);
            auto list = reloaded.issuesAsVariantList();
            bool sawRecieve = false;
            bool sawPipMark = false;
            for (const QVariant &v : list) {
                const QVariantMap m = v.toMap();
                if (m.value("word").toString() == "recieve") {
                    sawRecieve = true;
                    QVERIFY(m.value("suggestions").toStringList().contains("receive"));
                }
                if (m.value("word").toString() == "PipMark")
                    sawPipMark = true;
            }
            QVERIFY(sawRecieve);
            QVERIFY(!sawPipMark); // Accepted via user dictionary!

            // Adding a flagged word clears it immediately.
            QVERIFY(reloaded.addWord("Zorkblat"));
            bool sawZork = false;
            for (const ProofIssue &i : reloaded.issues()) {
                if (i.word == "Zorkblat")
                    sawZork = true;
            }
            QVERIFY(!sawZork);

            // Removing restores it on recheck.
            QVERIFY(reloaded.removeWord("Zorkblat"));
            QTRY_VERIFY_WITH_TIMEOUT([&] {
                for (const ProofIssue &i : reloaded.issues()) {
                    if (i.word == "Zorkblat")
                        return true;
                }
                return false;
            }(), 3000);
        }
    }

    void windowSplitViewIconMenuAndShortcutsWork() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        Backend backend(&theme, nullptr, false, nullptr, proof);
        proof->setParent(&backend);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // Default is Split View: both editor and preview panes visible.
        auto *editorPane = item(window->contentItem(), "editorPane");
        auto *previewPane = item(window->contentItem(), "previewPane");
        QVERIFY(editorPane && previewPane);
        QVERIFY(editorPane->isVisible());
        QVERIFY(previewPane->isVisible());

        // Mode switching via shortcuts.
        QTest::keyClick(window, Qt::Key_1, Qt::ControlModifier);
        QTRY_VERIFY(editorPane->isVisible() && !previewPane->isVisible());
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        QTRY_VERIFY(!editorPane->isVisible() && previewPane->isVisible());
        QTest::keyClick(window, Qt::Key_2, Qt::ControlModifier);
        QTRY_VERIFY(editorPane->isVisible() && previewPane->isVisible());

        // Clear doc and right-click inside editor to open the icon context menu.
        backend.newDocument();
        QTRY_COMPARE(backend.text(), QString(""));
        auto *editor = item(window->contentItem(), "markdownEditor");
        QVERIFY(editor);
        const QPointF editorPt = editor->mapToScene(QPointF(40, 40));
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, editorPt.toPoint());

        auto *menu = window->findChild<QObject *>("markdownIconMenu");
        QVERIFY(menu);
        QTRY_VERIFY(menu->property("opened").toBool());

        // All 18 Markdown option icons should exist inside the popup contentItem.
        auto *menuContent = menu->property("contentItem").value<QQuickItem *>();
        QVERIFY(menuContent);
        const QStringList expectedIcons = {
            "h1", "h2", "h3", "bold", "italic", "strike", "highlight", "code",
            "quote", "bullet", "number", "task", "codeblock", "rule", "link",
            "image", "table", "footnote"
        };
        for (const QString &id : expectedIcons) {
            QVERIFY2(item(menuContent, "mdAction_" + id) != nullptr, qPrintable("Missing icon: " + id));
        }

        // Click Bold icon and verify both source text and rendered HTML update!
        auto *boldTile = item(menuContent, "mdAction_bold");
        const QPointF boldPt = boldTile->mapToScene(QPointF(boldTile->width() / 2, boldTile->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, boldPt.toPoint());
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_COMPARE(backend.text(), QString("**bold text**"));
        QVERIFY(backend.renderedHtml().contains("bold text"));

        // Cycle palette (default is omarchy -> green).
        QCOMPARE(backend.paletteId(), QString("omarchy"));
        QTest::keyClick(window, Qt::Key_P, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_COMPARE(backend.paletteId(), QString("green"));

        // Adding newlines past the bottom of the editor scrolls the cursor into view.
        auto *editorFlick = item(window->contentItem(), "editorFlick");
        QVERIFY(editorFlick);
        backend.newDocument();
        QTRY_COMPARE(backend.text(), QString(""));
        editor->forceActiveFocus();
        for (int i = 0; i < 60; ++i)
            QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(editorFlick->property("contentY").toReal() > 0.0);
        const QRectF cursorRect = editor->property("cursorRectangle").toRectF();
        const qreal viewTop = editorFlick->property("contentY").toReal();
        const qreal viewBottom = viewTop + editorFlick->height();
        QVERIFY2(cursorRect.y() >= viewTop && cursorRect.y() + cursorRect.height() <= viewBottom,
                 qPrintable(QString("cursor [%1..%2] outside view [%3..%4]")
                                .arg(cursorRect.y()).arg(cursorRect.y() + cursorRect.height())
                                .arg(viewTop).arg(viewBottom)));

        // Help dialog opens on F1 and closes on Escape.
        auto *help = window->findChild<QObject *>("helpDialog");
        QVERIFY(help);
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        // Proofread panel opens on Ctrl+Shift+G, dictionary dialog opens on Ctrl+Shift+D.
        auto *proofPanel = item(window->contentItem(), "proofreadPanel");
        QVERIFY(proofPanel);
        QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(proofPanel->isVisible());
        QTest::keyClick(window, Qt::Key_G, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(!proofPanel->isVisible());

        auto *dictDialog = window->findChild<QObject *>("dictionaryDialog");
        QVERIFY(dictDialog);
        QTest::keyClick(window, Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(dictDialog->property("opened").toBool());
        auto *dictContent = dictDialog->property("contentItem").value<QQuickItem *>();
        QVERIFY(dictContent);
        auto *wordInput = item(dictContent, "dictionaryWordInput");
        auto *addBtn = item(dictContent, "dictionaryAddButton");
        QVERIFY(wordInput && addBtn);
        wordInput->setProperty("text", "VaultTec");
        const QPointF addPt = addBtn->mapToScene(QPointF(addBtn->width() / 2, addBtn->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, addPt.toPoint());
        QTRY_COMPARE(backend.userDictionaryCount(), 1);
        QCOMPARE(backend.userDictionary(), QStringList{"VaultTec"});
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!dictDialog->property("visible").toBool());

        // Settings dialog opens on Ctrl+, shows default 5s autosave, and updates live.
        auto *autoLabel = item(window->contentItem(), "autosaveFooterLabel");
        QVERIFY(autoLabel);
        QCOMPARE(autoLabel->property("text").toString(), QString("AUTO:5S"));
        auto *settings = window->findChild<QObject *>("settingsDialog");
        QVERIFY(settings);
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_VERIFY(settings->property("opened").toBool());
        auto *settingsContent = settings->property("contentItem").value<QQuickItem *>();
        QVERIFY(settingsContent);
        auto *preset10 = item(settingsContent, "autosavePreset_10");
        QVERIFY(preset10);
        const QPointF p10 = preset10->mapToScene(QPointF(preset10->width() / 2, preset10->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, p10.toPoint());
        QTRY_COMPARE(backend.autosaveDelaySeconds(), 10);
        QCOMPARE(autoLabel->property("text").toString(), QString("AUTO:10S"));
        auto *toggleBtn = item(settingsContent, "autosaveToggleButton");
        QVERIFY(toggleBtn);
        const QPointF tp = toggleBtn->mapToScene(QPointF(toggleBtn->width() / 2, toggleBtn->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, tp.toPoint());
        QTRY_VERIFY(!backend.autosaveEnabled());
        QCOMPARE(autoLabel->property("text").toString(), QString("AUTO:OFF"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!settings->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void cursorStaysVisibleWhenClickingLines() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        Backend backend(&theme, nullptr, false, nullptr, proof);
        proof->setParent(&backend);

        const QString docPath = dir.filePath("click_test.md");
        QVERIFY(write(docPath,
            "# Heading One\n\n"
            "Regular paragraph line here.\n"
            "Another line with **bold** and ==highlight== text.\n\n"
            "## Second Heading\n\n"
            "- Item one\n- Item two\n"));
        QVERIFY(backend.openPath(docPath));

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *editor = item(window->contentItem(), "markdownEditor");
        auto *preview = item(window->contentItem(), "previewPaneText");
        QVERIFY(editor && preview);

        auto *cur = item(editor, "pipCursor");
        QVERIFY(cur);
        QVERIFY(editor->hasActiveFocus());
        QVERIFY(cur->isVisible());
        QCOMPARE(cur->opacity(), 1.0);
        QVERIFY(cur->z() > 0.0);
        QVERIFY(cur->width() >= 3.0);

        // Click into preview to steal focus, then click back onto line 3 during blink off-phase.
        const QPoint previewPt = preview->mapToScene(QPointF(40, 40)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, previewPt);
        QTRY_VERIFY(!editor->hasActiveFocus());
        QTRY_VERIFY(!cur->isVisible());

        const QPoint line3Pt = editor->mapToScene(QPointF(80, 62)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, line3Pt);
        QTRY_VERIFY(editor->hasActiveFocus());
        QVERIFY(cur->isVisible());
        QCOMPARE(cur->opacity(), 1.0);

        // Wait until the blink cycle fades the cursor out, then click another line
        // and verify it immediately snaps back to full opacity 1.0 and stays visible.
        QTRY_VERIFY_WITH_TIMEOUT(cur->opacity() < 0.5, 1500);
        const QPoint line4Pt = editor->mapToScene(QPointF(90, 82)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, line4Pt);
        QTRY_COMPARE(cur->opacity(), 1.0);
        QVERIFY(cur->isVisible());
        QVERIFY(editor->hasActiveFocus());

        // Clicking the exact same position during blink-off also resets opacity to 1.0.
        QTRY_VERIFY_WITH_TIMEOUT(cur->opacity() < 0.5, 1500);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, line4Pt);
        QTRY_COMPARE(cur->opacity(), 1.0);
        QVERIFY(cur->isVisible());

        // Open and dismiss right-click menu by clicking outside on a line in the editor.
        const QPoint rcPt = editor->mapToScene(QPointF(60, 80)).toPoint();
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, rcPt);
        auto *menu = window->findChild<QObject *>("markdownIconMenu");
        QTRY_VERIFY(menu->property("opened").toBool());
        const QPoint outsidePt = editor->mapToScene(QPointF(300, 200)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, outsidePt);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY(editor->hasActiveFocus());
        QVERIFY(cur->isVisible());
        QCOMPARE(cur->opacity(), 1.0);

        QCoreApplication::removeTranslator(&translator);
    }

    void scrollSpeedScalesWheelScrollingAndSettings() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        Backend backend(&theme, nullptr, false, nullptr, proof);
        proof->setParent(&backend);

        // Default speed is 1.5x, clamped to 0.5x..5.0x.
        QCOMPARE(backend.scrollSpeed(), 1.5);
        backend.setScrollSpeed(0.1);
        QCOMPARE(backend.scrollSpeed(), 0.5);
        backend.setScrollSpeed(9.0);
        QCOMPARE(backend.scrollSpeed(), 5.0);
        backend.setScrollSpeed(1.5);

        const QString docPath = dir.filePath("long.md");
        QByteArray content;
        for (int i = 1; i <= 120; ++i)
            content += "Line " + QByteArray::number(i) + " of long markdown document.\n";
        QVERIFY(write(docPath, content));
        QVERIFY(backend.openPath(docPath));

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *editorFlick = item(window->contentItem(), "editorFlick");
        QVERIFY(editorFlick);
        const QPointF pt = editorFlick->mapToScene(QPointF(100, 100));
        auto sendWheel = [&](int angleY) {
            QWheelEvent ev(pt, window->mapToGlobal(pt), QPoint(0, 0), QPoint(0, angleY),
                           Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
            QCoreApplication::sendEvent(window, &ev);
            QTest::qWait(40);
        };

        // At 1.5x, one notch (-120) scrolls 96px.
        editorFlick->setProperty("contentY", 0);
        sendWheel(-120);
        const qreal delta15 = editorFlick->property("contentY").toReal();
        QVERIFY2(qAbs(delta15 - 96.0) < 2.0, qPrintable(QString("expected ~96, got %1").arg(delta15)));

        // At 5.0x, one notch (-120) scrolls 320px.
        backend.setScrollSpeed(5.0);
        editorFlick->setProperty("contentY", 0);
        sendWheel(-120);
        const qreal delta50 = editorFlick->property("contentY").toReal();
        QVERIFY2(qAbs(delta50 - 320.0) < 2.0, qPrintable(QString("expected ~320, got %1").arg(delta50)));

        // Presets inside System Config update scroll speed live.
        auto *settings = window->findChild<QObject *>("settingsDialog");
        QVERIFY(settings);
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_VERIFY(settings->property("opened").toBool());
        auto *contentItem = settings->property("contentItem").value<QQuickItem *>();
        auto *preset20 = item(contentItem, "scrollSpeedPreset_2.0");
        QVERIFY(preset20);
        const QPointF p20 = preset20->mapToScene(QPointF(preset20->width() / 2, preset20->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, p20.toPoint());
        QTRY_COMPARE(backend.scrollSpeed(), 2.0);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!settings->property("visible").toBool());

        QCoreApplication::removeTranslator(&translator);
    }

    void accessibilityTargetsAndIconMenuKeyboardNavigationWork() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        Backend backend(&theme, nullptr, false, nullptr, proof);
        proof->setParent(&backend);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // Interactive targets meet >= 24x24px minimum.
        auto *mdBadge = item(window->contentItem(), "mdToolkitButton");
        auto *palBtn = item(window->contentItem(), "paletteButton");
        QVERIFY(mdBadge && mdBadge->width() >= 24.0 && mdBadge->height() >= 24.0);
        QVERIFY(palBtn && palBtn->width() >= 24.0 && palBtn->height() >= 24.0);

        // Open Markdown Icon Menu with Ctrl+Shift+M and navigate strictly by keyboard:
        // H1 (0) -> Right x3 -> Bold (3) -> Return inserts **bold text**.
        backend.newDocument();
        QTRY_COMPARE(backend.text(), QString(""));
        auto *editor = item(window->contentItem(), "markdownEditor");
        QVERIFY(editor);
        editor->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier);
        auto *menu = window->findChild<QObject *>("markdownIconMenu");
        QVERIFY(menu);
        QTRY_VERIFY(menu->property("opened").toBool());
        QCOMPARE(menu->property("focusIndex").toInt(), 0);
        QTest::keyClick(window, Qt::Key_Right);
        QTest::keyClick(window, Qt::Key_Right);
        QTest::keyClick(window, Qt::Key_Right);
        QCOMPARE(menu->property("focusIndex").toInt(), 3);
        QTest::keyClick(window, Qt::Key_Return);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_COMPARE(backend.text(), QString("**bold text**"));

        // Dictionary remove button meets >= 24x24px target size, and inline validation keeps input.
        QVERIFY(backend.addWordToDictionary("VaultTec"));
        QTest::keyClick(window, Qt::Key_D, Qt::ControlModifier | Qt::ShiftModifier);
        auto *dictDialog = window->findChild<QObject *>("dictionaryDialog");
        QTRY_VERIFY(dictDialog->property("opened").toBool());
        auto *dictContent = dictDialog->property("contentItem").value<QQuickItem *>();
        auto *rmBtn = item(dictContent, "dictRemove_VaultTec");
        QVERIFY(rmBtn && rmBtn->width() >= 24.0 && rmBtn->height() >= 24.0);
        auto *wordInput = item(dictContent, "dictionaryWordInput");
        auto *addBtn = item(dictContent, "dictionaryAddButton");
        auto *errLabel = item(dictContent, "dictionaryErrorLabel");
        QVERIFY(wordInput && addBtn && errLabel);
        wordInput->setProperty("text", "two words");
        const QPointF addPt = addBtn->mapToScene(QPointF(addBtn->width() / 2, addBtn->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, addPt.toPoint());
        QTRY_VERIFY(errLabel->isVisible());
        QCOMPARE(wordInput->property("text").toString(), QString("two words"));
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!dictDialog->property("visible").toBool());

        // Window layout properties clamp properly and Preview caps line width.
        backend.setWindowWidth(100);
        QCOMPARE(backend.windowWidth(), 720);
        backend.setWindowHeight(100);
        QCOMPARE(backend.windowHeight(), 460);
        backend.setSplitRatio(0.05);
        QCOMPARE(backend.splitRatio(), 0.25);
        backend.setSplitRatio(0.95);
        QCOMPARE(backend.splitRatio(), 0.75);
        backend.setReducedMotion(true);
        QVERIFY(backend.reducedMotion());

        window->resize(1400, 800);
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        QTRY_COMPARE(backend.viewMode(), 2);
        auto *previewText = item(window->contentItem(), "previewPaneText");
        QVERIFY(previewText);
        QTRY_COMPARE(window->width(), 1400);
        QTRY_VERIFY(previewText->width() < 1000.0);
        QTRY_VERIFY(previewText->x() > 0.0);

        QCoreApplication::removeTranslator(&translator);
    }

    void blankLinesPreserveAndRoundTripThroughPreviewDocument() {
        QTemporaryDir dir;
        const QString imgPath = dir.filePath("Assets/pic.png");
        QVERIFY(QDir(dir.path()).mkpath("Assets"));
        QImage img(48, 32, QImage::Format_RGB32);
        img.fill(Qt::green);
        QVERIFY(img.save(imgPath, "PNG"));

        const PipPalette p = Backend::paletteForId("green", nullptr);
        const QString spacer = QStringLiteral("<p style=\"margin-top:0px; margin-bottom:0px;\">&nbsp;</p>");

        // Standard single blank line between paragraphs produces zero spacer paragraphs.
        const QString singleBlank = QStringLiteral("First\n\nSecond\n");
        const QString singleHtml = MarkdownRenderer::render(singleBlank, p, 14, dir.path());
        QCOMPARE(singleHtml.count(spacer), 0);

        // Two consecutive blank lines -> 1 spacer; three blank lines -> 2 spacers.
        const QString multiBlank = QStringLiteral("First\n\n\nSecond\n\n\n\nThird\n");
        const QString multiHtml = MarkdownRenderer::render(multiBlank, p, 14, dir.path());
        QCOMPARE(multiHtml.count(spacer), 3);

        // Full round-trip of PipMark elements + extra blank lines through QTextDocument.
        const QString richMd = QStringLiteral(
            "# Main Title\n\n"
            "## Sub Section\n\n"
            "Paragraph with **bold**, *italic*, ~~strike~~, ==mark==, `code`, "
            "[link](https://example.com), and ref[^1].\n\n\n"
            "> Quoted text\n\n"
            "- [x] Done\n"
            "- [ ] Todo\n\n"
            "- Bullet A\n"
            "- Bullet B\n\n"
            "1. One\n"
            "2. Two\n\n"
            "```sh\n"
            "echo hi\n"
            "```\n\n"
            "| A | B | C |\n"
            "| :--- | :---: | ---: |\n"
            "| x | y | z |\n\n"
            "---\n\n"
            "![Pic](Assets/pic.png)\n\n"
            "[^1]: Footnote detail");
        const QString html = MarkdownRenderer::render(richMd, p, 14, dir.path(), 400);
        QTextDocument doc;
        doc.setHtml(html);
        const QString roundTripped = MarkdownRenderer::documentToMarkdown(&doc, dir.path(), p);

        QVERIFY2(roundTripped.contains("# Main Title\n\n## Sub Section"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("**bold**"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("*italic*"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("~~strike~~"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("==mark=="), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("`code`"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("[link](https://example.com)"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("[^1]"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("ref[^1].\n\n\n> Quoted text"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("- [x] Done"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("- [ ] Todo\n\n- Bullet A"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("1. One"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("```sh\necho hi\n```"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("| A | B | C |"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("---\n\n![Pic](Assets/pic.png)"), qPrintable(roundTripped));
        QVERIFY2(roundTripped.contains("[^1]: Footnote detail"), qPrintable(roundTripped));
        QVERIFY2(!roundTripped.contains("```\n[^1]:"), qPrintable(roundTripped));
    }

    void imagePasteAndDropSaveToAssetsOnBothViews() {
        QTemporaryDir dir;
        const QString docPath = dir.filePath("note.md");
        QVERIFY(write(docPath, "Hello\n"));

        Backend backend(nullptr, nullptr, false);
        QVERIFY(backend.openPath(docPath));
        QCOMPARE(backend.assetsDirectory(), dir.filePath("Assets"));

        // Import a dropped JPEG file into Assets/.
        const QString srcJpg = dir.filePath("drop-source.jpg");
        QImage photo(120, 80, QImage::Format_RGB32);
        photo.fill(Qt::red);
        QVERIFY(photo.save(srcJpg, "JPG"));

        QVERIFY(backend.isImageFileUrl(QUrl::fromLocalFile(srcJpg).toString()));
        const QVariantMap imported = backend.importImagePathForEditor(QUrl::fromLocalFile(srcJpg).toString());
        QVERIFY(imported.value("ok").toBool());
        const QString mdSnippet = imported.value("markdown").toString();
        QVERIFY2(mdSnippet.startsWith("![drop-source](Assets/"), qPrintable(mdSnippet));
        QVERIFY2(mdSnippet.endsWith(".jpg)"), qPrintable(mdSnippet));
        QVERIFY(QFileInfo::exists(imported.value("absPath").toString()));

        // Paste a raw Wayland-style image/png MIME payload via clipboard.
        QImage clipImg(64, 48, QImage::Format_RGB32);
        clipImg.fill(Qt::cyan);
        QByteArray pngBytes;
        QBuffer buf(&pngBytes);
        buf.open(QIODevice::WriteOnly);
        QVERIFY(clipImg.save(&buf, "PNG"));

        auto *mime = new QMimeData;
        mime->setData("image/png", pngBytes);
        QGuiApplication::clipboard()->setMimeData(mime);

        const QVariantMap pasted = backend.pasteImageFromClipboardForEditor();
        QVERIFY(pasted.value("handled").toBool());
        QVERIFY(pasted.value("ok").toBool());
        QVERIFY(pasted.value("markdown").toString().startsWith("![pasted-image](Assets/"));
        QVERIFY(QFileInfo::exists(pasted.value("absPath").toString()));
    }

    void editablePreviewAndContextMenuPersistAcrossBothViews() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        Backend backend(&theme, nullptr, false, nullptr, proof);
        proof->setParent(&backend);

        const QString docPath = dir.filePath("preview_edit.md");
        QVERIFY(write(docPath, "Hello world\n"));
        QVERIFY(QDir().mkpath(dir.filePath("Assets")));
        QVERIFY(backend.openPath(docPath));
        backend.setAssetsDirectoryOverride(dir.filePath("Assets"));

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *editorDrop = item(window->contentItem(), "editorDropArea");
        auto *previewDrop = item(window->contentItem(), "previewDropArea");
        QVERIFY(editorDrop && previewDrop);

        auto *previewText = item(window->contentItem(), "previewPaneText");
        QVERIFY(previewText);
        QVERIFY(!previewText->property("readOnly").toBool());

        // Right-click inside the Preview pane to open the persistent MarkdownIconMenu.
        const QPoint previewPt = previewText->mapToScene(QPointF(40, 40)).toPoint();
        QTest::mouseClick(window, Qt::RightButton, Qt::NoModifier, previewPt);
        auto *menu = window->findChild<QObject *>("markdownIconMenu");
        QVERIFY(menu);
        QTRY_VERIFY(menu->property("opened").toBool());

        // Click Bold inside the menu opened from Preview and confirm Markdown updates!
        auto *menuContent = menu->property("contentItem").value<QQuickItem *>();
        auto *boldTile = item(menuContent, "mdAction_bold");
        QVERIFY(boldTile);
        const QPoint boldPt = boldTile->mapToScene(QPointF(boldTile->width() / 2, boldTile->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, boldPt);
        QTRY_VERIFY(!menu->property("visible").toBool());
        QTRY_VERIFY2(backend.text().contains("**bold text**"), qPrintable(backend.text()));

        // Paste clipboard image in Preview via Meta+V (Super+V) and verify Assets/ save + Markdown sync.
        QImage superImg(40, 40, QImage::Format_RGB32);
        superImg.fill(Qt::yellow);
        auto *mime = new QMimeData;
        mime->setImageData(superImg);
        QGuiApplication::clipboard()->setMimeData(mime);

        previewText->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_V, Qt::MetaModifier);
        QTRY_VERIFY2(backend.text().contains("![pasted-image]("), qPrintable(backend.text()));

        // Switch to full-screen Preview mode (Ctrl+3) and verify context menu still opens via Ctrl+Shift+M.
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier);
        QTRY_COMPARE(backend.viewMode(), 2);
        previewText->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(menu->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!menu->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void defaultSaveDirectoryDefaultsToPipMark3000AndIsCustomizable() {
        QTemporaryDir dir;
        auto *picker = new FakeFilePicker;
        Backend backend(nullptr, picker, false);
        picker->setParent(&backend);

        // Default is ~/PipMark3000.
        QCOMPARE(backend.defaultSaveDir(), QDir::home().filePath("PipMark3000"));
        QCOMPARE(backend.defaultSaveDirDisplay(), QString("~/PipMark3000"));

        // Tilde expansion & empty reset.
        QCOMPARE(Backend::expandDirectoryPath("~/CustomNotes"), QDir::home().filePath("CustomNotes"));
        QCOMPARE(Backend::expandDirectoryPath("   "), QDir::home().filePath("PipMark3000"));

        // Custom directory via setter and folder picker.
        const QString customDir = dir.filePath("MyVaultNotes");
        backend.setDefaultSaveDir(customDir);
        QCOMPARE(backend.defaultSaveDir(), QDir::cleanPath(customDir));

        backend.newDocument();
        picker->nextSave.clear();
        backend.saveAs();
        QCOMPARE(QFileInfo(picker->lastSuggestedUrl.toLocalFile()).absolutePath(), QDir::cleanPath(customDir));
        QCOMPARE(QFileInfo(picker->lastSuggestedUrl.toLocalFile()).fileName(), backend.fileName());
        QVERIFY(QDir(customDir).exists());

        picker->nextOpen.clear();
        backend.requestOpen();
        QCOMPARE(picker->lastOpenFolder, QDir::cleanPath(customDir));

        const QString pickedDir = dir.filePath("PickedFolder");
        picker->nextFolder = pickedDir;
        backend.requestChooseSaveDir();
        QCOMPARE(backend.defaultSaveDir(), QDir::cleanPath(pickedDir));

        backend.resetDefaultSaveDir();
        QCOMPARE(backend.defaultSaveDir(), QDir::home().filePath("PipMark3000"));

        // Verify System Settings UI exposes input, Browse, and Reset controls.
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        auto *uiPicker = new FakeFilePicker;
        Backend uiBackend(&theme, uiPicker, false, nullptr, proof);
        uiPicker->setParent(&uiBackend);
        proof->setParent(&uiBackend);

        QQmlApplicationEngine engine;
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &uiBackend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *settings = window->findChild<QObject *>("settingsDialog");
        QVERIFY(settings);
        QTest::keyClick(window, Qt::Key_Comma, Qt::ControlModifier);
        QTRY_VERIFY(settings->property("opened").toBool());
        auto *sc = settings->property("contentItem").value<QQuickItem *>();
        auto *dirInput = item(sc, "defaultSaveDirInput");
        auto *browseBtn = item(sc, "browseSaveDirButton");
        auto *resetBtn = item(sc, "resetSaveDirButton");
        QVERIFY(dirInput && browseBtn && resetBtn);
        QCOMPARE(dirInput->property("text").toString(), QString("~/PipMark3000"));
        QVERIFY(browseBtn->height() >= 24.0 && resetBtn->height() >= 24.0);

        // File path instead of folder fails validation cleanly and shows inline error.
        const QString notADir = dir.filePath("existing_file.txt");
        QVERIFY(write(notADir, "nope"));
        const QVariantMap badRes = backend.validateAndSetDefaultSaveDir(notADir);
        QVERIFY(!badRes.value("ok").toBool());
        QVERIFY(badRes.value("error").toString().contains("file, not a folder"));

        // Editing path & resetting updates backend and UI cleanly.
        dirInput->setProperty("text", notADir);
        QMetaObject::invokeMethod(settings, "applyDefaultSaveDirText");
        auto *dirErr = item(sc, "defaultSaveDirErrorLabel");
        QVERIFY(dirErr);
        QTRY_VERIFY(dirErr->isVisible());
        QCOMPARE(dirInput->property("text").toString(), notADir);

        dirInput->setProperty("text", customDir);
        QMetaObject::invokeMethod(settings, "applyDefaultSaveDirText");
        QCOMPARE(uiBackend.defaultSaveDir(), QDir::cleanPath(customDir));
        QTRY_VERIFY(!dirErr->isVisible());

        const QPoint resetPt = resetBtn->mapToScene(QPointF(resetBtn->width() / 2, resetBtn->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, resetPt);
        QTRY_COMPARE(uiBackend.defaultSaveDir(), QDir::home().filePath("PipMark3000"));
        QCOMPARE(dirInput->property("text").toString(), QString("~/PipMark3000"));

        QCoreApplication::removeTranslator(&translator);
    }

    void folderManagerTreeAndGitPullPushWork() {
        // Test status parser directly.
        const auto parsed = FolderManager::parseGitStatusOutput(
            "## main...origin/main [ahead 2, behind 1]\n"
            " M entries/2026/note.md\n"
            "?? entries/2026/Assets/pic.png\n");
        QCOMPARE(parsed.branch, QString("main"));
        QVERIFY(parsed.hasUpstream);
        QCOMPARE(parsed.ahead, 2);
        QCOMPARE(parsed.behind, 1);
        QCOMPARE(parsed.dirtyCount, 2);

        const auto fresh = FolderManager::parseGitStatusOutput("## No commits yet on main\n?? README.md\n");
        QCOMPARE(fresh.branch, QString("main"));
        QVERIFY(!fresh.hasUpstream);
        QCOMPARE(fresh.dirtyCount, 1);

        // Mirror ~/Journals structure: non-git container with nested git repo + .obsidian hidden folder.
        QTemporaryDir dir;
        const QString root = dir.filePath("Journals");
        QVERIFY(QDir().mkpath(root + "/.obsidian"));
        QVERIFY(write(root + "/.obsidian/app.json", "{}"));
        QVERIFY(write(root + "/shot.png", "png"));

        const QString bareRemote = dir.filePath("remote.git");
        QVERIFY(QProcess::execute("git", {"init", "--bare", "-b", "main", bareRemote}) == 0);

        const QString nestedRepo = root + "/private-journal-2027";
        QVERIFY(QProcess::execute("git", {"clone", bareRemote, nestedRepo}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", nestedRepo, "config", "user.email", "test@vault.local"}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", nestedRepo, "config", "user.name", "Vault Tester"}) == 0);
        QVERIFY(QDir().mkpath(nestedRepo + "/entries/2026/12"));
        QVERIFY(write(nestedRepo + "/README.md", "# Journal\n"));
        QVERIFY(write(nestedRepo + "/entries/2026/12/entry.md", "Day 1\n"));
        QVERIFY(QProcess::execute("git", {"-C", nestedRepo, "add", "-A"}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", nestedRepo, "commit", "-m", "init"}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", nestedRepo, "push", "-u", "origin", "main"}) == 0);

        FolderManager fm;
        QVERIFY(fm.openFolder(root));
        QCOMPARE(fm.rootName(), QString("Journals"));
        QVERIFY(fm.hasGitRepo());
        QCOMPARE(fm.gitRepoName(), QString("private-journal-2027"));
        QTRY_COMPARE_WITH_TIMEOUT(fm.gitBranch(), QString("main"), 5000);
        QCOMPARE(fm.gitDirtyCount(), 0);

        // Hidden .obsidian and .git must not appear; nested repo must be flagged isGitRepo.
        bool sawHidden = false;
        bool sawNestedGit = false;
        bool sawReadme = false;
        for (const QVariant &v : fm.entries()) {
            const QVariantMap m = v.toMap();
            const QString name = m.value("name").toString();
            if (name.startsWith('.'))
                sawHidden = true;
            if (name == "private-journal-2027" && m.value("isGitRepo").toBool())
                sawNestedGit = true;
            if (name == "README.md")
                sawReadme = true;
        }
        QVERIFY(!sawHidden);
        QVERIFY(sawNestedGit);
        QVERIFY(sawReadme);

        // Modify a file, commit & push via async FolderManager API, then pull from a second clone.
        QVERIFY(write(nestedRepo + "/README.md", "# Journal Updated\n"));
        fm.refreshGitStatus();
        QTRY_COMPARE_WITH_TIMEOUT(fm.gitDirtyCount(), 1, 5000);
        fm.gitCommitAndPush("Update journal README");
        QTRY_VERIFY_WITH_TIMEOUT(!fm.gitBusy() && fm.gitDirtyCount() == 0 && fm.gitAhead() == 0, 10000);
        QVERIFY(!fm.gitStatusIsError());

        // Create a remote commit from a second clone, then pull via FolderManager::gitPull().
        const QString peer = dir.filePath("peer");
        QVERIFY(QProcess::execute("git", {"clone", bareRemote, peer}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", peer, "config", "user.email", "peer@vault.local"}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", peer, "config", "user.name", "Peer"}) == 0);
        QVERIFY(write(peer + "/REMOTE.md", "From peer\n"));
        QVERIFY(QProcess::execute("git", {"-C", peer, "add", "-A"}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", peer, "commit", "-m", "remote change"}) == 0);
        QVERIFY(QProcess::execute("git", {"-C", peer, "push", "origin", "main"}) == 0);

        fm.gitPull();
        QTRY_VERIFY_WITH_TIMEOUT(!fm.gitBusy() && QFileInfo::exists(nestedRepo + "/REMOTE.md"), 10000);
        QVERIFY(!fm.gitStatusIsError());
    }

    void leftNavCollapseAndTreeOpenWorkInQml() {
        QTemporaryDir dir;
        const QString root = dir.filePath("Vault");
        QVERIFY(QDir().mkpath(root + "/sub"));
        const QString readme = root + "/README.md";
        QVERIFY(write(readme, "# Hello Vault\n"));
        QVERIFY(QProcess::execute("git", {"init", "-b", "main", root}) == 0);

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        auto *picker = new FakeFilePicker;
        Backend backend(&theme, picker, false, nullptr, proof);
        picker->setParent(&backend);
        proof->setParent(&backend);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *navPanel = item(window->contentItem(), "folderNavPanel");
        QVERIFY(navPanel);
        QVERIFY(!navPanel->isVisible());

        // Opening a folder expands left nav and displays the Git card.
        QVERIFY(backend.openFolderPath(root));
        QTRY_VERIFY(navPanel->isVisible());
        auto *gitCard = item(navPanel, "navGitCard");
        QVERIFY(gitCard);
        QTRY_VERIFY(gitCard->isVisible());

        // Clicking README.md row loads the file in the editor.
        QQuickItem *readmeRow = nullptr;
        QTRY_VERIFY((readmeRow = item(navPanel, "treeRow_README.md")) != nullptr);
        const QPoint rowPt = readmeRow->mapToScene(QPointF(readmeRow->width() / 2, readmeRow->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, rowPt);
        QTRY_COMPARE(backend.filePath(), QFileInfo(readme).absoluteFilePath());
        QTRY_VERIFY(backend.text().contains("# Hello Vault"));

        // Collapse via button and re-open via Ctrl+Shift+E shortcut.
        auto *collapseBtn = item(navPanel, "navCollapseButton");
        QVERIFY(collapseBtn && collapseBtn->width() >= 24.0 && collapseBtn->height() >= 24.0);
        const QPoint cPt = collapseBtn->mapToScene(QPointF(collapseBtn->width() / 2, collapseBtn->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, cPt);
        QTRY_VERIFY(!navPanel->isVisible());

        QTest::keyClick(window, Qt::Key_E, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(navPanel->isVisible());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void gitRepoAssetsDirectoryAndRelativeMarkdownPathWork() {
        QTemporaryDir dir;
        const QString repo = dir.filePath("journal-repo");
        const QString entryDir = repo + "/entries/2026/12";
        QVERIFY(QDir().mkpath(repo + "/assets"));
        QVERIFY(QDir().mkpath(entryDir));
        QVERIFY(QProcess::execute("git", {"init", "-b", "main", repo}) == 0);

        const QString entryPath = entryDir + "/2026-12-31-0830.md";
        QVERIFY(write(entryPath, "# Entry\n"));

        const QString srcPng = dir.filePath("photo.png");
        QImage img(64, 48, QImage::Format_RGB32);
        img.fill(Qt::green);
        QVERIFY(img.save(srcPng, "PNG"));

        Backend backend(nullptr, nullptr, false);
        QVERIFY(backend.openPath(entryPath));

        // Must resolve to <repo>/assets/2026/12 instead of flat <repo>/assets or <entryDir>/Assets.
        QCOMPARE(backend.baseAssetsDirectory(), QDir::cleanPath(repo + "/assets"));
        QCOMPARE(backend.assetsDirectory(), QDir::cleanPath(repo + "/assets/2026/12"));
        QVERIFY(backend.assetsDirectoryExists());

        const QVariantMap res = backend.importImagePathForEditor(QUrl::fromLocalFile(srcPng).toString());
        QVERIFY(res.value("ok").toBool());
        const QString absPath = res.value("absPath").toString();
        const QString mdPath = res.value("markdownPath").toString();
        QVERIFY2(absPath.endsWith("/assets/2026/12/2026-12-31-0830-1.png"), qPrintable(absPath));
        QVERIFY(!QFileInfo::exists(entryDir + "/Assets"));
        QCOMPARE(mdPath, QString("../../../assets/2026/12/2026-12-31-0830-1.png"));
        QVERIFY(backend.statusMessage().contains("to assets/2026/12"));

        // Second image for the same entry increments sequence number cleanly (-2).
        const QVariantMap res2 = backend.importImagePathForEditor(QUrl::fromLocalFile(srcPng).toString());
        QVERIFY(res2.value("ok").toBool());
        QCOMPARE(res2.value("markdownPath").toString(), QString("../../../assets/2026/12/2026-12-31-0830-2.png"));

        // Verify MarkdownRenderer renders and round-trips the repo-relative path cleanly.
        const PipPalette p = Backend::paletteForId("green", nullptr);
        const QString md = QStringLiteral("![photo](%1)").arg(mdPath);
        const QString html = MarkdownRenderer::render(md, p, 14, entryDir, 400);
        QVERIFY(html.contains("<img src=\"file://"));

        QTextDocument doc;
        doc.setHtml(html);
        const QString rt = MarkdownRenderer::documentToMarkdown(&doc, entryDir, p);
        QCOMPARE(rt, md);

        // If a git repo has uppercase Assets/ instead of assets/, reuse it with YYYY/MM.
        const QString upperRepo = dir.filePath("upper-repo");
        QVERIFY(QDir().mkpath(upperRepo + "/Assets"));
        QVERIFY(QDir().mkpath(upperRepo + "/entries/2027/01"));
        QVERIFY(QProcess::execute("git", {"init", "-b", "main", upperRepo}) == 0);
        const QString upperNote = upperRepo + "/entries/2027/01/2027-01-01-0815.md";
        QVERIFY(write(upperNote, "# Note\n"));
        QVERIFY(backend.openPath(upperNote));
        QCOMPARE(backend.baseAssetsDirectory(), QDir::cleanPath(upperRepo + "/Assets"));
        QCOMPARE(backend.assetsDirectory(), QDir::cleanPath(upperRepo + "/Assets/2027/01"));
    }

    void missingAssetsDirPromptsUserAndSavesToChosenLocation() {
        QTemporaryDir dir;
        const QString repo = dir.filePath("no-assets-repo");
        const QString entryDir = repo + "/entries/2026";
        QVERIFY(QDir().mkpath(entryDir));
        QVERIFY(QProcess::execute("git", {"init", "-b", "main", repo}) == 0);
        const QString entryPath = entryDir + "/note.md";
        QVERIFY(write(entryPath, "Hello\n"));

        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        auto *picker = new FakeFilePicker;
        Backend backend(&theme, picker, false, nullptr, proof);
        picker->setParent(&backend);
        proof->setParent(&backend);
        QVERIFY(backend.openPath(entryPath));

        // No base assets folder exists yet.
        QCOMPARE(backend.baseAssetsDirectory(), QDir::cleanPath(repo + "/assets"));
        QVERIFY(!backend.assetsDirectoryExists());

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // Paste clipboard image -> prompt dialog opens instead of silently creating folder.
        QImage clipImg(40, 30, QImage::Format_RGB32);
        clipImg.fill(Qt::magenta);
        auto *mime = new QMimeData;
        mime->setImageData(clipImg);
        QGuiApplication::clipboard()->setMimeData(mime);

        auto *editor = item(window->contentItem(), "markdownEditor");
        QVERIFY(editor);
        editor->forceActiveFocus();
        QTest::keyClick(window, Qt::Key_V, Qt::ControlModifier);

        auto *dlg = window->findChild<QObject *>("assetsDirDialog");
        QVERIFY(dlg);
        QTRY_VERIFY(dlg->property("opened").toBool());
        QVERIFY(!QDir(repo + "/assets").exists());

        // Choose a custom assets folder and click CREATE & SAVE.
        auto *dc = dlg->property("contentItem").value<QQuickItem *>();
        auto *pathInput = item(dc, "assetsDirInput");
        auto *createBtn = item(dc, "createAssetsDirButton");
        QVERIFY(pathInput && createBtn);
        const QString customAssets = repo + "/media/assets";
        pathInput->setProperty("text", customAssets);
        const QPoint createPt = createBtn->mapToScene(QPointF(createBtn->width() / 2, createBtn->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, createPt);

        QTRY_VERIFY(!dlg->property("visible").toBool());
        QVERIFY(QDir(customAssets).exists());
        QTRY_VERIFY2(backend.text().contains("../../media/assets/"), qPrintable(backend.text()));

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void createNewJournalEntryUsesEntriesYearMonthAndHyphenTimestamp() {
        const QDateTime fixed(QDate(2026, 12, 31), QTime(10, 56, 42));
        QCOMPARE(Backend::journalEntryFileName(fixed), QString("2026-12-31-105642.md"));
        QCOMPARE(Backend::journalEntryDirectory("/tmp/j", fixed), QString("/tmp/j/entries/2026/12"));

        QTemporaryDir dir;
        const QString root = dir.filePath("Journals");
        const QString repo = root + "/private-journal-2027";
        QVERIFY(QDir().mkpath(repo));
        QVERIFY(QProcess::execute("git", {"init", "-b", "main", repo}) == 0);

        Backend backend(nullptr, nullptr, false);
        QVERIFY(backend.openFolderPath(root));
        QVERIFY(backend.createNewJournalEntry());

        const QString created = backend.filePath();
        const QString expectedPrefix = QDir::cleanPath(
            repo + "/entries/" + QDateTime::currentDateTime().toString("yyyy/MM/"));
        QVERIFY2(created.startsWith(expectedPrefix), qPrintable(created));
        static const QRegularExpression nameRe("^\\d{4}-\\d{2}-\\d{2}-\\d{6}(-\\d+)?\\.md$");
        QVERIFY2(nameRe.match(QFileInfo(created).fileName()).hasMatch(), qPrintable(created));
        QVERIFY(QFileInfo::exists(created));
        QVERIFY(backend.statusMessage().contains("Created journal entry:"));

        // Verify button exists in both Left Nav and Top Bar inside QML.
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        auto *picker = new FakeFilePicker;
        Backend uiBackend(&theme, picker, false, nullptr, proof);
        picker->setParent(&uiBackend);
        proof->setParent(&uiBackend);
        QVERIFY(uiBackend.openFolderPath(root));

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &uiBackend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *topBtn = item(window->contentItem(), "newJournalButton");
        auto *navBtn = item(window->contentItem(), "navNewEntryButton");
        QVERIFY(topBtn && topBtn->height() >= 24.0);
        QVERIFY(navBtn && navBtn->height() >= 24.0);

        const QPoint pt = navBtn->mapToScene(QPointF(navBtn->width() / 2, navBtn->height() / 2)).toPoint();
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, pt);
        QTRY_VERIFY2(nameRe.match(QFileInfo(uiBackend.filePath()).fileName()).hasMatch(),
                     qPrintable(uiBackend.filePath()));
        QVERIFY(uiBackend.filePath().contains("/private-journal-2027/entries/"));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void journalServiceMoonWeatherLocationAndFrontMatterWork() {
        // Astronomical moon phase check: reference new moon -> New moon (0%), +14.765d -> Full moon (~100%).
        const QDateTime newMoon(QDate(2000, 1, 6), QTime(18, 14, 0), QTimeZone::utc());
        const auto nm = JournalService::calculateMoonPhase(newMoon);
        QCOMPARE(nm.phase, QString("New moon"));
        QVERIFY(nm.illuminationPct <= 2);

        const auto fm = JournalService::calculateMoonPhase(newMoon.addSecs(static_cast<qint64>(14.765 * 86400)));
        QCOMPARE(fm.phase, QString("Full moon"));
        QVERIFY(fm.illuminationPct >= 98);

        // Dec 31, 2026 ~11:00 MST (18:00 UTC) should be Last quarter ~48-55%.
        const QDateTime dec31(QDate(2026, 12, 31), QTime(18, 0, 0), QTimeZone::utc());
        const auto lq = JournalService::calculateMoonPhase(dec31);
        QCOMPARE(lq.phase, QString("Last quarter"));
        QVERIFY(lq.illuminationPct >= 40 && lq.illuminationPct <= 60);

        // Open-Meteo response parsing.
        const QByteArray wxJson = R"({
            "current": {
                "temperature_2m": 46.3,
                "apparent_temperature": 37.9,
                "relative_humidity_2m": 64,
                "weather_code": 3,
                "wind_speed_10m": 11.9,
                "wind_direction_10m": 292
            }
        })";
        const QVariantMap wx = JournalService::parseOpenMeteoCurrent(wxJson);
        QCOMPARE(wx.value("temperature_f").toDouble(), 46.3);
        QCOMPARE(wx.value("feels_like_f").toDouble(), 37.9);
        QCOMPARE(wx.value("conditions").toString(), QString("Overcast"));
        QCOMPARE(wx.value("wmo_code").toInt(), 3);
        QCOMPARE(wx.value("humidity_pct").toInt(), 64);
        QCOMPARE(wx.value("wind_mph").toDouble(), 11.9);
        QCOMPARE(wx.value("wind_direction_deg").toInt(), 292);
        QCOMPARE(wx.value("weather_provider").toString(), QString("open-meteo"));

        // Nominatim search parsing.
        const QByteArray nomJson = R"([{
            "name": "Best Western",
            "display_name": "Best Western, Sheridan, WY, USA",
            "lat": "44.7972",
            "lon": "-106.9562",
            "address": {"city": "Sheridan", "state": "Wyoming", "country": "United States", "postcode": "82801"}
        }])";
        const QVariantMap loc = JournalService::parseNominatimSearch(nomJson, "Best Western Sheridan");
        QCOMPARE(loc.value("name").toString(), QString("Best Western"));
        QCOMPARE(loc.value("city").toString(), QString("Sheridan"));
        QCOMPARE(loc.value("postcode").toString(), QString("82801"));
        QCOMPARE(loc.value("location_source").toString(), QString("named"));

        // Saved places.json matching.
        const QByteArray placesJson = R"({
            "home": {
                "name": "Home",
                "aliases": ["home", "at home"],
                "address": "100 Main St, Sample, MT 59001, United States",
                "city": "Sample",
                "region": "Montana",
                "country": "United States",
                "postcode": "59001",
                "latitude": 46.27,
                "longitude": -106.67
            }
        })";
        QTemporaryDir dir;
        QVERIFY(write(dir.filePath("places.json"), placesJson));
        JournalService js;
        js.loadPlacesForRepo(dir.path());
        QCOMPARE(js.savedPlaces().size(), 1);
        QVERIFY(js.selectSavedPlace("at home"));
        QCOMPARE(js.currentLocation().value("name").toString(), QString("Home"));
        QCOMPARE(js.currentLocation().value("location_source").toString(), QString("saved"));

        // YAML frontmatter build, upsert, preserve media, and Preview telemetry card rendering.
        const QString raw =
            "---\n"
            "id: 2026-12-31-1100\n"
            "created: 2026-12-31T11:00:00-07:00\n"
            "timezone: America/Denver\n"
            "tags:\n"
            "  - pilot\n"
            "media:\n"
            "  - url: https://example.com/clip.mp4\n"
            "    type: video\n"
            "entry_source: app\n"
            "---\n\n"
            "Body paragraph stays intact.\n";
        const QString updated = JournalService::upsertFrontMatter(raw, {
            {"title", "Telemetry test"},
            {"location", js.currentLocation()},
            {"weather", wx},
            {"moon", JournalService::moonInfoToMap(lq)},
        });
        QVERIFY(updated.contains("title: Telemetry test"));
        QVERIFY(updated.contains("postcode: \"59001\""));
        QVERIFY(updated.contains("weather_provider: open-meteo"));
        QVERIFY(updated.contains("phase: Last quarter"));
        QVERIFY(updated.contains("https://example.com/clip.mp4"));
        QVERIFY(updated.contains("Body paragraph stays intact."));

        const PipPalette p = Backend::paletteForId("green", nullptr);
        const QString html = MarkdownRenderer::render(updated, p, 14);
        QVERIFY(html.contains("[ ENTRY // 2026-12-31-1100"));
        QVERIFY(html.contains("LOC:"));
        QVERIFY(html.contains("WX:"));
        QVERIFY(html.contains("MOON:"));
        QVERIFY(html.contains("Last quarter"));

        // Round-trip Preview body leaves out the telemetry card cleanly.
        QTextDocument doc;
        doc.setHtml(html);
        const QString bodyRt = MarkdownRenderer::documentToMarkdown(&doc, {}, p);
        QVERIFY(!bodyRt.contains("[ ENTRY //"));
        QVERIFY(bodyRt.contains("Body paragraph stays intact."));

        // Offscreen UI check: Ctrl+Shift+W opens journal metadata dialog cleanly with zero warnings.
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        auto *proof = new Proofreader(dir.filePath("dict.txt"));
        auto *picker = new FakeFilePicker;
        Backend backend(&theme, picker, false, nullptr, proof);
        picker->setParent(&backend);
        proof->setParent(&backend);
        backend.updateTextFromEditor(updated);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        QTest::keyClick(window, Qt::Key_W, Qt::ControlModifier | Qt::ShiftModifier);
        auto *dlg = window->findChild<QObject *>("journalMetaDialog");
        QVERIFY(dlg);
        QTRY_VERIFY(dlg->property("opened").toBool());
        auto *dc = dlg->property("contentItem").value<QQuickItem *>();
        QVERIFY(item(dc, "metaFetchWeatherButton") != nullptr);
        QVERIFY(item(dc, "metaApplyButton") != nullptr);
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!dlg->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(PipMarkTests)
#include "pipmark_tests.moc"
