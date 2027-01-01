#pragma once

#include <QDateTime>
#include <QImage>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>

#include "markdownrenderer.h"

class FilePicker;
class FolderManager;
class MarkdownHighlighter;
class Proofreader;
class Theme;
class UpdateManager;

// Owns document state, atomic file I/O, Pip-Boy phosphor palettes, markdown
// rendering/highlighting, and smart formatting mutations.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY textChanged)
    Q_PROPERTY(QString renderedHtml READ renderedHtml NOTIFY renderedHtmlChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY fileChanged)
    Q_PROPERTY(QString fileName READ fileName NOTIFY fileChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY modifiedChanged)
    Q_PROPERTY(int wordCount READ wordCount NOTIFY statsChanged)
    Q_PROPERTY(int charCount READ charCount NOTIFY statsChanged)
    Q_PROPERTY(int lineCount READ lineCount NOTIFY statsChanged)
    Q_PROPERTY(int cursorLine READ cursorLine WRITE setCursorLine NOTIFY cursorChanged)
    Q_PROPERTY(int cursorColumn READ cursorColumn WRITE setCursorColumn NOTIFY cursorChanged)
    Q_PROPERTY(int viewMode READ viewMode WRITE setViewMode NOTIFY viewModeChanged)
    Q_PROPERTY(QString paletteId READ paletteId WRITE setPaletteId NOTIFY paletteChanged)
    Q_PROPERTY(QString paletteLabel READ paletteLabel NOTIFY paletteChanged)
    Q_PROPERTY(QVariantMap palette READ paletteMap NOTIFY paletteChanged)
    Q_PROPERTY(bool scanlinesEnabled READ scanlinesEnabled WRITE setScanlinesEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool scrollSyncEnabled READ scrollSyncEnabled WRITE setScrollSyncEnabled NOTIFY settingsChanged)
    Q_PROPERTY(double scrollSpeed READ scrollSpeed WRITE setScrollSpeed NOTIFY settingsChanged)
    Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY settingsChanged)
    Q_PROPERTY(bool loadDemoOnStartup READ loadDemoOnStartup WRITE setLoadDemoOnStartup NOTIFY settingsChanged)
    Q_PROPERTY(int windowWidth READ windowWidth WRITE setWindowWidth NOTIFY settingsChanged)
    Q_PROPERTY(int windowHeight READ windowHeight WRITE setWindowHeight NOTIFY settingsChanged)
    Q_PROPERTY(double splitRatio READ splitRatio WRITE setSplitRatio NOTIFY settingsChanged)
    Q_PROPERTY(int fontSize READ fontSize WRITE setFontSize NOTIFY settingsChanged)
    Q_PROPERTY(bool autosaveEnabled READ autosaveEnabled WRITE setAutosaveEnabled NOTIFY settingsChanged)
    Q_PROPERTY(int autosaveDelaySeconds READ autosaveDelaySeconds WRITE setAutosaveDelaySeconds NOTIFY settingsChanged)
    Q_PROPERTY(QString defaultSaveDir READ defaultSaveDir WRITE setDefaultSaveDir NOTIFY settingsChanged)
    Q_PROPERTY(QString defaultSaveDirDisplay READ defaultSaveDirDisplay NOTIFY settingsChanged)
    Q_PROPERTY(QObject *folderManager READ folderManagerObject CONSTANT)
    Q_PROPERTY(QObject *updateManager READ updateManagerObject CONSTANT)
    Q_PROPERTY(bool autoUpdateCheckEnabled READ autoUpdateCheckEnabled WRITE setAutoUpdateCheckEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool leftNavVisible READ leftNavVisible WRITE setLeftNavVisible NOTIFY leftNavChanged)
    Q_PROPERTY(int leftNavWidth READ leftNavWidth WRITE setLeftNavWidth NOTIFY leftNavChanged)
    Q_PROPERTY(int previewWidth READ previewWidth WRITE setPreviewWidth NOTIFY settingsChanged)
    Q_PROPERTY(bool spellCheckEnabled READ spellCheckEnabled WRITE setSpellCheckEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool grammarCheckEnabled READ grammarCheckEnabled WRITE setGrammarCheckEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool hunspellAvailable READ hunspellAvailable CONSTANT)
    Q_PROPERTY(QString dictionaryError READ dictionaryError CONSTANT)
    Q_PROPERTY(QVariantList proofIssues READ proofIssues NOTIFY proofChanged)
    Q_PROPERTY(int proofIssueCount READ proofIssueCount NOTIFY proofChanged)
    Q_PROPERTY(int spellingIssueCount READ spellingIssueCount NOTIFY proofChanged)
    Q_PROPERTY(int grammarIssueCount READ grammarIssueCount NOTIFY proofChanged)
    Q_PROPERTY(bool proofChecking READ proofChecking NOTIFY proofChanged)
    Q_PROPERTY(QStringList userDictionary READ userDictionary NOTIFY dictionaryChanged)
    Q_PROPERTY(int userDictionaryCount READ userDictionaryCount NOTIFY dictionaryChanged)
    Q_PROPERTY(QString userDictionaryPath READ userDictionaryPath CONSTANT)
    Q_PROPERTY(QString statusMessage READ statusMessage NOTIFY statusChanged)
    Q_PROPERTY(bool statusIsError READ statusIsError NOTIFY statusChanged)
    Q_PROPERTY(int matchCount READ matchCount NOTIFY findChanged)
    Q_PROPERTY(int currentMatchIndex READ currentMatchIndex NOTIFY findChanged)
    Q_PROPERTY(QString version READ version CONSTANT)

