// This file is part of qawno.
//
// qawno is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// qawno is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with qawno. If not, see <http://www.gnu.org/licenses/>.

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QActionGroup>
#include <QDateTime>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPointer>
#include <QProcess>
#include <QSet>
#include <QStack>
#include <QTabWidget>
#include <QTimer>
#include <QToolButton>
#include <QListWidget>
#include "Server.h"
#include "EditorWidget.h"
#include "PawnIntelligence.h"
#include "Theme.h"

class CommandPaletteDialog;
class SymbolOutlineWidget;
class IncludeGraphWidget;
class ProblemsPanelWidget;
class ReferencesPanelWidget;

namespace Ui {
  class MainWindow;
}

class MainWindow: public QMainWindow {
 Q_OBJECT

 public:
  explicit MainWindow(QWidget *parent = 0);
  ~MainWindow() override;

 protected:
  void closeEvent(QCloseEvent *event) override;
  void dragEnterEvent(QDragEnterEvent *event) override;
  void dropEvent(QDropEvent *event) override;

 private slots:
  void on_actionNewGM_triggered();
  void on_actionNewFS_triggered();
  void on_actionNewInc_triggered();
  void on_actionNewBlank_triggered();
  void on_actionOpen_triggered();
  void on_actionQuickOpen_triggered();
  void on_actionOpenFolder_triggered();
  void on_actionCloseFolder_triggered();
  void on_actionClose_triggered();
  void on_actionQuit_triggered();
  void on_actionSave_triggered();
  void on_actionSaveAs_triggered();
  void on_actionSaveAll_triggered();

  void on_actionPaste_triggered();
  void on_actionCopy_triggered();
  void on_actionCut_triggered();
  void on_actionRedo_triggered();
  void on_actionUndo_triggered();

  void on_actionFind_triggered();
  void on_actionFindNext_triggered();
  void on_actionSearchProject_triggered();
  void on_actionReplaceNext_triggered();
  void on_actionReplaceAll_triggered();
  void on_actionGoToLine_triggered();
  void on_actionCommandPalette_triggered();
  void on_actionGoToDefinition_triggered();
  void on_actionFindReferences_triggered();
  void on_actionGoToSymbol_triggered();

  void on_actionCompile_triggered();
  void on_actionCompileRun_triggered();
  void on_actionRun_triggered();
  void on_actionMark_triggered();
  void on_actionNextErr_triggered();
  void on_actionDelline_triggered();
  void on_actionDupline_triggered();
  void on_actionDupsel_triggered();
  void on_actionComment_triggered();
  void on_actionColours_triggered();

  void on_actionEditorFont_triggered();
  void on_actionOutputFont_triggered();

  void on_actionThemeNativeLight_triggered();
  void on_actionThemeNativeDark_triggered();
  void on_actionThemeModern_triggered();
  void on_actionAutoSave_triggered();
  void on_actionMRU_triggered();
  void on_actionToggleExplorer_triggered();
  void on_actionToggleGit_triggered();
  void on_actionToggleOutput_triggered();

  void on_actionCompiler_triggered();
  void on_actionServer_triggered();

  void on_actionAbout_triggered();
  void on_actionAboutQt_triggered();

  void on_editor_textChanged();
  void on_editor_cursorPositionChanged();

  void currentChanged(int index);
  void tabCloseRequested(int index);
  void currentRowChanged(int index);
  void itemDoubleClicked(QListWidgetItem*);
  void itemClicked(QListWidgetItem*);

  void errorClicked();

  void onExplorerFileOpened(const QString& filePath);
  void onExplorerFileRenamed(const QString& oldPath, const QString& newPath);
  void onExplorerFileDeleted(const QString& filePath);
  void onExplorerStatusMessage(const QString& message);
  void onCloseOutputClicked();
  void onClearOutputClicked();
  void onPopupItemActivated(QListWidgetItem* item);
  void onCompileReadyRead();
  void onCompileFinished(int exitCode, QProcess::ExitStatus exitStatus);
  void onCompileError(QProcess::ProcessError error);
  void onActivityExplorerClicked();
  void onActivitySearchClicked();
  void onActivityGitClicked();
  void onActivityOutlineClicked();
  void onActivityIncludesClicked();
  void onSearchResultActivated(const QString& filePath, int lineNumber);
  void onQuickOpenFileSelected(const QString& filePath, int lineNumber);
  void onNativeFilterChanged(const QString& text);
  void onNativeContextMenu(const QPoint& pos);
  void onIntelligenceDebounceTimeout();
  void goToDefinitionForSymbol(const QString& symbolName);

 private:
  struct MemberInfo {
    QString name;
    QString type;
    QString signature;
    bool isMethod = false;
  };

  struct CachedInclude {
    QDateTime lastModified;
    QString content;
  };

  void openFolder(const QString& dirPath);
  void zoomEditors(int deltaPoints);
  void resetEditorZoom();
  void autoSaveModifiedTabs();
  void setupIntelligencePanels();
  void refreshIntelligenceForCurrentFile(bool includeRecursive = false);
  void refreshIncludeGraph();
  void syncCompilerIncludeDirs();
  void showBottomTab(int tabIndex);
  QString hoverHtmlForSymbol(const QString& symbolName);
  void setTheme(AppTheme theme);
  void applyTheme(AppTheme theme);
  void applyCompilerDiagnosticsFromOutput(const QString& outputText);
  void showSidebarPage(int pageIndex, bool toggleIfActive = false);
  void updateActivityBarTheme(AppTheme theme);
  void startCompile(bool runAfter);
  void appendOutputText(const QString& text);
  void updateOutputPanelTheme(AppTheme theme);
  void showOutputPanel();
  void hideParamHint();
  void updateParameterHint();
  QString lookupSignature(const QString& funcName, const QString& receiverChain = QString(), const QString& text = QString(), int dotPos = -1);
  QString formatSignatureHtml(const QString& signature, int activeParamIndex, AppTheme theme) const;
  void updateGhostTextFromPopup();
  void seedModernPawnSymbols();
  void rebuildCodeIndex();
  void syncKnownSymbolsToEditors();
  void indexSourceCode(const QString& text, bool fromInclude = false, const QString& baseFilePath = QString());
  void indexIncludesFor(const QString& text, const QString& baseFilePath, QSet<QString>& visited, int depth);
  QString resolveIncludePath(const QString& includeName, bool isAngled, const QString& baseFilePath) const;
  QString resolveDataFilePath(const QString& relPath, const QString& baseFilePath) const;
  QString readIncludeCached(const QString& absolutePath);
  void propagateAliases();
  QString resolveExpressionType(const QString& chain) const;
  void indexJsonObject(const QString& text, int openBracePos, const QString& prefix);
  void indexEnvContent(const QString& content, const QString& prefix);
  int findMatchingBrace(const QString& text, int openBracePos) const;
  QString findEnclosingClass(const QString& text, int pos) const;
  QStringList resolveDotMembers(const QString& text, int dotPos);
  QStringList resolveNamespaceMembers(const QString& text, int colonPos);
  QStringList resolveIncludeCompletions(const QString& typedPath, bool isAngled) const;
  QStringList resolveTypeCompletions(bool isReturnType) const;
  void showCompletionPopup(EditorWidget* editor, const QStringList& items, const QStringList& displayItems, int replaceStart, const QString& suffix = QString());
  QString deprototype(QString func);
  void hidePopup();
  void startWord();
  void updateTitle();
  void replaceSuggestion();
  void loadNativeList();
  int tryLoadFile(const QString& fileName);
  void jumpToLine(const QString& fileName, int line);
  bool loadFile(const QString& fileName, const char* encoding = "Windows-1251");
  bool isNewFile() const;
  bool isFileModified() const;
  void setFileModified(bool isModified);
  bool isFileEmpty() const;
  int getCurrentIndex() const;
  const QString& getCurrentName() const;
  EditorWidget* getCurrentEditor() const;
  bool eventFilter(QObject* watched, QEvent* event) override;
  void finishSymbol(QString const& symbol, bool add);
  void parseFile(QString const text, bool add);
  void scrollByLines(int n);