public:
    enum ViewMode {
        EditOnly = 0,
        SplitView = 1,
        PreviewOnly = 2
    };
    Q_ENUM(ViewMode)

    explicit Backend(Theme *theme = nullptr, FilePicker *filePicker = nullptr,
                     bool persistSettings = true, QObject *parent = nullptr,
                     Proofreader *proofreader = nullptr);
    ~Backend() override;

    QString text() const { return m_text; }
    QString renderedHtml() const { return m_renderedHtml; }
    QString filePath() const { return m_filePath; }
    QString fileName() const;
    bool modified() const { return m_text != m_savedText; }
    int wordCount() const { return m_wordCount; }
    int charCount() const { return m_charCount; }
    int lineCount() const { return m_lineCount; }
    int cursorLine() const { return m_cursorLine; }
    int cursorColumn() const { return m_cursorColumn; }
    int viewMode() const { return m_viewMode; }
    QString paletteId() const { return m_palette.id; }
    QString paletteLabel() const { return m_palette.label; }
    QVariantMap paletteMap() const;
    bool scanlinesEnabled() const { return m_scanlinesEnabled; }
    bool scrollSyncEnabled() const { return m_scrollSyncEnabled; }
    double scrollSpeed() const { return m_scrollSpeed; }
    bool reducedMotion() const { return m_reducedMotion; }
    bool loadDemoOnStartup() const { return m_loadDemoOnStartup; }
    int windowWidth() const { return m_windowWidth; }
    int windowHeight() const { return m_windowHeight; }
    double splitRatio() const { return m_splitRatio; }
    int fontSize() const { return m_fontSize; }
    bool autosaveEnabled() const { return m_autosaveEnabled; }
    int autosaveDelaySeconds() const { return m_autosaveDelaySeconds; }
    QString defaultSaveDir() const { return m_defaultSaveDir; }
    QString defaultSaveDirDisplay() const;
    FolderManager *folderManager() const { return m_folderManager; }
    QObject *folderManagerObject() const;
    UpdateManager *updateManager() const { return m_updateManager; }
    QObject *updateManagerObject() const;
    bool autoUpdateCheckEnabled() const { return m_autoUpdateCheckEnabled; }
    bool leftNavVisible() const { return m_leftNavVisible; }
    int leftNavWidth() const { return m_leftNavWidth; }
    int previewWidth() const { return m_previewWidth; }
    bool spellCheckEnabled() const { return m_spellCheckEnabled; }
    bool grammarCheckEnabled() const { return m_grammarCheckEnabled; }
    bool hunspellAvailable() const;
    QString dictionaryError() const;
    QVariantList proofIssues() const;
    int proofIssueCount() const;
    int spellingIssueCount() const;
    int grammarIssueCount() const;
    bool proofChecking() const;
    QStringList userDictionary() const;
    int userDictionaryCount() const;
    QString userDictionaryPath() const;
    bool isAutosavePending() const { return m_autosaveTimer.isActive(); }
    QString statusMessage() const { return m_statusMessage; }
    bool statusIsError() const { return m_statusIsError; }
    int matchCount() const { return m_matches.size(); }
    int currentMatchIndex() const { return m_currentMatchIndex; }
    QString version() const { return QStringLiteral("0.1.0"); }

    PipPalette activePalette() const { return m_palette; }

    void setCursorLine(int line);
    void setCursorColumn(int column);
    void setViewMode(int mode);
    void setPaletteId(const QString &id);
    void setScanlinesEnabled(bool enabled);
    void setScrollSyncEnabled(bool enabled);
    void setScrollSpeed(double multiplier);
    void setReducedMotion(bool enabled);
    void setLoadDemoOnStartup(bool enabled);
    void setWindowWidth(int width);
    void setWindowHeight(int height);
    void setSplitRatio(double ratio);
    void setFontSize(int size);
    void setAutosaveEnabled(bool enabled);
    void setAutosaveDelaySeconds(int seconds);
    void setDefaultSaveDir(const QString &path);
    Q_INVOKABLE QVariantMap validateAndSetDefaultSaveDir(const QString &path);
    Q_INVOKABLE void requestChooseSaveDir();
    Q_INVOKABLE void resetDefaultSaveDir();
    void setLeftNavVisible(bool visible);
    void setLeftNavWidth(int width);
    void setAutoUpdateCheckEnabled(bool enabled);
    Q_INVOKABLE void requestOpenFolder();
    Q_INVOKABLE bool openFolderPath(const QString &path);
    Q_INVOKABLE bool isTextFilePath(const QString &path) const;
    Q_INVOKABLE void notifyStatus(const QString &message, bool isError = false);
    void setPreviewWidth(int width);
    void setSpellCheckEnabled(bool enabled);
    void setGrammarCheckEnabled(bool enabled);

    // Proofreading & custom user dictionary actions.
    Q_INVOKABLE QVariantMap proofIssueAt(int pos) const;
    Q_INVOKABLE bool addWordToDictionary(const QString &word);
    Q_INVOKABLE bool removeWordFromDictionary(const QString &word);
    Q_INVOKABLE void ignoreWordForSession(const QString &word);
    Q_INVOKABLE void checkProofreadingNow();

    // Pauses/resumes pending autosave while a confirmation dialog is open so
    // automatic writes never race against the user's choice.
    Q_INVOKABLE void setAutosavePaused(bool paused);

    // Invoked by QML to keep the backend text synchronized with raw TextEdit text
    // without losing non-breaking spaces or mangling line separators.
    Q_INVOKABLE void updateTextFromEditor(const QString &rawText);
    // Syncs edits made directly in the RichText Preview pane back to Markdown
    // without resetting the Preview document or cursor position.
    Q_INVOKABLE bool updateTextFromPreviewDocument(QObject *quickTextDocument);
    // Applies a MarkdownIconMenu formatting action directly inside the Preview
    // RichText document and syncs the resulting Markdown back to the editor.
    Q_INVOKABLE bool applyRichTextFormat(QObject *quickTextDocument, int selStart, int selEnd,
                                         const QString &action);
    // Clipboard image & drag-and-drop image helpers shared by both Edit and Preview views.
    Q_INVOKABLE bool isImageFileUrl(const QString &pathOrUrl) const;
    Q_INVOKABLE QVariantMap pasteImageFromClipboardForEditor();
    Q_INVOKABLE bool pasteIntoRichDocument(QObject *quickTextDocument, int cursorPosition,
                                           int maxImageWidth = 520);
    Q_INVOKABLE QVariantMap importImagePathForEditor(const QString &pathOrUrl);
    Q_INVOKABLE bool attachImageIntoRichDocument(QObject *quickTextDocument, const QString &pathOrUrl,
                                                 int cursorPosition, int maxImageWidth = 520);
    Q_INVOKABLE QString baseAssetsDirectory() const;
    Q_INVOKABLE QString assetsDirectory() const;
    Q_INVOKABLE bool assetsDirectoryExists() const;
    Q_INVOKABLE bool clipboardHasImage() const;
    Q_INVOKABLE QVariantMap createAssetsDirectory(const QString &rawPath);
    Q_INVOKABLE void requestChooseAssetsDir(const QString &startDir = {});
    Q_INVOKABLE bool stashPendingClipboardImage();
    Q_INVOKABLE void stashPendingDroppedUrls(const QStringList &urls);
    Q_INVOKABLE void clearPendingImage();
    Q_INVOKABLE QVariantMap commitPendingImageForEditor();
    Q_INVOKABLE bool commitPendingImageIntoRichDocument(QObject *quickTextDocument, int cursorPosition,
                                                        int maxImageWidth = 520);
    void setAssetsDirectoryOverride(const QString &dirPath) { m_assetsOverrideDir = dirPath; }
    Q_INVOKABLE void attachHighlighter(QObject *quickTextDocument);
    Q_INVOKABLE void cyclePalette();
    Q_INVOKABLE void zoomIn();
    Q_INVOKABLE void zoomOut();
    Q_INVOKABLE void zoomReset();

    Q_INVOKABLE void newDocument();
    Q_INVOKABLE void requestOpen();
    Q_INVOKABLE bool openPath(const QString &path);
    Q_INVOKABLE void save();
    Q_INVOKABLE void saveAs();
    Q_INVOKABLE bool saveToPath(const QString &path, bool isAutoSave = false);
    Q_INVOKABLE void openExternalLink(const QString &urlString);
    Q_INVOKABLE void clearStatus();
    Q_INVOKABLE void loadSampleDocument();

    // Returns a minimal edit span {start, end, replacement, selStart, selEnd}
    // so QML can apply formatting inside the editor's native undo stack.
    Q_INVOKABLE QVariantMap computeFormatEdit(const QString &action, const QString &rawText,
                                              int selStart, int selEnd) const;

    // Find & replace operations.
    Q_INVOKABLE QVariantMap updateFind(const QString &query, bool caseSensitive, int fromPos = 0);
    Q_INVOKABLE QVariantMap findNext(const QString &query, bool caseSensitive, int afterPos);
    Q_INVOKABLE QVariantMap findPrev(const QString &query, bool caseSensitive, int beforePos);
    Q_INVOKABLE QVariantMap replaceOne(const QString &query, const QString &replacement,
                                       bool caseSensitive, int selStart, int selEnd);
    Q_INVOKABLE QVariantMap replaceAll(const QString &query, const QString &replacement,
                                       bool caseSensitive);
    // Applies a replacement inside a single QTextCursor edit block so Qt's native
    // undo stack reverses the entire change with one Ctrl+Z.
    Q_INVOKABLE bool applyTextEdit(QObject *quickTextDocument, int start, int end,
                                   const QString &replacement);
    void setSettingsFileForTesting(const QString &path);

    // Used when saving/opening after an unsaved-changes confirmation dialog.
    void loadInitialFile(const QString &path);
    static QString normalizeRawText(const QString &rawText);
    static QString defaultSampleDocument();
    static QString defaultNewFileName(const QDateTime &timestamp = QDateTime::currentDateTime());
    static QString defaultSaveDirectoryPath();
    static QString expandDirectoryPath(const QString &rawPath);
    static PipPalette paletteForId(const QString &id, const Theme *theme);

signals:
    void textChanged();
    void documentReplaced();
    void documentEditedFromPreview();
    void renderedHtmlChanged();
    void fileChanged();
    void modifiedChanged();
    void statsChanged();
    void cursorChanged();
    void viewModeChanged();
    void paletteChanged();
    void settingsChanged();
    void leftNavChanged();
    void statusChanged();
    void findChanged();
    void saveSucceeded();
    void saveFailed(const QString &message);
    void autosaveTriggered();
    void assetsFolderPicked(const QString &folderPath);
    void proofChanged();
    void dictionaryChanged();

private:
    void scheduleAutosave();
    void performAutosave();
    void refreshPalette();
    void recomputeStats();
    void recomputePreview();
    QVariantMap saveImageToAssets(const QImage &image, const QString &hint,
                                  const QString &preferredExt = {});
    QVariantMap importLocalImageFile(const QString &pathOrUrl);
    void setStatus(const QString &message, bool isError = false);
    void saveSettings();
    void loadSettings();
    void rebuildMatches(const QString &query, bool caseSensitive);
    QVariantMap matchResult(int index) const;

    Theme *m_theme = nullptr;
    FilePicker *m_filePicker = nullptr;
    Proofreader *m_proofreader = nullptr;
    FolderManager *m_folderManager = nullptr;
    UpdateManager *m_updateManager = nullptr;
    bool m_persistSettings = true;
    enum class FolderPickerPurpose { DefaultSaveDir, WorkspaceFolder, AssetsFolder };
    FolderPickerPurpose m_folderPickerPurpose = FolderPickerPurpose::DefaultSaveDir;
    QPointer<MarkdownHighlighter> m_highlighter;

    QString m_text;
    QString m_savedText;
    QString m_filePath;
    QString m_defaultFileName;
    QString m_assetsOverrideDir;
    QString m_customAssetsDir;
    QImage m_pendingClipboardImage;
    QStringList m_pendingDroppedUrls;
    bool m_lastModified = false;
    QString m_renderedHtml;
    int m_wordCount = 0;
    int m_charCount = 0;
    int m_lineCount = 1;
    int m_cursorLine = 1;
    int m_cursorColumn = 1;

    int m_viewMode = SplitView;
    PipPalette m_palette;
    QString m_paletteId = QStringLiteral("omarchy");
    bool m_scanlinesEnabled = true;
    bool m_scrollSyncEnabled = true;
    double m_scrollSpeed = 1.5;
    bool m_reducedMotion = false;
    bool m_loadDemoOnStartup = true;
    int m_windowWidth = 1180;
    int m_windowHeight = 760;
    double m_splitRatio = 0.5;
    int m_fontSize = 14;
    bool m_autosaveEnabled = true;
    int m_autosaveDelaySeconds = 5;
    QString m_defaultSaveDir;
    bool m_leftNavVisible = false;
    int m_leftNavWidth = 248;
    bool m_autoUpdateCheckEnabled = true;
    bool m_autosavePaused = false;
    int m_previewWidth = 520;
    bool m_spellCheckEnabled = true;
    bool m_grammarCheckEnabled = true;
    QTimer m_autosaveTimer;

    QString m_statusMessage;
    bool m_statusIsError = false;
    QTimer m_statusTimer;

    QString m_lastQuery;
    bool m_lastCaseSensitive = false;
    QString m_settingsFileOverride;
    QList<int> m_matches;
    int m_currentMatchIndex = -1;
    bool m_pendingSaveAndAction = false;
};