 private:
  Ui::MainWindow *ui_;
  QVector<EditorWidget*> editors_;
  Server server_;
  QProcess* compileProcess_ = nullptr;
  class QuickOpenDialog* quickOpenDialog_ = nullptr;
  CommandPaletteDialog* commandPalette_ = nullptr;
  PawnIntelligence intelligence_;
  QTimer* intelligenceTimer_ = nullptr;
  QToolButton* btnActivityOutline_ = nullptr;
  QToolButton* btnActivityIncludes_ = nullptr;
  SymbolOutlineWidget* symbolOutline_ = nullptr;
  IncludeGraphWidget* includeGraph_ = nullptr;
  QTabWidget* bottomTabs_ = nullptr;
  ProblemsPanelWidget* problemsPanel_ = nullptr;
  ReferencesPanelWidget* referencesPanel_ = nullptr;
  QLineEdit* nativeFilterEdit_ = nullptr;
  QLabel* nativePreviewLabel_ = nullptr;
  bool runAfterCompile_ = false;
  QString compilingFile_;
  QElapsedTimer compileTimer_;

  void createTab(const QString& title, const QString& tooltip);

 private:
  struct suggestions_s {
    QString Name;
    int Rank;

    bool operator<(suggestions_s const& right) const {
      if (Rank == right.Rank) {
        // Sort alphabetically.
        return Name.compare(right.Name) < 0;
      } else {
        // Sort by inverse rank (lowest, potentially negative, first).
        return Rank < right.Rank;
      }
    }
  };

  struct predictions_s {
    int Rank;
    int Count;
  };

  QPalette defaultPalette;
  QPalette darkModePalette;
  AppTheme currentTheme_ = AppTheme::NativeLight;
  QActionGroup* themeActionGroup_ = nullptr;
  QStringList fileNames_;

  // This is shared between all open editors, the neat side-effect being that we can get a cheap and
  // easy way to auto-complete text from custom includes without actually having to parse the
  // transitive includes.  Obviously not all includes, but combined with natives it is a lot.
  QHash<QString, predictions_s> predictions_;
  QVector<suggestions_s> suggestions_;
  QStringList memberSuggestions_;
  QPointer<QListWidget> popup_;
  QPointer<QLabel> paramHint_;
  QTimer* codeIndexTimer_ = nullptr;
  QTimer* autoSaveTimer_ = nullptr;
  QStringList pendingNativeFiles_;
  QString inlineSuggestionFull_;
  bool dotCompletionActive_ = false;
  int dotReplaceStart_ = -1;
  QString completionSuffix_;
  bool initializing_ = true;

  // Code intelligence index for custom Pawn compiler (OOP, JSON, Namespace, Dot Operator).
  QHash<QString, QString> nativeSignatures_;
  QHash<QString, QString> functionSignatures_;
  QHash<QString, QString> classParents_;
  QHash<QString, QHash<QString, MemberInfo>> classMembers_;
  QHash<QString, QString> varTypes_;
  QHash<QString, QString> varAliases_;
  QHash<QString, QSet<QString>> jsonMembers_;
  QHash<QString, QSet<QString>> namespaceMembers_;
  QHash<QString, QSet<QString>> dotHistory_;
  QSet<QString> includedSymbols_;
  QHash<QString, CachedInclude> includeFileCache_;

  // Store the currently edited word for faster lookups.
  int wordStart_ = -1; // `-1` when the current text isn't a symbol or number.
  int wordEnd_ = -1; // `-1` when the current text isn't a symbol.
  int prevEnd_ = -1;
  QString initialWord_; // What the word was before we were editing it.
  QString prevWord_; // Because the cursor position updates before the text.

  QColor lastColour_ = QColor(0xFF, 0xFF, 0xFF, 0xAA);

  // Other data.
  QStack<int> mru_;
  int findStart_ = 0;
  int findRound_ = 0;
  int mruIndex_ = 0;
  int markedIndex_ = -1;
  int newCount_ = 0;
  QMap<QString, int> words_;
};

#endif // MAINWINDOW_H
