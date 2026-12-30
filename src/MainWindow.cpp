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

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QTextCodec>
#include <QTextStream>
#include <QFont>
#include <QFontDialog>
#include <QMessageBox>
#include <QMimeData>
#include <QRegExp>
#include <QSettings>
#include <QUndoStack>
#include <QLabel>
#include <QPushButton>
#include <QScrollBar>
#include <QColorDialog>
#include <QPainter>
#include <QPixmap>
#include <QTimer>

#include "AboutDialog.h"
#include "CommandPaletteDialog.h"
#include "Compiler.h"
#include "CompilerSettingsDialog.h"
#include "ServerSettingsDialog.h"
#include "EditorWidget.h"
#include "FindDialog.h"
#include "GitPanelWidget.h"
#include "GoToDialog.h"
#include "IncludeGraphWidget.h"
#include "MainWindow.h"
#include "OutputWidget.h"
#include "ProblemsPanelWidget.h"
#include "ProjectExplorerWidget.h"
#include "QuickOpenDialog.h"
#include "ReferencesPanelWidget.h"
#include "ReplaceDialog.h"
#include "SearchPanelWidget.h"
#include "StatusBar.h"
#include "SymbolOutlineWidget.h"

#include "ui_MainWindow.h"

MainWindow::MainWindow(QWidget *parent)
  : QMainWindow(parent),
    ui_(new Ui::MainWindow),
    editors_(),
    server_(),
    fileNames_(),
    mru_()
{
  ui_->setupUi(this);
  ui_->tabWidget->setTabsClosable(true);
  setupIntelligencePanels();

  setStatusBar(new StatusBar(this));

  QSettings settings;

  defaultPalette = ui_->splitter->palette();
  darkModePalette = Theme::buildPalette(AppTheme::NativeDark, defaultPalette);

  themeActionGroup_ = new QActionGroup(this);
  themeActionGroup_->setExclusive(true);
  themeActionGroup_->addAction(ui_->actionThemeNativeLight);
  themeActionGroup_->addAction(ui_->actionThemeNativeDark);
  themeActionGroup_->addAction(ui_->actionThemeModern);

  currentTheme_ = Theme::loadFromSettings(settings);
  ui_->actionThemeNativeLight->setChecked(currentTheme_ == AppTheme::NativeLight);
  ui_->actionThemeNativeDark->setChecked(currentTheme_ == AppTheme::NativeDark);
  ui_->actionThemeModern->setChecked(currentTheme_ == AppTheme::QawnoModern);
  
  bool useMRU = settings.value("MRU", false).toBool();
  ui_->actionMRU->setChecked(useMRU);

  bool useAutoSave = settings.value("AutoSave", false).toBool();
  ui_->actionAutoSave->setChecked(useAutoSave);

  applyTheme(currentTheme_);

  resize(settings.value("WindowSize", QSize(800, 600)).toSize());
  if (settings.value("Maximized", false).toBool()) {
    setWindowState(Qt::WindowMaximized);
  }

  connect(ui_->tabWidget, SIGNAL(currentChanged(int)), SLOT(currentChanged(int)));
  connect(ui_->tabWidget, SIGNAL(tabCloseRequested(int)), SLOT(tabCloseRequested(int)));
  connect(ui_->functions, SIGNAL(currentRowChanged(int)), SLOT(currentRowChanged(int)));
  connect(ui_->functions, SIGNAL(itemClicked(QListWidgetItem*)), SLOT(itemClicked(QListWidgetItem*)));
  connect(ui_->functions, SIGNAL(itemDoubleClicked(QListWidgetItem*)), SLOT(itemDoubleClicked(QListWidgetItem*)));
  connect(ui_->output, SIGNAL(cursorPositionChanged()), SLOT(errorClicked()));
  connect(ui_->projectExplorer, &ProjectExplorerWidget::fileOpened,
          this, &MainWindow::onExplorerFileOpened);
  connect(ui_->projectExplorer, &ProjectExplorerWidget::openFolderRequested,
          this, &MainWindow::on_actionOpenFolder_triggered);
  connect(ui_->projectExplorer, &ProjectExplorerWidget::fileRenamed,
          this, &MainWindow::onExplorerFileRenamed);
  connect(ui_->projectExplorer, &ProjectExplorerWidget::fileDeleted,
          this, &MainWindow::onExplorerFileDeleted);
  connect(ui_->projectExplorer, &ProjectExplorerWidget::statusMessageRequested,
          this, &MainWindow::onExplorerStatusMessage);
  connect(ui_->closeOutputButton, &QToolButton::clicked,
          this, &MainWindow::onCloseOutputClicked);
  connect(ui_->clearOutputButton, &QToolButton::clicked,
          this, &MainWindow::onClearOutputClicked);
  connect(ui_->btnActivityExplorer, &QToolButton::clicked,
          this, &MainWindow::onActivityExplorerClicked);
  connect(ui_->btnActivitySearch, &QToolButton::clicked,
          this, &MainWindow::onActivitySearchClicked);
  connect(ui_->btnActivityGit, &QToolButton::clicked,
          this, &MainWindow::onActivityGitClicked);
  connect(ui_->searchPanel, &SearchPanelWidget::resultActivated,
          this, &MainWindow::onSearchResultActivated);
  connect(ui_->gitPanel, &GitPanelWidget::fileOpened,
          this, &MainWindow::onExplorerFileOpened);
  connect(ui_->gitPanel, &GitPanelWidget::statusMessageRequested,
          this, &MainWindow::onExplorerStatusMessage);
  QApplication::instance()->installEventFilter(this);

  bool explorerVisible = settings.value("ExplorerVisible", true).toBool();
  ui_->sidebarStack->setCurrentIndex(0);
  ui_->sidebarStack->setVisible(explorerVisible);
  ui_->actionToggleExplorer->setChecked(explorerVisible);
  ui_->btnActivityExplorer->setChecked(explorerVisible);
  ui_->btnActivitySearch->setChecked(false);
  ui_->btnActivityGit->setChecked(false);

  bool outputVisible = settings.value("OutputVisible", true).toBool();
  ui_->outputContainer->setVisible(outputVisible);
  ui_->actionToggleOutput->setChecked(outputVisible);

  if (settings.contains("DividerState")) {
    ui_->divider->restoreState(settings.value("DividerState").toByteArray());
  } else if (explorerVisible) {
    ui_->divider->setSizes(QList<int>() << 220 << 560 << 180);
  }

  if (settings.contains("SplitterState")) {
    ui_->splitter->restoreState(settings.value("SplitterState").toByteArray());
  }

  seedModernPawnSymbols();
  updateTitle();

  // Defer session restore, folder tree, native list, and code indexing until right after show()
  // so the IDE window opens instantaneously.
  QTimer::singleShot(0, this, [this]() {
    QSettings s;
    bool folderOpenedFromArgs = false;
    int loaded = 0;

    if (QApplication::instance()->arguments().size() > 1) {
      QString arg = QApplication::instance()->arguments()[1];
      QFileInfo argInfo(arg);
      if (argInfo.exists() && argInfo.isDir()) {
        openFolder(argInfo.absoluteFilePath());
        folderOpenedFromArgs = true;
      } else if (loadFile(arg)) {
        ++loaded;
      }
    } else if (s.contains("LastFiles")) {
      QStringList lastOpenedFileNames = s.value("LastFiles").toStringList();
      int idx = s.contains("LastStarts") && s.contains("LastEnds") ? 0 : -1000000;
      QVariantList lastStarts = s.value("LastStarts", QVariantList()).toList();
      for (auto const & i : lastOpenedFileNames) {
        if (!i.isEmpty() && QFileInfo::exists(i) && loadFile(i)) {
          ++loaded;
          if (idx >= 0 && idx < lastStarts.size()) {
            EditorWidget* editor = editors_.last();
            QTextCursor cursor = editor->textCursor();
            int p0 = qMin(lastStarts[idx].toInt(), editor->document()->characterCount() - 1);
            if (p0 >= 0) {
              cursor.setPosition(p0, QTextCursor::MoveAnchor);
              editor->setTextCursor(cursor);
              editor->ensureCursorVisible();
            }
          }
        }
        ++idx;
      }
    }

    if (loaded == 0) {
      on_actionNewGM_triggered();
    }

    int lastViewed = s.value("LastViewed", 0).toInt();
    if (lastViewed >= 0 && lastViewed < ui_->tabWidget->count()) {
      ui_->tabWidget->setCurrentIndex(lastViewed);
    }

    if (!folderOpenedFromArgs) {
      QString lastFolder = s.value("LastFolder").toString();
      if (!lastFolder.isEmpty() && QDir(lastFolder).exists()) {
        openFolder(lastFolder);
        if (!s.value("ExplorerVisible", true).toBool()) {
          ui_->sidebarStack->setVisible(false);
          ui_->actionToggleExplorer->setChecked(false);
          ui_->btnActivityExplorer->setChecked(false);
        }
      }
    }

    updateTitle();
    initializing_ = false;

    // Load natives and code index on next event-loop tick so editor is already interactive.
    QTimer::singleShot(30, this, [this]() {
      syncCompilerIncludeDirs();
      loadNativeList();
      rebuildCodeIndex();
      refreshIntelligenceForCurrentFile(true);

      // Index native .inc files into PawnIntelligence in tiny non-blocking chunks (5 files / tick)
      // so startup remains instantaneous and never freezes the UI.
      QStringList incDirs;
      incDirs << QDir(QCoreApplication::applicationDirPath()).filePath("include")
              << QDir("./include").absolutePath();
      QSet<QString> seen;
      for (const QString& d : incDirs) {
        QDir dir(d, "*.inc", QDir::IgnoreCase, QDir::Files | QDir::Readable);
        for (const QFileInfo& fi : dir.entryInfoList()) {
          QString key = PawnIntelligence::normalizePathKey(fi.absoluteFilePath());
          if (!seen.contains(key)) {
            seen.insert(key);
            pendingNativeFiles_.append(fi.absoluteFilePath());
          }
        }
      }
      if (!pendingNativeFiles_.isEmpty()) {
        QTimer* chunkTimer = new QTimer(this);
        chunkTimer->setInterval(15);
        connect(chunkTimer, &QTimer::timeout, this, [this, chunkTimer]() {
          int batch = 0;
          while (!pendingNativeFiles_.isEmpty() && batch < 4) {
            intelligence_.indexSingleFileIfNeeded(pendingNativeFiles_.takeFirst());
            ++batch;
          }
          if (pendingNativeFiles_.isEmpty()) {
            chunkTimer->stop();
            chunkTimer->deleteLater();
          }
        });
        chunkTimer->start();
      }
    });
  });
}

MainWindow::~MainWindow() {
  if (QApplication::instance()) {
    QApplication::instance()->removeEventFilter(this);
  }
  hidePopup();
  hideParamHint();

  QSettings settings;

  settings.setValue("Maximized", isMaximized());
  if (!isMaximized()) {
    settings.setValue("WindowSize", size());
  }

  QStringList files {};
  for (auto const& i : fileNames_) {
    files.push_back(i);
  }
  settings.setValue("LastFiles", files);

  QVariantList starts {};
  QVariantList ends {};
  for (auto editor : editors_) {
    QTextCursor cursor = editor->textCursor();
    starts.push_back(cursor.selectionStart());
    ends.push_back(cursor.selectionEnd());
  }
  settings.setValue("LastStarts", starts);
  settings.setValue("LastEnds", ends);

  settings.setValue("LastViewed", getCurrentIndex());
  settings.setValue("LastFolder", ui_->projectExplorer->rootPath());
  settings.setValue("ExplorerVisible", ui_->sidebarStack->isVisible());
  settings.setValue("OutputVisible", ui_->outputContainer->isVisible());
  settings.setValue("DividerState", ui_->divider->saveState());
  settings.setValue("SplitterState", ui_->splitter->saveState());

  if (compileProcess_) {
    compileProcess_->disconnect();
    if (compileProcess_->state() != QProcess::NotRunning) {
      compileProcess_->kill();
      compileProcess_->waitForFinished(1000);
    }
    delete compileProcess_;
    compileProcess_ = nullptr;
  }

  delete ui_;
}

QString MainWindow::deprototype(QString func) {
  // Strip out some tags - `Float:function()` and `{Float, _}:...` style.
  static const QRegularExpression ret("^\\s*[a-zA-Z0-9_@]+\\s*:\\s*");
  static const QRegularExpression brackets("\\s*\\[[^\\]]*\\]\\s*");
  static const QRegularExpression defval("\\s*=\\s*[^(),]*(\\([^)]+\\))?");
  static const QRegularExpression trailing(",?\\s*[a-zA-Z0-9_@]+\\s*:\\s*\\.\\.\\.|,?\\s*\\{[a-zA-Z0-9_@, ]+\\}\\s*:\\s*\\.\\.\\.");
  return func.replace("const ", "").replace("&", "").replace(ret, "").replace(trailing, "").replace(brackets, "").replace(defval, "");
}

void MainWindow::loadNativeList() {
  ui_->functions->setUpdatesEnabled(false);
  // Declare an invalid symbol for list items that aren't real symbols.
  QListWidgetItem* child;
  QFont fileFont("Sans Serif", 20, 2);
  QFont funcFont("Sans Serif", 12, 2);
  QFont headFont("Sans Serif", 12, 2);
  // Loop through all `includes/*.inc` files (ensure they aren't directories).
  QDir includes("./include", "*.inc", QDir::IgnoreCase, QDir::Files | QDir::Readable);
  for (auto const & fileName : includes.entryInfoList()) {
    QFile f{fileName.absoluteFilePath()};
    if (f.open(QFile::ReadOnly | QFile::Text)) {
      child = nullptr;
      // Find every line that starts with `native`.
      while (!f.atEnd()) {
        QByteArray line = f.readLine();
        // Skip leading whitespace.
        int idx = 0, len = line.size();
        char const* data = line.constData();
        while (idx < len) {
          if (data[idx] > ' ') {
            break;
          }
          ++idx;
        }
        if (idx < len) {
          if (strncmp(data + idx, "native ", 7) == 0) {
            idx += 7;

            // Work forwards to the start of text.
            while (data[idx] <= ' ') {
              if (data[idx] == '\n' || data[idx] == '\r') {
                goto not_a_native;
              }
              ++idx;
            }

            // Work back to the end of the parameters (skips `= other;` too).
            do {
              --len;
              if (len == idx) {
                goto not_a_native;
              }
            } while (data[len] != ')');

            // Extract the full name, return, and parameters.
            QString withArgs = QString::fromStdString(std::string(data + idx, (size_t)len - idx + 1));

            // Extract just the name.
            len = idx;
            for ( ; ; ) {
              if (data[len] == '\n' || data[len] == '\r') {
                // Remove this from the list again.  We can't add the name after here because we've
                // clobbered the indexes.
                goto not_a_native;
              }
              if (data[len] == ':') {
                // Skip the return tag.
                idx = len + 1;
              }
              if (data[len] == '(') {
                // Found the parameters start.
                break;
              }
              ++len;
            }
            // Found some function name.
            while (data[idx] <= ' ') {
              ++idx;
            }
            do {
              --len;
            }
            while (data[len] <= ' ');
            ++len;
            if (idx < len) {
              if (!child)
              {
                // first valid entry from this file.  Add the filename too.
                // Extra scope for `name`.
                child = new QListWidgetItem("\n" + fileName.fileName() + "\n", ui_->functions);
                child->setFont(fileFont);
                child->setTextAlignment(4);
                child->setFlags(child->flags() & ~Qt::ItemIsSelectable & ~Qt::ItemIsEnabled);
                // Pad the natives list so indexing works, though we never see this in the status bar.
              }
              if (data[idx] == '#') {
                // Special syntax:
                //
                //   native #Heading();
                //
                // Purely for Qawno titles.
                QString name = QString::fromStdString(std::string(data + idx + 1, (size_t)len - idx - 1));
                child = new QListWidgetItem("\n" + name + "\n", ui_->functions);
                child->setFont(headFont);
                child->setTextAlignment(4);
                child->setFlags(child->flags() & ~Qt::ItemIsSelectable & ~Qt::ItemIsEnabled);
              } else {
                QString name = QString::fromStdString(std::string(data + idx, (size_t)len - idx));
                child = new QListWidgetItem(name, ui_->functions);
                child->setFont(funcFont);
                child->setData(Qt::ToolTipRole, "native " + withArgs + ";");
                child->setData(Qt::StatusTipRole, withArgs);
                // Add the native to the list of auto-complete predictions with default likelihood.
                predictions_.insert(name, { 1, 1 });
                nativeSignatures_.insert(name, withArgs);
              }
            }
          }
        }
not_a_native:
        (void)0;
      }
    }
  }
  ui_->functions->setUpdatesEnabled(true);
}

void MainWindow::itemDoubleClicked(QListWidgetItem* item) {
  // Insert this text in to the current position.
  if (EditorWidget* editor = getCurrentEditor()) {
    // Insert the current function name.
    QTextCursor cursor = editor->textCursor();
    int pos = cursor.selectionStart();
    QString insert = deprototype(item->data(Qt::StatusTipRole).toString());
    cursor.insertText(insert);
    // Jump to the start of the parameters.
    cursor.setPosition(pos + insert.indexOf('(') + 1);
    editor->setFocus(Qt::OtherFocusReason);
    editor->setTextCursor(cursor);
  }
}

void MainWindow::itemClicked(QListWidgetItem* item) {
  statusBar()->showMessage(item->data(Qt::ToolTipRole).toString());
  if (nativePreviewLabel_ && item) {
    QString name = item->text().trimmed();
    QVector<PawnSymbol> defs = intelligence_.findDefinitions(name);
    if (!defs.isEmpty()) {
      const PawnSymbol& sym = defs.first();
      QString info = sym.signature;
      if (!sym.docComment.isEmpty()) {
        info += "\n" + sym.docComment.section('\n', 0, 1);
      }
      if (!sym.filePath.isEmpty()) {
        info += QString("\n%1:%2").arg(QFileInfo(sym.filePath).fileName()).arg(sym.line);
      }
      nativePreviewLabel_->setText(info);
      nativePreviewLabel_->setToolTip(info);
    } else {
      QString tip = item->data(Qt::ToolTipRole).toString();
      nativePreviewLabel_->setText(tip);
      nativePreviewLabel_->setToolTip(tip);
    }
  }
}

void MainWindow::currentChanged(int index) {
  hidePopup();
  hideParamHint();
  startWord();
  if (index != -1) {
    // Remove this index from the MRU list.
    mru_.removeAll(index);
    // And push it to the top.
    mru_.push(index);
    if (index < fileNames_.count() && !fileNames_[index].isEmpty()) {
      ui_->projectExplorer->selectFile(fileNames_[index]);
    }
  }
  updateTitle();
  if (!initializing_) {
    if (ui_->actionAutoSave->isChecked()) {
      autoSaveModifiedTabs();
    }
    refreshIntelligenceForCurrentFile(false);
  }
}

void MainWindow::tabCloseRequested(int index) {
  if (markedIndex_ == index) {
    markedIndex_ = -1;
  } else if (markedIndex_ > index) {
    // Shift the index down.
    --markedIndex_;
  }
  ui_->tabWidget->setCurrentIndex(index);
  on_actionClose_triggered();
}

void MainWindow::currentRowChanged(int index) {
  if (index == -1) {
    if (!getCurrentEditor()) {
      return;
    }
    QTextCursor cursor = getCurrentEditor()->textCursor();
    int line = cursor.blockNumber() + 1;
    int column = cursor.columnNumber() + 1;
    int selected = cursor.selectionEnd() - cursor.selectionStart();
    if (auto* sb = qobject_cast<StatusBar*>(statusBar())) {
    sb->setCursorPosition(line, column, selected);
  }
    statusBar()->showMessage("");
  } else {
    statusBar()->showMessage(ui_->functions->currentItem()->data(Qt::ToolTipRole).toString());
  }
}

void MainWindow::hideParamHint() {
  if (paramHint_) {
    paramHint_->hide();
    delete paramHint_;
    paramHint_ = nullptr;
  }
}

void MainWindow::hidePopup() {
  if (popup_) {
    popup_->hide();
    delete popup_;
    popup_ = nullptr;
  }
  if (EditorWidget* editor = getCurrentEditor()) {
    editor->clearGhostText();
  }
  inlineSuggestionFull_.clear();
  dotCompletionActive_ = false;
  dotReplaceStart_ = -1;
  completionSuffix_.clear();
}

QString MainWindow::formatSignatureHtml(const QString& signature, int activeParamIndex, AppTheme theme) const {
  int openParen = signature.indexOf('(');
  int closeParen = signature.lastIndexOf(')');
  if (openParen < 0 || closeParen <= openParen) {
    return signature.toHtmlEscaped();
  }

  QString prefix = signature.left(openParen + 1).toHtmlEscaped();
  QString paramsStr = signature.mid(openParen + 1, closeParen - openParen - 1);
  QString suffix = signature.mid(closeParen).toHtmlEscaped();

  // Split parameters by comma, respecting nested <...>, (...), [...], and quotes.
  QStringList params;
  int angleDepth = 0;
  int parenDepth = 0;
  int bracketDepth = 0;
  bool inStr = false;
  int segStart = 0;
  for (int i = 0; i < paramsStr.length(); ++i) {
    QChar c = paramsStr[i];
    if (inStr) {
      if (c == '\\') ++i;
      else if (c == '"') inStr = false;
    } else if (c == '"') {
      inStr = true;
    } else if (c == '<') {
      ++angleDepth;
    } else if (c == '>' && angleDepth > 0) {
      --angleDepth;
    } else if (c == '(') {
      ++parenDepth;
    } else if (c == ')' && parenDepth > 0) {
      --parenDepth;
    } else if (c == '[') {
      ++bracketDepth;
    } else if (c == ']' && bracketDepth > 0) {
      --bracketDepth;
    } else if (c == ',' && angleDepth == 0 && parenDepth == 0 && bracketDepth == 0) {
      params.append(paramsStr.mid(segStart, i - segStart).trimmed());
      segStart = i + 1;
    }
  }
  QString tail = paramsStr.mid(segStart).trimmed();
  if (!tail.isEmpty()) {
    params.append(tail);
  }

  if (params.isEmpty()) {
    return prefix + suffix;
  }

  QString activeColor = (theme == AppTheme::QawnoModern)
    ? QStringLiteral("#8B9CF7")
    : (Theme::isDark(theme) ? QStringLiteral("#4FC1FF") : QStringLiteral("#005FB8"));
  QStringList formatted;
  for (int i = 0; i < params.size(); ++i) {
    QString escaped = params[i].toHtmlEscaped();
    if (i == activeParamIndex) {
      formatted.append(QString("<b style=\"color:%1;\">%2</b>").arg(activeColor, escaped));
    } else {
      formatted.append(escaped);
    }
  }
  return prefix + formatted.join(", ") + suffix;
}

QString MainWindow::lookupSignature(const QString& funcName, const QString& receiverChain, const QString& text, int dotPos) {
  if (!receiverChain.isEmpty() && dotPos >= 0) {
    QString cleanChain = receiverChain;
    cleanChain.remove(QRegularExpression("\\[[^\\]]*\\]"));
    cleanChain.remove(QRegularExpression("\\([^)]*\\)"));
    QStringList parts = cleanChain.split('.', Qt::SkipEmptyParts);
    if (!parts.isEmpty()) {
      QString currentType;
      if (parts[0] == "this") {
        currentType = findEnclosingClass(text, dotPos);
      } else if (varTypes_.contains(parts[0])) {
        currentType = varTypes_.value(parts[0]);
      } else if (classMembers_.contains(parts[0])) {
        currentType = parts[0];
      }

      for (int p = 1; p < parts.size() && !currentType.isEmpty(); ++p) {
        QString walk = currentType;
        QString nextType;
        QSet<QString> visited;
        while (!walk.isEmpty() && !visited.contains(walk)) {
          visited.insert(walk);
          if (classMembers_.contains(walk) && classMembers_[walk].contains(parts[p])) {
            nextType = classMembers_[walk][parts[p]].type;
            break;
          }
          walk = classParents_.value(walk);
        }
        currentType = nextType;
      }

      QString walk = currentType;
      QSet<QString> visited;
      while (!walk.isEmpty() && !visited.contains(walk)) {
        visited.insert(walk);
        if (classMembers_.contains(walk) && classMembers_[walk].contains(funcName)) {
          const MemberInfo& mi = classMembers_[walk][funcName];
          if (!mi.signature.isEmpty()) {
            return mi.signature;
          }
        }
        walk = classParents_.value(walk);
      }
    }
  }

  if (functionSignatures_.contains(funcName)) {
    return functionSignatures_.value(funcName);
  }
  if (nativeSignatures_.contains(funcName)) {
    return nativeSignatures_.value(funcName);
  }
  return QString();
}

void MainWindow::updateParameterHint() {
  hideParamHint();

  EditorWidget* editor = getCurrentEditor();
  if (!editor) {
    return;
  }

  QTextCursor cursor = editor->textCursor();
  if (cursor.hasSelection()) {
    return;
  }

  // Extract only a local ~500-char window before cursor (avoid copying the entire document on every cursor move!).
  int globalPos = cursor.selectionStart();
  if (globalPos <= 0) {
    return;
  }
  int windowStart = qMax(0, globalPos - 500);
  QTextCursor winCur = cursor;
  winCur.setPosition(windowStart, QTextCursor::MoveAnchor);
  winCur.setPosition(globalPos, QTextCursor::KeepAnchor);
  QString text = winCur.selectedText().replace(QChar::ParagraphSeparator, '\n');
  int pos = text.length();
  if (pos <= 0) {
    return;
  }

  // Scan backwards up to 500 chars to find the enclosing '(' and count active parameter commas.
  int limit = 0;
  int parenDepth = 0;
  int bracketDepth = 0;
  int braceDepth = 0;
  int commaCount = 0;
  int openParenPos = -1;
  bool inStr = false;
  bool inChar = false;

  for (int i = pos - 1; i >= limit; --i) {
    QChar c = text[i];
    if (inStr) {
      if (c == '"' && (i == 0 || text[i - 1] != '\\')) inStr = false;
      continue;
    }
    if (inChar) {
      if (c == '\'' && (i == 0 || text[i - 1] != '\\')) inChar = false;
      continue;
    }
    if (c == '"') {
      inStr = true;
    } else if (c == '\'') {
      inChar = true;
    } else if (c == ')') {
      ++parenDepth;
    } else if (c == '(') {
      if (parenDepth == 0) {
        openParenPos = i;
        break;
      }
      --parenDepth;
    } else if (c == ']') {
      ++bracketDepth;
    } else if (c == '[') {
      if (bracketDepth > 0) --bracketDepth;
    } else if (c == '}') {
      ++braceDepth;
    } else if (c == '{') {
      if (braceDepth > 0) --braceDepth;
      else break; // exited statement block
    } else if (c == ';') {
      break;
    } else if (c == ',' && parenDepth == 0 && bracketDepth == 0 && braceDepth == 0) {
      ++commaCount;
    }
  }

  if (openParenPos <= 0) {
    return;
  }

  // Extract function name immediately before '('.
  int nameEnd = openParenPos;
  while (nameEnd > 0 && text[nameEnd - 1].isSpace()) {
    --nameEnd;
  }
  int nameStart = nameEnd;
  while (nameStart > 0 && (text[nameStart - 1].isLetterOrNumber() ||
                           text[nameStart - 1] == '_' || text[nameStart - 1] == '@')) {
    --nameStart;
  }
  QString funcName = text.mid(nameStart, nameEnd - nameStart);
  if (funcName.isEmpty()) {
    return;
  }

  // Skip control keywords immediately (never trigger lookup on if/for/while/switch/return/etc.).
  static const QSet<QString> ctrlKeywords = {
    "if", "else", "for", "foreach", "while", "do", "switch", "return",
    "sizeof", "tagof", "defined", "assert", "sleep", "exit", "state", "case"
  };
  if (ctrlKeywords.contains(funcName)) {
    return;
  }

  // Don't show parameter hint on function definitions themselves (e.g. `stock showData(...)`).
  int preStart = nameStart;
  while (preStart > 0 && text[preStart - 1].isSpace()) {
    --preStart;
  }
  int kwStart = preStart;
  while (kwStart > 0 && (text[kwStart - 1].isLetterOrNumber() || text[kwStart - 1] == '_')) {
    --kwStart;
  }
  QString prevWord = text.mid(kwStart, preStart - kwStart);
  if (prevWord == "stock" || prevWord == "public" || prevWord == "forward" ||
      prevWord == "native" || prevWord == "__inline" || prevWord == "class" ||
      prevWord == "function") {
    return;
  }

  // Check if it's a method call (`receiver.funcName(`).
  QString receiverChain;
  int dotPos = -1;
  if (nameStart > 0 && text[nameStart - 1] == '.') {
    dotPos = nameStart - 1;
    int r = dotPos - 1;
    while (r >= 0 && text[r].isSpace()) --r;
    int rEnd = r + 1;
    int bd = 0, pd = 0;
    while (r >= 0) {
      QChar c = text[r];
      if (c == ']') ++bd;
      else if (c == '[') { if (bd > 0) --bd; else break; }
      else if (c == ')') ++pd;
      else if (c == '(') { if (pd > 0) --pd; else break; }
      else if (bd == 0 && pd == 0 && !c.isLetterOrNumber() && c != '_' && c != '@' && c != '.') break;
      --r;
    }
    receiverChain = text.mid(r + 1, rEnd - (r + 1)).trimmed();
  }

  QString sig = lookupSignature(funcName, receiverChain, text, dotPos);
  if (sig.isEmpty()) {
    return;
  }

  paramHint_ = new QLabel(editor);
  paramHint_->setTextFormat(Qt::RichText);
  paramHint_->setText(formatSignatureHtml(sig, commaCount, currentTheme_));
  paramHint_->setFont(editor->font());
  paramHint_->setStyleSheet(Theme::paramHintStyleSheet(currentTheme_));
  paramHint_->adjustSize();

  QRect cr = editor->cursorRect();
  int x = qMax(4, cr.left() + 50);
  if (x + paramHint_->width() > editor->viewport()->width() + 50) {
    x = qMax(4, editor->viewport()->width() + 50 - paramHint_->width());
  }
  int y = cr.top() - paramHint_->height() - 4;
  if (y < 4) {
    y = cr.bottom() + 4;
  }
  paramHint_->move(x, y);
  paramHint_->show();
}

void MainWindow::updateGhostTextFromPopup() {
  EditorWidget* editor = getCurrentEditor();
  if (!editor) {
    return;
  }
  QString chosen;
  if (popup_ && popup_->count() > 0) {
    int row = popup_->currentRow();
    if (row < 0) {
      row = 0;
    }
    QListWidgetItem* item = popup_->item(row);
    chosen = item->data(Qt::UserRole).toString();
    if (chosen.isEmpty()) {
      chosen = item->text();
    }
  } else {
    chosen = inlineSuggestionFull_;
  }

  if (chosen.isEmpty()) {
    editor->clearGhostText();
    return;
  }

  int pos = editor->textCursor().selectionStart();
  int start = dotCompletionActive_ ? dotReplaceStart_ : wordStart_;
  if (start < 0 || pos < start) {
    editor->clearGhostText();
    return;
  }

  QString typed = editor->toPlainText().mid(start, pos - start);
  inlineSuggestionFull_ = chosen;
  if (typed.isEmpty()) {
    editor->setGhostText(chosen);
  } else if (chosen.startsWith(typed, Qt::CaseInsensitive) && chosen.length() > typed.length()) {
    editor->setGhostText(chosen.mid(typed.length()));
  } else {
    editor->clearGhostText();
  }
}

void MainWindow::onPopupItemActivated(QListWidgetItem* item) {
  if (!popup_ || !item) {
    return;
  }
  popup_->setCurrentItem(item);
  replaceSuggestion();
}

void MainWindow::seedModernPawnSymbols() {
  static const QStringList modernSymbols = {
    "class", "interface", "extends", "implements", "virtual", "override",
    "async", "await", "Task",
    "constructor", "destructor", "private", "public",
    "this", "super", "delete", "namespace", "using", "__inline",
    "int", "float", "bool", "string", "json", "any", "void", "null",
    "owned", "borrowed", "mut", "move", "clone",
    "make", "append", "len", "cap", "copy",
    "json_push", "json_parse", "json_stringify", "json_type",
    "readFile", "writeFile", "readFileAsync", "writeFileAsync",
    "delay", "task_new", "task_resolved", "task_resolve",
    "task_reject", "task_is_done", "task_is_ok", "task_error"
  };
  for (const QString& sym : modernSymbols) {
    if (!predictions_.contains(sym)) {
      predictions_.insert(sym, { 1, 1 });
    }
  }

  // Built-in compiler function signatures for parameter hints & autocomplete.
  nativeSignatures_.insert("make", "make([]T, len, cap = len)");
  nativeSignatures_.insert("append", "append(slice, value)");
  nativeSignatures_.insert("len", "len(value): int");
  nativeSignatures_.insert("cap", "cap(slice): int");
  nativeSignatures_.insert("copy", "copy(dst, src): int");
  nativeSignatures_.insert("move", "move(value)");
  nativeSignatures_.insert("clone", "clone(value)");
  nativeSignatures_.insert("json_push", "json_push(array: json, value)");
  nativeSignatures_.insert("json_parse", "json_parse(raw: string): json");
  nativeSignatures_.insert("json_stringify", "json_stringify(value: json): string");
  nativeSignatures_.insert("json_type", "json_type(value: json): int");
  nativeSignatures_.insert("readFile", "readFile(path: string): string");
  nativeSignatures_.insert("writeFile", "writeFile(path: string, content): bool");
  nativeSignatures_.insert("readFileAsync", "readFileAsync(path: string): Task");
  nativeSignatures_.insert("writeFileAsync", "writeFileAsync(path: string, content): Task");
  nativeSignatures_.insert("delay", "delay(ms: int): Task");
  nativeSignatures_.insert("task_new", "task_new(): Task");
  nativeSignatures_.insert("task_resolved", "task_resolved(val): Task");
  nativeSignatures_.insert("task_resolve", "task_resolve(t: Task, val): bool");
  nativeSignatures_.insert("task_reject", "task_reject(t: Task, msg: string): bool");
  nativeSignatures_.insert("task_is_done", "task_is_done(t: Task): bool");
  nativeSignatures_.insert("task_is_ok", "task_is_ok(t: Task): bool");
  nativeSignatures_.insert("task_error", "task_error(t: Task): string");
}

int MainWindow::findMatchingBrace(const QString& text, int openBracePos) const {
  int depth = 0;
  bool inString = false;
  bool inChar = false;
  bool inLineComment = false;
  bool inBlockComment = false;
  bool escaped = false;

  for (int i = openBracePos; i < text.length(); ++i) {
    QChar c = text[i];
    if (inLineComment) {
      if (c == '\n') inLineComment = false;
      continue;
    }
    if (inBlockComment) {
      if (c == '*' && i + 1 < text.length() && text[i + 1] == '/') {
        inBlockComment = false;
        ++i;
      }
      continue;
    }
    if (inString) {
      if (escaped) {
        escaped = false;
      } else if (c == '\\') {
        escaped = true;
      } else if (c == '"') {
        inString = false;
      }
      continue;
    }
    if (inChar) {
      if (escaped) {
        escaped = false;
      } else if (c == '\\') {
        escaped = true;
      } else if (c == '\'') {
        inChar = false;
      }
      continue;
    }

    if (c == '/' && i + 1 < text.length()) {
      if (text[i + 1] == '/') {
        inLineComment = true;
        ++i;
        continue;
      } else if (text[i + 1] == '*') {
        inBlockComment = true;
        ++i;
        continue;
      }
    } else if (c == '"') {
      inString = true;
    } else if (c == '\'') {
      inChar = true;
    } else if (c == '{') {
      ++depth;
    } else if (c == '}') {
      --depth;
      if (depth == 0) {
        return i;
      }
    }
  }
  return -1;
}

void MainWindow::indexJsonObject(const QString& text, int openBracePos, const QString& prefix) {
  int closeBracePos = findMatchingBrace(text, openBracePos);
  if (closeBracePos < 0) {
    return;
  }

  int i = openBracePos + 1;
  while (i < closeBracePos) {
    while (i < closeBracePos && (text[i].isSpace() || text[i] == ',')) {
      ++i;
    }
    if (i >= closeBracePos) {
      break;
    }

    // Read key (either identifier or "string").
    QString key;
    if (text[i] == '"') {
      ++i;
      int start = i;
      while (i < closeBracePos && text[i] != '"') {
        if (text[i] == '\\') ++i;
        ++i;
      }
      key = text.mid(start, i - start);
      if (i < closeBracePos) ++i;
    } else if (text[i].isLetter() || text[i] == '_') {
      int start = i;
      while (i < closeBracePos && (text[i].isLetterOrNumber() || text[i] == '_')) {
        ++i;
      }
      key = text.mid(start, i - start);
    } else {
      ++i;
      continue;
    }

    while (i < closeBracePos && text[i].isSpace()) {
      ++i;
    }
    if (i >= closeBracePos || text[i] != ':') {
      continue;
    }
    ++i; // skip ':'
    while (i < closeBracePos && text[i].isSpace()) {
      ++i;
    }

    if (!key.isEmpty()) {
      jsonMembers_[prefix].insert(key);
    }

    if (i >= closeBracePos) {
      break;
    }

    QString childPrefix = prefix + "." + key;
    if (text[i] == '{') {
      indexJsonObject(text, i, childPrefix);
      int endObj = findMatchingBrace(text, i);
      i = (endObj >= 0) ? (endObj + 1) : closeBracePos;
    } else if (text[i] == '[') {
      // Skip array; if elements are objects, index object keys under childPrefix.
      int depth = 0;
      bool inStr = false;
      bool esc = false;
      while (i < closeBracePos) {
        QChar ch = text[i];
        if (inStr) {
          if (esc) esc = false;
          else if (ch == '\\') esc = true;
          else if (ch == '"') inStr = false;
        } else {
          if (ch == '"') inStr = true;
          else if (ch == '[') ++depth;
          else if (ch == ']') {
            --depth;
            if (depth == 0) {
              ++i;
              break;
            }
          } else if (ch == '{' && depth == 1) {
            indexJsonObject(text, i, childPrefix);
            int endObj = findMatchingBrace(text, i);
            if (endObj >= 0) {
              i = endObj;
            }
          }
        }
        ++i;
      }
    } else {
      // Skip scalar value until ',' or end of object.
      bool inStr = false;
      bool esc = false;
      int parenDepth = 0;
      while (i < closeBracePos) {
        QChar ch = text[i];
        if (inStr) {
          if (esc) esc = false;
          else if (ch == '\\') esc = true;
          else if (ch == '"') inStr = false;
        } else {
          if (ch == '"') inStr = true;
          else if (ch == '(') ++parenDepth;
          else if (ch == ')') --parenDepth;
          else if (ch == ',' && parenDepth <= 0) break;
        }
        ++i;
      }
    }
  }
}

void MainWindow::indexEnvContent(const QString& content, const QString& prefix) {
  QString normalized = content;
  normalized.replace("\r\n", "\n");
  normalized.replace("\\n", "\n");

  QStringList lines = normalized.split('\n', Qt::SkipEmptyParts);
  QRegularExpression keyRe("^\\s*(?:export\\s+)?([A-Za-z_][A-Za-z0-9_]*)\\s*=");
  for (const QString& line : lines) {
    QString trimmed = line.trimmed();
    if (trimmed.isEmpty() || trimmed.startsWith('#')) {
      continue;
    }
    QRegularExpressionMatch m = keyRe.match(trimmed);
    if (m.hasMatch()) {
      jsonMembers_[prefix].insert(m.captured(1));
    }
  }
}

void MainWindow::indexSourceCode(const QString& text, bool fromInclude, const QString& baseFilePath) {
  // 1a. Parse interface declarations: interface Name [extends Base1, Base2] { Method(...): Ret; }
  static const QRegularExpression ifaceRe("\\binterface\\s+([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s+extends\\s+([A-Za-z_@][A-Za-z0-9_@,\\s]*))?\\s*\\{");
  QRegularExpressionMatchIterator ifaceIt = ifaceRe.globalMatch(text);
  while (ifaceIt.hasNext()) {
    QRegularExpressionMatch m = ifaceIt.next();
    QString ifaceName = m.captured(1);
    QString basesStr = m.captured(2).trimmed();
    if (fromInclude) {
      includedSymbols_.insert(ifaceName);
    }
    if (!basesStr.isEmpty()) {
      QString firstBase = basesStr.split(',', Qt::SkipEmptyParts).first().trimmed();
      if (!firstBase.isEmpty()) {
        classParents_.insert(ifaceName, firstBase);
      }
    }
    classMembers_[ifaceName]; // ensure entry exists for type completion & dot access

    int openPos = m.capturedEnd() - 1;
    int closePos = findMatchingBrace(text, openPos);
    if (closePos < 0) continue;
    QString body = text.mid(openPos + 1, closePos - openPos - 1);

    static const QRegularExpression ifaceMethodRe("(?:^|[;\\n])\\s*(?:virtual\\s+)?([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\(([^)\\n]*)\\)\\s*(?::\\s*([A-Za-z_@][A-Za-z0-9_@]*(?:\\s*<[^>]*>)?))?\\s*;");
    QRegularExpressionMatchIterator imIt = ifaceMethodRe.globalMatch(body);
    while (imIt.hasNext()) {
      QRegularExpressionMatch mm = imIt.next();
      QString methodName = mm.captured(1);
      QString params = mm.captured(2).simplified();
      QString retType = mm.captured(3).simplified();
      MemberInfo info;
      info.name = methodName;
      info.type = retType;
      info.signature = retType.isEmpty()
        ? QString("%1(%2)").arg(methodName, params)
        : QString("%1(%2): %3").arg(methodName, params, retType);
      info.isMethod = true;
      classMembers_[ifaceName].insert(methodName, info);
    }
  }

  // 1b. Parse class declarations: class Name [extends Parent] [implements I1, I2] { ... }
  static const QRegularExpression classRe("\\bclass\\s+([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s+extends\\s+([A-Za-z_@][A-Za-z0-9_@]*))?(?:\\s+implements\\s+[A-Za-z_@][A-Za-z0-9_@,\\s]*)?\\s*\\{");
  QRegularExpressionMatchIterator classIt = classRe.globalMatch(text);
  while (classIt.hasNext()) {
    QRegularExpressionMatch m = classIt.next();
    QString className = m.captured(1);
    QString parentName = m.captured(2);
    if (fromInclude) {
      includedSymbols_.insert(className);
    }
    if (!parentName.isEmpty()) {
      classParents_.insert(className, parentName);
    }
    classMembers_[className]; // ensure entry exists

    int openPos = m.capturedEnd() - 1;
    int closePos = findMatchingBrace(text, openPos);
    if (closePos < 0) {
      continue;
    }

    // Extract top-level lines inside the class body (depth == 0).
    QString body = text.mid(openPos + 1, closePos - openPos - 1);
    QString topLevel;
    int depth = 0;
    bool inStr = false;
    bool esc = false;
    for (int i = 0; i < body.length(); ++i) {
      QChar c = body[i];
      if (inStr) {
        if (esc) esc = false;
        else if (c == '\\') esc = true;
        else if (c == '"') inStr = false;
        continue;
      }
      if (c == '"') {
        inStr = true;
      } else if (c == '{') {
        if (depth == 0) topLevel.append("{");
        ++depth;
      } else if (c == '}') {
        --depth;
        if (depth == 0) topLevel.append("}\n");
      } else if (depth == 0) {
        topLevel.append(c);
      }
    }

    // Methods inside class (including virtual / override / async modifiers).
    static const QRegularExpression methodRe("(?:^|[;}\\n])\\s*(?:(?:public|private|static|stock|virtual|override|async)\\s+)*([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\(([^)\\n]*)\\)\\s*(?::\\s*([A-Za-z_@][A-Za-z0-9_@]*(?:\\s*<[^>]*>)?))?\\s*\\{");
    QRegularExpressionMatchIterator methIt = methodRe.globalMatch(topLevel);
    while (methIt.hasNext()) {
      QRegularExpressionMatch mm = methIt.next();
      QString methodName = mm.captured(1);
      if (methodName == "constructor" || methodName == "destructor" ||
          methodName == "if" || methodName == "for" || methodName == "while" || methodName == "switch") {
        continue;
      }
      QString params = mm.captured(2).simplified();
      QString retType = mm.captured(3).simplified();
      MemberInfo info;
      info.name = methodName;
      info.type = retType;
      info.signature = retType.isEmpty()
        ? QString("%1(%2)").arg(methodName, params)
        : QString("%1(%2): %3").arg(methodName, params, retType);
      info.isMethod = true;
      classMembers_[className].insert(methodName, info);
    }

    // Fields inside class: [public|private|const] fieldName: TypeName
    static const QRegularExpression fieldRe("(?:^|[;}\\n])\\s*(?:public\\s+|private\\s+|const\\s+)?([A-Za-z_@][A-Za-z0-9_@]*)\\s*:\\s*([A-Za-z_@][A-Za-z0-9_@]*)");
    QRegularExpressionMatchIterator fieldIt = fieldRe.globalMatch(topLevel);
    while (fieldIt.hasNext()) {
      QRegularExpressionMatch fm = fieldIt.next();
      QString fieldName = fm.captured(1);
      QString fieldType = fm.captured(2);
      if (fieldName == "constructor" || fieldName == "destructor" ||
          fieldName == "public" || fieldName == "private") {
        continue;
      }
      if (!classMembers_[className].contains(fieldName)) {
        MemberInfo info;
        info.name = fieldName;
        info.type = fieldType;
        info.isMethod = false;
        classMembers_[className].insert(fieldName, info);
      }
    }
  }

  // 2. Parse namespaces: namespace Name { ... }
  static const QRegularExpression nsRe("\\bnamespace\\s+([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\{");
  QRegularExpressionMatchIterator nsIt = nsRe.globalMatch(text);
  while (nsIt.hasNext()) {
    QRegularExpressionMatch m = nsIt.next();
    QString nsName = m.captured(1);
    if (fromInclude) {
      includedSymbols_.insert(nsName);
    }
    int openPos = m.capturedEnd() - 1;
    int closePos = findMatchingBrace(text, openPos);
    if (closePos < 0) {
      continue;
    }
    QString body = text.mid(openPos + 1, closePos - openPos - 1);
    static const QRegularExpression declRe("\\b(?:stock|public|const|new|class|interface|forward|native)\\s+(?:[A-Za-z_@][A-Za-z0-9_@]*:)?([A-Za-z_@][A-Za-z0-9_@]*)");
    QRegularExpressionMatchIterator declIt = declRe.globalMatch(body);
    while (declIt.hasNext()) {
      QString memberName = declIt.next().captured(1);
      namespaceMembers_[nsName].insert(memberName);
      if (fromInclude) {
        includedSymbols_.insert(memberName);
      }
    }
  }

  // 3. Parse typed variables & parameters: name: TypeName[<owned|borrowed...>]
  static const QSet<QString> builtinTypes = {
    "int", "float", "bool", "string", "json", "any", "Task", "Float"
  };
  static const QRegularExpression varRe("\\b(?:new\\s+|static\\s+|const\\s+)?([A-Za-z_@][A-Za-z0-9_@]*)\\s*:\\s*([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s*<[^>]*>)?");
  QRegularExpressionMatchIterator varIt = varRe.globalMatch(text);
  while (varIt.hasNext()) {
    QRegularExpressionMatch m = varIt.next();
    QString varName = m.captured(1);
    QString typeName = m.captured(2);
    if (varName == "case" || varName == "default" || varName == "return" ||
        varName == "public" || varName == "private") {
      continue;
    }
    if (builtinTypes.contains(typeName) || classMembers_.contains(typeName) ||
        (!typeName.isEmpty() && typeName[0].isUpper())) {
      varTypes_.insert(varName, typeName);
      if (fromInclude) {
        includedSymbols_.insert(varName);
      }
    }
  }

  // 3b. Parse untyped `new var = new ClassName(...)` instantiations.
  static const QRegularExpression newObjRe("\\b(?:new|static)\\s+([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s*:\\s*[A-Za-z_@][A-Za-z0-9_@]*(?:\\s*<[^>]*>)?)?\\s*=\\s*new\\s+([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\(");
  QRegularExpressionMatchIterator newObjIt = newObjRe.globalMatch(text);
  while (newObjIt.hasNext()) {
    QRegularExpressionMatch m = newObjIt.next();
    varTypes_.insert(m.captured(1), m.captured(2));
    if (fromInclude) {
      includedSymbols_.insert(m.captured(1));
    }
  }

  // 3c. Parse variable aliases, borrows, moves, clones, and assignments:
  static const QRegularExpression aliasRe(
    "(?:^|[;}\\n])\\s*(?:(?:new|static|const)\\s+)?([A-Za-z_@][A-Za-z0-9_@]*)"
    "(?:\\s*:\\s*[A-Za-z_@][A-Za-z0-9_@]*(?:\\s*<[^>]*>)?)?"
    "\\s*=\\s*(?:&\\s*mut\\s+|(?:move|clone)\\s*\\(\\s*)?"
    "([A-Za-z_@][A-Za-z0-9_@]*(?:\\s*\\[[^\\]]*\\])?(?:\\.[A-Za-z_@][A-Za-z0-9_@]*(?:\\s*\\[[^\\]]*\\])?)*)"
    "\\s*\\)?\\s*(?:;|\\r?\\n|$)");
  static const QRegularExpression aliasBracketStrip("\\s*\\[[^\\]]*\\]");
  static const QSet<QString> nonAliasValues = {
    "true", "false", "null", "new", "return", "delete"
  };
  QRegularExpressionMatchIterator aliasIt = aliasRe.globalMatch(text);
  while (aliasIt.hasNext()) {
    QRegularExpressionMatch m = aliasIt.next();
    QString lhs = m.captured(1);
    QString rhs = m.captured(2);
    rhs.remove(aliasBracketStrip);
    if (lhs.isEmpty() || rhs.isEmpty() || lhs == rhs || nonAliasValues.contains(rhs)) {
      continue;
    }
    varAliases_.insert(lhs, rhs);
    if (fromInclude) {
      includedSymbols_.insert(lhs);
    }
  }

  // 4. Parse JSON object literals:
  //    new varName: json[<...>] = { ... }
  //    new varName: json[<...>] { ... }  (without '=')
  //    varName = { ... } (when varName is typed as json)
  static const QRegularExpression jsonRe("\\b([A-Za-z_@][A-Za-z0-9_@]*)\\s*:\\s*json(?:\\s*<[^>]*>)?\\s*(?:=\\s*)?\\{");
  QRegularExpressionMatchIterator jsonIt = jsonRe.globalMatch(text);
  while (jsonIt.hasNext()) {
    QRegularExpressionMatch m = jsonIt.next();
    QString varName = m.captured(1);
    int openPos = m.capturedEnd() - 1;
    indexJsonObject(text, openPos, varName);
    if (fromInclude) {
      includedSymbols_.insert(varName);
    }
  }
  static const QRegularExpression jsonAssignRe("(?:^|[;}\\n])\\s*([A-Za-z_@][A-Za-z0-9_@]*)\\s*=\\s*\\{");
  QRegularExpressionMatchIterator jsonAssignIt = jsonAssignRe.globalMatch(text);
  while (jsonAssignIt.hasNext()) {
    QRegularExpressionMatch m = jsonAssignIt.next();
    QString varName = m.captured(1);
    if (varTypes_.value(varName) == "json") {
      int openPos = m.capturedEnd() - 1;
      indexJsonObject(text, openPos, varName);
    }
  }

  // 4b. Track writeFile("file.json", payloadVar) and writeFile(".env", "KEY=VAL\n...")
  // so readFile(...) can infer schema even before the file exists on disk.
  QHash<QString, QString> fileWriters;
  QRegularExpression writeFileRe("\\bwriteFile\\s*\\(\\s*\"([^\"\\r\\n]+)\"\\s*,\\s*([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\)");
  QRegularExpressionMatchIterator wfIt = writeFileRe.globalMatch(text);
  while (wfIt.hasNext()) {
    QRegularExpressionMatch wm = wfIt.next();
    QString pathKey = wm.captured(1).trimmed().replace('\\', '/').toLower();
    fileWriters.insert(pathKey, wm.captured(2));
  }

  QHash<QString, QString> fileLiteralWriters;
  QRegularExpression writeLitRe("\\bwriteFile\\s*\\(\\s*\"([^\"\\r\\n]+)\"\\s*,\\s*\"((?:[^\"\\\\]|\\\\.)*)\"\\s*\\)");
  QRegularExpressionMatchIterator wlIt = writeLitRe.globalMatch(text);
  while (wlIt.hasNext()) {
    QRegularExpressionMatch wm = wlIt.next();
    QString pathKey = wm.captured(1).trimmed().replace('\\', '/').toLower();
    fileLiteralWriters.insert(pathKey, wm.captured(2));
  }

  // 4c. Infer JSON / .env structure from readFile("data.json") / readFile(".env"):
  //   new jsonData: json = readFile("data.json");
  //   new env: json = readFile(".env");
  //   new env = readFile(".env");
  static const QRegularExpression readFileRe(
    "(?:^|[;}\\n])\\s*(?:(?:new|static|const)\\s+)?([A-Za-z_@][A-Za-z0-9_@]*)"
    "(?:\\s*:\\s*([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s*<[^>]*>)?)?"
    "\\s*=\\s*(?:await\\s+)?(?:json_parse\\s*\\(\\s*)?readFile(?:Async)?\\s*\\(\\s*\"([^\"\\r\\n]+)\"\\s*\\)");
  QRegularExpressionMatchIterator rfIt = readFileRe.globalMatch(text);
  while (rfIt.hasNext()) {
    QRegularExpressionMatch rm = rfIt.next();
    QString varName = rm.captured(1);
    QString explicitType = rm.captured(2);
    QString filePathArg = rm.captured(3).trimmed();
    QString lowerBase = QFileInfo(filePathArg).fileName().toLower();
    bool isEnvFile = (lowerBase == ".env" || lowerBase.startsWith(".env.") || lowerBase.endsWith(".env"));
    bool isJsonTarget = (explicitType == "json") ||
                        (varTypes_.value(varName) == "json") ||
                        filePathArg.endsWith(".json", Qt::CaseInsensitive) ||
                        isEnvFile;
    if (!isJsonTarget) {
      continue;
    }

    varTypes_.insert(varName, "json");
    if (fromInclude) {
      includedSymbols_.insert(varName);
    }

    QString resolved = resolveDataFilePath(filePathArg, baseFilePath);
    if (!resolved.isEmpty()) {
      QString fileContent = readIncludeCached(resolved);
      QString trimmed = fileContent.trimmed();
      if (isEnvFile || (!trimmed.startsWith('{') && !trimmed.startsWith('[') && trimmed.contains('='))) {
        indexEnvContent(fileContent, varName);
      } else {
        int firstBrace = fileContent.indexOf('{');
        int firstBracket = fileContent.indexOf('[');
        if (firstBrace >= 0 && (firstBracket < 0 || firstBrace < firstBracket)) {
          indexJsonObject(fileContent, firstBrace, varName);
        } else if (firstBracket >= 0) {
          int objPos = fileContent.indexOf('{', firstBracket);
          if (objPos >= 0) {
            indexJsonObject(fileContent, objPos, varName);
          }
        }
      }
    }

    // Fallback: infer from writeFile("...", payloadVar) or writeFile(".env", "KEY=VAL\n...") in code.
    QString pathKey = filePathArg;
    pathKey.replace('\\', '/');
    pathKey = pathKey.toLower();
    if (fileWriters.contains(pathKey)) {
      varAliases_.insert(varName, fileWriters.value(pathKey));
    } else if (fileLiteralWriters.contains(pathKey)) {
      QString lit = fileLiteralWriters.value(pathKey);
      if (isEnvFile || lit.contains('=')) {
        indexEnvContent(lit, varName);
      }
    }
  }

  // 5. Parse user-defined function signatures (stock, public, forward, native, __inline, plain functions).
  static const QSet<QString> nonFuncKeywords = {
    "if", "else", "for", "foreach", "while", "switch", "return", "assert",
    "sizeof", "tagof", "defined", "constructor", "destructor", "catch"
  };
  static const QRegularExpression funcSigRe("(?:^|[;}\\n])\\s*(?:(?:stock|public|forward|static|native|private|async|__inline)\\s+)*(?:([A-Za-z_@][A-Za-z0-9_@]*)\\s*:\\s*)?([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\(([^)\\n]*)\\)(?:\\s*:\\s*([A-Za-z_@][A-Za-z0-9_@]*(?:\\s*<[^>]*>)?))?\\s*(?:\\{|;)");
  QRegularExpressionMatchIterator funcIt = funcSigRe.globalMatch(text);
  while (funcIt.hasNext()) {
    QRegularExpressionMatch fm = funcIt.next();
    QString tagPrefix = fm.captured(1).simplified();
    QString funcName = fm.captured(2);
    if (nonFuncKeywords.contains(funcName)) {
      continue;
    }
    QString params = fm.captured(3).simplified();
    QString retType = fm.captured(4).simplified();
    QString sig;
    if (!retType.isEmpty()) {
      sig = QString("%1(%2): %3").arg(funcName, params, retType);
    } else if (!tagPrefix.isEmpty()) {
      sig = QString("%1:%2(%3)").arg(tagPrefix, funcName, params);
    } else {
      sig = QString("%1(%2)").arg(funcName, params);
    }
    functionSignatures_.insert(funcName, sig);
    if (fromInclude) {
      includedSymbols_.insert(funcName);
    }
  }

  // 5b. For included files, also collect #define macros, global variables, and enum entries for autocomplete.
  if (fromInclude) {
    QRegularExpression defRe("^\\s*#define\\s+([A-Za-z_@][A-Za-z0-9_@]*)", QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator defIt = defRe.globalMatch(text);
    while (defIt.hasNext()) {
      includedSymbols_.insert(defIt.next().captured(1));
    }

    QRegularExpression globalVarRe("(?:^|[;}\\n])\\s*(?:new|const|static)\\s+(?:[A-Za-z_@][A-Za-z0-9_@]*:)?([A-Za-z_@][A-Za-z0-9_@]*)");
    QRegularExpressionMatchIterator gvIt = globalVarRe.globalMatch(text);
    while (gvIt.hasNext()) {
      includedSymbols_.insert(gvIt.next().captured(1));
    }

    QRegularExpression enumRe("\\benum\\s*(?:([A-Za-z_@][A-Za-z0-9_@]*)\\s*)?\\{");
    QRegularExpressionMatchIterator enIt = enumRe.globalMatch(text);
    while (enIt.hasNext()) {
      QRegularExpressionMatch em = enIt.next();
      if (!em.captured(1).isEmpty()) {
        includedSymbols_.insert(em.captured(1));
      }
      int openPos = em.capturedEnd() - 1;
      int closePos = findMatchingBrace(text, openPos);
      if (closePos > openPos) {
        QString body = text.mid(openPos + 1, closePos - openPos - 1);
        QRegularExpression entryRe("\\b(?:[A-Za-z_@][A-Za-z0-9_@]*:)?([A-Za-z_@][A-Za-z0-9_@]{2,})");
        QRegularExpressionMatchIterator entIt = entryRe.globalMatch(body);
        while (entIt.hasNext()) {
          includedSymbols_.insert(entIt.next().captured(1));
        }
      }
    }
  }

  // 6. Record observed dot chains (e.g. order.customer.name, config.service) as fallback.
  QRegularExpression dotRe("\\b([A-Za-z_@][A-Za-z0-9_@]*(?:\\s*\\[[^\\]]*\\])?(?:\\.[A-Za-z_@][A-Za-z0-9_@]*(?:\\s*\\[[^\\]]*\\])?)*)\\.([A-Za-z_@][A-Za-z0-9_@]*)");
  QRegularExpression bracketStrip("\\s*\\[[^\\]]*\\]");
  QRegularExpressionMatchIterator dotIt = dotRe.globalMatch(text);
  while (dotIt.hasNext()) {
    QRegularExpressionMatch m = dotIt.next();
    QString receiver = m.captured(1);
    QString member = m.captured(2);
    receiver.remove(bracketStrip);
    dotHistory_[receiver].insert(member);
    int lastDot = receiver.lastIndexOf('.');
    if (lastDot >= 0) {
      dotHistory_[receiver.mid(lastDot + 1)].insert(member);
    }
  }
}

QString MainWindow::resolveDataFilePath(const QString& relPath, const QString& baseFilePath) const {
  QString clean = relPath.trimmed();
  clean.replace('\\', '/');
  if (clean.isEmpty()) {
    return QString();
  }

  if (QFileInfo(clean).isAbsolute()) {
    QFileInfo fi(clean);
    return (fi.exists() && fi.isFile()) ? QDir::cleanPath(fi.absoluteFilePath()) : QString();
  }

  QStringList searchDirs;
  QString projectRoot = ui_->projectExplorer->rootPath();
  QString baseDir = baseFilePath.isEmpty() ? QString() : QFileInfo(baseFilePath).absolutePath();
  QString appDir = QCoreApplication::applicationDirPath();

  // SA-MP / open.mp fopen/readFile defaults to scriptfiles/, plus check relative to file & project root.
  if (!projectRoot.isEmpty()) {
    searchDirs << QDir(projectRoot).filePath("scriptfiles");
    searchDirs << projectRoot;
  }
  if (!baseDir.isEmpty()) {
    searchDirs << QDir(baseDir).filePath("../scriptfiles");
    searchDirs << baseDir;
  }
  searchDirs << QDir(appDir).filePath("../scriptfiles");
  searchDirs << QDir::current().filePath("scriptfiles");
  searchDirs << QDir::currentPath();

  for (const QString& dir : searchDirs) {
    if (dir.isEmpty()) continue;
    QFileInfo fi(QDir(dir).filePath(clean));
    if (fi.exists() && fi.isFile()) {
      return QDir::cleanPath(fi.absoluteFilePath());
    }
  }
  return QString();
}

QString MainWindow::resolveIncludePath(const QString& includeName, bool isAngled, const QString& baseFilePath) const {
  QString cleanName = includeName.trimmed();
  cleanName.replace('\\', '/');
  if (cleanName.isEmpty()) {
    return QString();
  }

  QStringList searchDirs;
  QString baseDir;
  if (!baseFilePath.isEmpty()) {
    QFileInfo baseInfo(baseFilePath);
    baseDir = baseInfo.absolutePath();
  }
  QString appIncludeDir = QDir(QCoreApplication::applicationDirPath()).filePath("include");
  QString cwdIncludeDir = QDir::current().filePath("include");
  QString projectRoot = ui_->projectExplorer->rootPath();

  if (!isAngled) {
    // #include "file" searches relative to including file first, then project root, then include dirs.
    if (!baseDir.isEmpty()) searchDirs << baseDir;
    if (!projectRoot.isEmpty()) {
      searchDirs << projectRoot;
      searchDirs << QDir(projectRoot).filePath("include");
      searchDirs << QDir(projectRoot).filePath("gamemodes");
      searchDirs << QDir(projectRoot).filePath("qawno/include");
    }
    searchDirs << cwdIncludeDir << appIncludeDir;
  } else {
    // #include <file> searches include directories first, then project root and including file dir.
    searchDirs << cwdIncludeDir << appIncludeDir;
    if (!projectRoot.isEmpty()) {
      searchDirs << QDir(projectRoot).filePath("qawno/include");
      searchDirs << QDir(projectRoot).filePath("include");
      searchDirs << projectRoot;
    }
    if (!baseFilePath.isEmpty()) {
      QFileInfo baseInfo(baseFilePath);
      searchDirs << QDir(baseInfo.absolutePath()).filePath(baseInfo.completeBaseName());
      searchDirs << baseDir;
    }
  }

  static const QStringList exts = { "", ".inc", ".pwn", ".p", ".pawn" };

  // Also check if includeName itself is an absolute path.
  if (QFileInfo(cleanName).isAbsolute()) {
    for (const QString& ext : exts) {
      QFileInfo fi(cleanName + ext);
      if (fi.exists() && fi.isFile()) {
        return QDir::cleanPath(fi.absoluteFilePath());
      }
    }
  }

  for (const QString& dir : searchDirs) {
    if (dir.isEmpty()) continue;
    QDir d(dir);
    for (const QString& ext : exts) {
      QString candidate = d.filePath(cleanName + ext);
      QFileInfo fi(candidate);
      if (fi.exists() && fi.isFile()) {
        return QDir::cleanPath(fi.absoluteFilePath());
      }
    }
  }
  return QString();
}

QString MainWindow::readIncludeCached(const QString& absolutePath) {
  // If this file is currently open in a tab, return its live editor text.
  QFileInfo targetInfo(absolutePath);
  for (int i = 0; i < fileNames_.count() && i < editors_.count(); ++i) {
    if (!fileNames_[i].isEmpty() && QFileInfo(fileNames_[i]) == targetInfo) {
      return editors_[i]->toPlainText();
    }
  }

  QDateTime mtime = targetInfo.lastModified();
  auto it = includeFileCache_.constFind(absolutePath);
  if (it != includeFileCache_.constEnd() && it.value().lastModified == mtime) {
    return it.value().content;
  }

  QFile f(absolutePath);
  if (!f.open(QIODevice::ReadOnly)) {
    return QString();
  }
  QTextStream in(&f);
  in.setCodec(QTextCodec::codecForName("Windows-1251"));
  QString content = in.readAll();
  f.close();

  CachedInclude entry;
  entry.lastModified = mtime;
  entry.content = content;
  includeFileCache_.insert(absolutePath, entry);
  return content;
}

void MainWindow::indexIncludesFor(const QString& text, const QString& baseFilePath, QSet<QString>& visited, int depth) {
  if (depth > 4 || visited.size() > 40) {
    return;
  }

  QRegularExpression incRe("^\\s*#(?:try)?include\\s*([\"<])([^\"<>\\r\\n]+)[\">]", QRegularExpression::MultilineOption);
  QRegularExpressionMatchIterator it = incRe.globalMatch(text);
  while (it.hasNext() && visited.size() <= 40) {
    QRegularExpressionMatch m = it.next();
    bool isAngled = (m.captured(1) == "<");
    QString incName = m.captured(2);
    // Skip heavy macro libraries (YSI) whose natives/macros are huge and slow to regex-scan.
    if (isAngled && (incName.startsWith("YSI_", Qt::CaseInsensitive) ||
                     incName.startsWith("YSI\\", Qt::CaseInsensitive) ||
                     incName.startsWith("YSI/", Qt::CaseInsensitive))) {
      continue;
    }
    QString resolved = resolveIncludePath(incName, isAngled, baseFilePath);
    if (resolved.isEmpty()) {
      continue;
    }
    QFileInfo fi(resolved);
    if (fi.size() > 150 * 1024) {
      continue; // Skip oversized library headers (>150 KB); their natives come from loadNativeList().
    }
    QString key = resolved.toLower();
    if (visited.contains(key)) {
      continue;
    }
    visited.insert(key);

    QString content = readIncludeCached(resolved);
    if (content.isEmpty()) {
      continue;
    }

    // Recursively index nested includes first so base definitions are available.
    indexIncludesFor(content, resolved, visited, depth + 1);
    indexSourceCode(content, true, resolved);
  }
}

QString MainWindow::resolveExpressionType(const QString& chain) const {
  QStringList parts = chain.split('.', Qt::SkipEmptyParts);
  if (parts.isEmpty()) {
    return QString();
  }

  QString currentType;
  if (varTypes_.contains(parts[0])) {
    currentType = varTypes_.value(parts[0]);
  } else if (classMembers_.contains(parts[0])) {
    currentType = parts[0];
  }

  for (int p = 1; p < parts.size() && !currentType.isEmpty(); ++p) {
    QString walk = currentType;
    QString nextType;
    QSet<QString> visited;
    while (!walk.isEmpty() && !visited.contains(walk)) {
      visited.insert(walk);
      if (classMembers_.contains(walk) && classMembers_[walk].contains(parts[p])) {
        nextType = classMembers_[walk][parts[p]].type;
        break;
      }
      walk = classParents_.value(walk);
    }
    currentType = nextType;
  }
  return currentType;
}

void MainWindow::propagateAliases() {
  // Fixed-point propagation for borrowed/moved/cloned/assigned aliases (JSON, OOP classes, and other types).
  for (int pass = 0; pass < 6; ++pass) {
    bool changed = false;
    for (auto it = varAliases_.constBegin(); it != varAliases_.constEnd(); ++it) {
      const QString& alias = it.key();
      const QString& sourceChain = it.value();

      // 1. Propagate resolved type if alias has no explicit type (or is `any`).
      QString srcType = resolveExpressionType(sourceChain);
      if (!srcType.isEmpty() && (!varTypes_.contains(alias) || varTypes_.value(alias) == "any")) {
        varTypes_.insert(alias, srcType);
        changed = true;
      }

      // 2. Propagate JSON object structure (including nested paths like sourceChain.customer -> alias.customer).
      QString srcPrefix = sourceChain + ".";
      QList<QString> jsonKeys = jsonMembers_.keys();
      for (const QString& k : jsonKeys) {
        if (k == sourceChain) {
          int before = jsonMembers_[alias].size();
          jsonMembers_[alias].unite(jsonMembers_.value(k));
          if (jsonMembers_[alias].size() != before) changed = true;
        } else if (k.startsWith(srcPrefix)) {
          QString targetKey = alias + k.mid(sourceChain.length());
          int before = jsonMembers_[targetKey].size();
          jsonMembers_[targetKey].unite(jsonMembers_.value(k));
          if (jsonMembers_[targetKey].size() != before) changed = true;
        }
      }

      // 3. Propagate observed dot-operator history.
      QList<QString> dotKeys = dotHistory_.keys();
      for (const QString& k : dotKeys) {
        if (k == sourceChain) {
          int before = dotHistory_[alias].size();
          dotHistory_[alias].unite(dotHistory_.value(k));
          if (dotHistory_[alias].size() != before) changed = true;
        } else if (k.startsWith(srcPrefix)) {
          QString targetKey = alias + k.mid(sourceChain.length());
          int before = dotHistory_[targetKey].size();
          dotHistory_[targetKey].unite(dotHistory_.value(k));
          if (dotHistory_[targetKey].size() != before) changed = true;
        }
      }
    }
    if (!changed) {
      break;
    }
  }
}

void MainWindow::rebuildCodeIndex() {
  functionSignatures_.clear();
  classParents_.clear();
  classMembers_.clear();
  varTypes_.clear();
  varAliases_.clear();
  jsonMembers_.clear();
  namespaceMembers_.clear();
  dotHistory_.clear();
  includedSymbols_.clear();

  QSet<QString> visitedIncludes;
  for (int i = 0; i < editors_.count(); ++i) {
    if (i < fileNames_.count() && !fileNames_[i].isEmpty()) {
      visitedIncludes.insert(QDir::cleanPath(QFileInfo(fileNames_[i]).absoluteFilePath()).toLower());
    }
  }

  // First index all #include / #tryinclude files referenced by open tabs.
  for (int i = 0; i < editors_.count(); ++i) {
    if (editors_[i]) {
      QString basePath = (i < fileNames_.count()) ? fileNames_[i] : QString();
      indexIncludesFor(editors_[i]->toPlainText(), basePath, visitedIncludes, 0);
    }
  }

  // Then index all open tabs (takes precedence over included files if edited).
  for (int i = 0; i < editors_.count(); ++i) {
    if (editors_[i]) {
      QString basePath = (i < fileNames_.count()) ? fileNames_[i] : QString();
      indexSourceCode(editors_[i]->toPlainText(), false, basePath);
    }
  }

  // Propagate types, JSON keys, and member info through borrowed/moved/cloned/assigned variables.
  propagateAliases();
  syncKnownSymbolsToEditors();
}

void MainWindow::syncKnownSymbolsToEditors() {
  QSet<QString> allKnown;
  allKnown.reserve(predictions_.size() + includedSymbols_.size() + functionSignatures_.size() + nativeSignatures_.size());
  for (auto it = predictions_.constBegin(); it != predictions_.constEnd(); ++it) {
    allKnown.insert(it.key());
  }
  allKnown.unite(includedSymbols_);
  for (auto it = functionSignatures_.constBegin(); it != functionSignatures_.constEnd(); ++it) {
    allKnown.insert(it.key());
  }
  for (auto it = nativeSignatures_.constBegin(); it != nativeSignatures_.constEnd(); ++it) {
    allKnown.insert(it.key());
  }
  for (auto it = classMembers_.constBegin(); it != classMembers_.constEnd(); ++it) {
    allKnown.insert(it.key());
  }
  for (auto it = namespaceMembers_.constBegin(); it != namespaceMembers_.constEnd(); ++it) {
    allKnown.insert(it.key());
  }
  for (auto it = varTypes_.constBegin(); it != varTypes_.constEnd(); ++it) {
    allKnown.insert(it.key());
  }

  for (EditorWidget* ed : editors_) {
    if (ed) {
      ed->setKnownSymbols(allKnown);
    }
  }
}

QString MainWindow::findEnclosingClass(const QString& text, int pos) const {
  static const QRegularExpression classRe("\\bclass\\s+([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s+extends\\s+[A-Za-z_@][A-Za-z0-9_@]*)?(?:\\s+implements\\s+[A-Za-z_@][A-Za-z0-9_@,\\s]*)?\\s*\\{");
  QRegularExpressionMatchIterator it = classRe.globalMatch(text);
  QString enclosing;
  while (it.hasNext()) {
    QRegularExpressionMatch m = it.next();
    int openPos = m.capturedEnd() - 1;
    if (openPos >= pos) {
      break;
    }
    int closePos = findMatchingBrace(text, openPos);
    if (closePos < 0 || pos <= closePos) {
      enclosing = m.captured(1);
    }
  }
  return enclosing;
}

QStringList MainWindow::resolveDotMembers(const QString& text, int dotPos) {
  // Walk backwards from dotPos - 1 to extract the receiver chain (e.g. "cart.product", "order.items[0]", "this").
  int i = dotPos - 1;
  while (i >= 0 && text[i].isSpace()) {
    --i;
  }
  int end = i + 1;
  int bracketDepth = 0;
  int parenDepth = 0;
  while (i >= 0) {
    QChar c = text[i];
    if (c == ']') {
      ++bracketDepth;
    } else if (c == '[') {
      if (bracketDepth > 0) --bracketDepth;
      else break;
    } else if (c == ')') {
      ++parenDepth;
    } else if (c == '(') {
      if (parenDepth > 0) --parenDepth;
      else break;
    } else if (bracketDepth == 0 && parenDepth == 0) {
      if (!c.isLetterOrNumber() && c != '_' && c != '@' && c != '.') {
        break;
      }
    }
    --i;
  }
  QString chain = text.mid(i + 1, end - (i + 1)).trimmed();
  if (chain.isEmpty()) {
    return QStringList();
  }

  // Strip [...] and (...) from receiver segments.
  QString cleanChain = chain;
  cleanChain.remove(QRegularExpression("\\[[^\\]]*\\]"));
  cleanChain.remove(QRegularExpression("\\([^)]*\\)"));

  QStringList parts = cleanChain.split('.', Qt::SkipEmptyParts);
  if (parts.isEmpty()) {
    return QStringList();
  }

  QSet<QString> results;

  // 1. Resolve OOP class type across the chain (including `this`, `super`, `extends`, and `interface`).
  QString currentType;
  if (parts[0] == "this") {
    currentType = findEnclosingClass(text, dotPos);
  } else if (parts[0] == "super") {
    QString enc = findEnclosingClass(text, dotPos);
    if (!enc.isEmpty()) {
      currentType = classParents_.value(enc);
    }
  } else if (varTypes_.contains(parts[0])) {
    currentType = varTypes_.value(parts[0]);
  } else if (classMembers_.contains(parts[0])) {
    currentType = parts[0];
  }

  for (int p = 1; p < parts.size() && !currentType.isEmpty(); ++p) {
    QString lookupType = currentType;
    QString nextType;
    QSet<QString> visited;
    while (!lookupType.isEmpty() && !visited.contains(lookupType)) {
      visited.insert(lookupType);
      if (classMembers_.contains(lookupType) && classMembers_[lookupType].contains(parts[p])) {
        nextType = classMembers_[lookupType][parts[p]].type;
        break;
      }
      lookupType = classParents_.value(lookupType);
    }
    currentType = nextType;
  }

  if (!currentType.isEmpty() && classMembers_.contains(currentType)) {
    QString walk = currentType;
    QSet<QString> visited;
    while (!walk.isEmpty() && !visited.contains(walk)) {
      visited.insert(walk);
      const auto& members = classMembers_[walk];
      for (auto it = members.constBegin(); it != members.constEnd(); ++it) {
        results.insert(it.key());
      }
      walk = classParents_.value(walk);
    }
  }

  // 2. Resolve JSON keys for this chain.
  if (jsonMembers_.contains(cleanChain)) {
    results.unite(jsonMembers_.value(cleanChain));
  }

  // 3. Fallback: observed dot-operator members for this chain / receiver.
  if (dotHistory_.contains(cleanChain)) {
    results.unite(dotHistory_.value(cleanChain));
  }
  if (results.isEmpty() && dotHistory_.contains(parts.last())) {
    results.unite(dotHistory_.value(parts.last()));
  }

  QStringList list = results.values();
  list.sort(Qt::CaseInsensitive);
  return list;
}

QStringList MainWindow::resolveNamespaceMembers(const QString& text, int colonPos) {
  // colonPos points to the second ':' of "::".
  int i = colonPos - 2;
  while (i >= 0 && text[i].isSpace()) {
    --i;
  }
  int end = i + 1;
  while (i >= 0 && (text[i].isLetterOrNumber() || text[i] == '_' || text[i] == '@')) {
    --i;
  }
  QString nsName = text.mid(i + 1, end - (i + 1));
  if (nsName.isEmpty() || !namespaceMembers_.contains(nsName)) {
    return QStringList();
  }
  QStringList list = namespaceMembers_.value(nsName).values();
  list.sort(Qt::CaseInsensitive);
  return list;
}

QStringList MainWindow::resolveIncludeCompletions(const QString& typedPath, bool isAngled) const {
  QString norm = typedPath;
  norm.replace('\\', '/');

  int lastSlash = norm.lastIndexOf('/');
  QString dirPart = (lastSlash >= 0) ? norm.left(lastSlash + 1) : QString();
  QString filterPart = (lastSlash >= 0) ? norm.mid(lastSlash + 1) : norm;

  bool isRelative = !isAngled || norm.startsWith("./") || norm.startsWith("../");

  QStringList dirsToScan;
  QSet<QString> seenDirs;
  auto addScanDir = [&](const QString& d) {
    if (d.isEmpty()) return;
    QDir dir(d);
    if (!dir.exists()) return;
    QString canonical = QDir::cleanPath(dir.absolutePath()).toLower();
    if (!seenDirs.contains(canonical)) {
      seenDirs.insert(canonical);
      dirsToScan.append(dir.absolutePath());
    }
  };

  QString currentFilePath = getCurrentName();
  QString currentDir;
  if (!currentFilePath.isEmpty()) {
    currentDir = QFileInfo(currentFilePath).absolutePath();
  } else if (!ui_->projectExplorer->rootPath().isEmpty()) {
    currentDir = ui_->projectExplorer->rootPath();
  } else {
    currentDir = QDir::currentPath();
  }

  if (isRelative) {
    addScanDir(QDir(currentDir).filePath(dirPart));
  } else {
    QString appInc = QDir(QCoreApplication::applicationDirPath()).filePath("include");
    QString cwdInc = QDir::current().filePath("include");
    QString projRoot = ui_->projectExplorer->rootPath();

    addScanDir(QDir(cwdInc).filePath(dirPart));
    addScanDir(QDir(appInc).filePath(dirPart));
    if (!projRoot.isEmpty()) {
      addScanDir(QDir(QDir(projRoot).filePath("include")).filePath(dirPart));
      addScanDir(QDir(QDir(projRoot).filePath("qawno/include")).filePath(dirPart));
    }
  }

  static const QSet<QString> validExts = { "inc", "pwn", "p", "pawn" };
  QString currentCanonical = currentFilePath.isEmpty()
    ? QString()
    : QDir::cleanPath(QFileInfo(currentFilePath).absoluteFilePath()).toLower();

  QSet<QString> seenEntries;
  QStringList folders;
  QStringList files;

  for (const QString& scanPath : dirsToScan) {
    QDir dir(scanPath);
    QFileInfoList entries = dir.entryInfoList(
      QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
      QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo& fi : entries) {
      QString name = fi.fileName();
      if (name.startsWith('.')) {
        continue; // skip .git, .pawn-cache, etc.
      }
      if (fi.isDir()) {
        QString folderEntry = name + "/";
        QString key = folderEntry.toLower();
        if (!seenEntries.contains(key)) {
          seenEntries.insert(key);
          folders.append(folderEntry);
        }
      } else {
        QString ext = fi.suffix().toLower();
        if (!validExts.contains(ext)) {
          continue;
        }
        if (!currentCanonical.isEmpty() &&
            QDir::cleanPath(fi.absoluteFilePath()).toLower() == currentCanonical) {
          continue; // don't suggest including the current file itself
        }
        // For standard <include>, strip .inc extension; for relative ./ or "...", keep full filename.
        QString fileEntry = (!isRelative && ext == "inc") ? fi.completeBaseName() : name;
        QString key = fileEntry.toLower();
        if (!seenEntries.contains(key)) {
          seenEntries.insert(key);
          files.append(fileEntry);
        }
      }
    }
  }

  folders.sort(Qt::CaseInsensitive);
  files.sort(Qt::CaseInsensitive);
  QStringList all = folders + files;

  if (filterPart.isEmpty()) {
    return all;
  }

  QStringList prefixMatches;
  QStringList subseqMatches;
  for (const QString& item : all) {
    if (item.startsWith(filterPart, Qt::CaseInsensitive)) {
      prefixMatches.append(item);
    } else {
      int pi = 0;
      for (int i = 0; i < item.length() && pi < filterPart.length(); ++i) {
        if (item[i].toUpper() == filterPart[pi].toUpper()) {
          ++pi;
        }
      }
      if (pi == filterPart.length()) {
        subseqMatches.append(item);
      }
    }
  }
  return prefixMatches + subseqMatches;
}

QStringList MainWindow::resolveTypeCompletions(bool isReturnType) const {
  QStringList types;
  types << "int" << "float" << "bool" << "string" << "json" << "Task" << "any";
  if (isReturnType) {
    types << "void";
  }

  QStringList classNames = classMembers_.keys();
  classNames.sort(Qt::CaseInsensitive);
  for (const QString& cls : classNames) {
    if (!types.contains(cls)) {
      types.append(cls);
    }
  }
  return types;
}

void MainWindow::showCompletionPopup(EditorWidget* editor,
                                     const QStringList& items,
                                     const QStringList& displayItems,
                                     int replaceStart,
                                     const QString& suffix) {
  if (!editor || items.isEmpty()) {
    return;
  }
  dotCompletionActive_ = true;
  dotReplaceStart_ = replaceStart;
  completionSuffix_ = suffix;

  QRect rect = editor->cursorRect();
  popup_ = new QListWidget(editor);
  popup_->setParent(editor);
  int maxWidth = 180;
  QFontMetrics fm(popup_->font());
  int limit = qMin(items.size(), 80);
  for (int i = 0; i < limit; ++i) {
    const QString& disp = (i < displayItems.size()) ? displayItems[i] : items[i];
    QListWidgetItem* item = new QListWidgetItem(disp, popup_);
    item->setData(Qt::UserRole, items[i]);
    maxWidth = qMax(maxWidth, fm.horizontalAdvance(disp) + 28);
  }
  int popupW = qMin(420, maxWidth);
  int rowH = qMax(20, fm.height() + 4);
  int popupH = qMin(220, limit * rowH + 6);
  popup_->setGeometry(rect.right() + 60, rect.bottom(), popupW, popupH);
  popup_->setCurrentRow(0);
  connect(popup_, &QListWidget::itemClicked, this, &MainWindow::onPopupItemActivated);
  popup_->show();

  updateGhostTextFromPopup();
}

void MainWindow::startWord() {
  // Initialise.
  wordStart_ = -1;
  wordEnd_ = -1;
  // We are typing or clicked somewhere new. Save the extents of the current symbol
  // using only the current line (avoids copying the entire document on every cursor move!).
  EditorWidget* editor = getCurrentEditor();
  if (!editor) {
    return;
  }
  QTextCursor cursor = editor->textCursor();
  if (cursor.hasSelection()) {
    return;
  }
  QTextBlock block = cursor.block();
  QString lineText = block.text();
  int blockPos = block.position();
  int col = cursor.positionInBlock();
  if (col < 0 || col > lineText.length()) {
    return;
  }

  int start = col;
  int end = col;
  const QChar* data = lineText.constData();
  int lineLen = lineText.length();
  while (start > 0) {
    QChar ch = data[start - 1];
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '@') {
      --start;
    } else {
      break;
    }
  }
  while (end < lineLen) {
    QChar ch = data[end];
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '@') {
      ++end;
    } else {
      break;
    }
  }
  if (start >= lineLen || start == end) {
    return;
  }
  QChar ch = data[start];
  if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' || ch == '@') {
    wordStart_ = blockPos + start;
    wordEnd_ = blockPos + end;
    initialWord_ = lineText.mid(start, end - start);
  } else if ((ch >= '0' && ch <= '9')) {
    wordStart_ = blockPos + start;
  }
}

void MainWindow::on_editor_textChanged() {
  updateTitle();
  if (!initializing_) {
    if (intelligenceTimer_) intelligenceTimer_->start();
    if (ui_->actionAutoSave->isChecked() && autoSaveTimer_) {
      autoSaveTimer_->start();
    }
  }

  // Called when the current text changes, every time.  We may need to debounce this a little bit
  // because we are going to be scanning through a long list of strings every keypress otherwise.
  hidePopup();
  // Remove the current word from the predictions list, since we're changing it.
  if (wordEnd_ != -1 && prevEnd_ != -1) {
    if (predictions_.contains(prevWord_)) {
      predictions_s& prediction = predictions_[prevWord_];
      if (prediction.Count < 2) {
        predictions_.remove(prevWord_);
      } else {
        --prediction.Count;
      }
    }
  }
  if (wordEnd_ == -1) {
    // Not in a symbol, don't care.
  }
  // Get the current editor.
  EditorWidget* editor = getCurrentEditor();
  if (!editor) {
    return;
  }
  // Get the current cursor position and the current text.
  int pos = editor->textCursor().selectionStart();
  QString text = editor->toPlainText();
  QChar const* data = text.constData();

  // If the current line is an #include / #tryinclude directive, check for include path completion first.
  QTextCursor curCursor = editor->textCursor();
  QString currentLine = curCursor.block().text();
  int colInLine = curCursor.positionInBlock();
  QString lineUpToCursor = currentLine.left(colInLine);

  if (currentLine.contains("#include") || currentLine.contains("#tryinclude")) {
    static const QRegularExpression incPromptRe("^\\s*#(?:try)?include\\s*([\"<])([^\"<>]*)$");
    QRegularExpressionMatch incMatch = incPromptRe.match(lineUpToCursor);
    if (incMatch.hasMatch()) {
      bool isAngled = (incMatch.captured(1) == "<");
      QString typedPath = incMatch.captured(2);
      QStringList incItems = resolveIncludeCompletions(typedPath, isAngled);
      if (!incItems.isEmpty()) {
        QString norm = typedPath;
        norm.replace('\\', '/');
        int lastSlash = norm.lastIndexOf('/');
        int filterLen = (lastSlash >= 0) ? (norm.length() - lastSlash - 1) : norm.length();
        QString closingDelim = isAngled ? ">" : "\"";
        showCompletionPopup(editor, incItems, incItems, pos - filterLen, closingDelim);
      }
      return;
    }
    if (codeIndexTimer_) codeIndexTimer_->start();
  }

  // Check for Ownership annotation completion after type + '<' (e.g. `json<`, `Report<`).
  if (lineUpToCursor.contains('<')) {
    static const QRegularExpression ownRe(":\\s*[A-Za-z_@][A-Za-z0-9_@]*\\s*<([A-Za-z_, ]*)$");
    QRegularExpressionMatch ownMatch = ownRe.match(lineUpToCursor);
    if (ownMatch.hasMatch()) {
      QString typedOwn = ownMatch.captured(1).trimmed();
      static const QStringList ownChoices = {
        "owned", "borrowed", "borrowed, const", "borrowed, mut"
      };
      QStringList filtered;
      for (const QString& choice : ownChoices) {
        if (typedOwn.isEmpty() || choice.startsWith(typedOwn, Qt::CaseInsensitive)) {
          if (choice.compare(typedOwn, Qt::CaseInsensitive) != 0) {
            filtered.append(choice);
          }
        }
      }
      if (!filtered.isEmpty()) {
        int replaceStart = pos - ownMatch.captured(1).length();
        showCompletionPopup(editor, filtered, filtered, replaceStart, ">");
        return;
      }
    }
  }

  // Check for Type recommendation box after ':' (function/forward/public return types & var/param/field types).
  if (lineUpToCursor.contains(':')) {
    static const QRegularExpression typeAfterColonRe("^(.*?)\\s*:\\s*([A-Za-z_@][A-Za-z0-9_@]*)?$");
    QRegularExpressionMatch typeMatch = typeAfterColonRe.match(lineUpToCursor);
    if (typeMatch.hasMatch()) {
      QString beforeColon = typeMatch.captured(1);
      QString typedType = typeMatch.captured(2);
      // Avoid triggering on '::' namespace operator.
      if (!beforeColon.endsWith(':')) {
        bool isReturnType = beforeColon.endsWith(')');
        bool isVarOrParamType = false;
        if (!isReturnType) {
          static const QRegularExpression declPrefixRe("(?:^|[;(,])\\s*(?:(?:new|static|const|public|private)\\s+)?[A-Za-z_@][A-Za-z0-9_@]*$");
          if (declPrefixRe.match(beforeColon).hasMatch()) {
            QString trimmedBefore = beforeColon.trimmed();
            bool isCaseOrDefault = trimmedBefore.startsWith("case ") || trimmedBefore == "default";
            int lastOpenParen = beforeColon.lastIndexOf('(');
            int lastCloseParen = beforeColon.lastIndexOf(')');
            bool insideParens = (lastOpenParen > lastCloseParen);
            static const QRegularExpression hasDeclKwRe("\\b(?:new|static|const|public|private)\\s+[A-Za-z_@][A-Za-z0-9_@]*$");
            bool hasDeclKeyword = hasDeclKwRe.match(beforeColon).hasMatch();
            isVarOrParamType = !isCaseOrDefault && (insideParens || hasDeclKeyword);
          }
        }

        if (isReturnType || isVarOrParamType) {
          QStringList allTypes = resolveTypeCompletions(isReturnType);
          QStringList filtered;
          for (const QString& t : allTypes) {
            if (typedType.isEmpty() || t.startsWith(typedType, Qt::CaseInsensitive)) {
              if (t.compare(typedType, Qt::CaseInsensitive) != 0) {
                filtered.append(t);
              }
            }
          }
          if (!filtered.isEmpty()) {
            showCompletionPopup(editor, filtered, filtered, pos - typedType.length());
            return;
          }
        }
      }
    }
  }

  // Check if cursor is in a dot-operator (`.`) or namespace (`::`) member completion context.
  int memberStart = pos;
  while (memberStart > 0) {
    QChar ch = data[memberStart - 1];
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
        (ch >= '0' && ch <= '9') || ch == '_' || ch == '@') {
      --memberStart;
    } else {
      break;
    }
  }

  bool isDotContext = (memberStart > 0 && data[memberStart - 1] == '.' &&
                       !(memberStart > 1 && data[memberStart - 2] == '.') &&
                       !(memberStart > 1 && data[memberStart - 2].isDigit()));
  bool isNamespaceContext = (memberStart >= 2 && data[memberStart - 1] == ':' && data[memberStart - 2] == ':');

  if (isDotContext || isNamespaceContext) {
    // Fast current-file-only index so freshly typed JSON, Class, Interface,
    // borrowed/moved/cloned aliases, and namespaces appear immediately on `.` or `::`
    // without re-scanning external #include files.
    int curIdx = getCurrentIndex();
    QString curFile = (curIdx >= 0 && curIdx < fileNames_.count()) ? fileNames_[curIdx] : QString();
    indexSourceCode(text, false, curFile);
    propagateAliases();
    if (codeIndexTimer_) codeIndexTimer_->start();
    QString prefix = text.mid(memberStart, pos - memberStart);
    QStringList allMembers = isDotContext
      ? resolveDotMembers(text, memberStart - 1)
      : resolveNamespaceMembers(text, memberStart - 1);

    QStringList prefixMatches;
    QStringList subseqMatches;
    for (const QString& m : allMembers) {
      if (prefix.isEmpty() || m.startsWith(prefix, Qt::CaseInsensitive)) {
        if (m.compare(prefix, Qt::CaseInsensitive) != 0) {
          prefixMatches.append(m);
        }
      } else if (!prefix.isEmpty()) {
        int pi = 0;
        for (int mi = 0; mi < m.length() && pi < prefix.length(); ++mi) {
          if (m[mi].toUpper() == prefix[pi].toUpper()) {
            ++pi;
          }
        }
        if (pi == prefix.length()) {
          subseqMatches.append(m);
        }
      }
    }

    memberSuggestions_ = prefixMatches + subseqMatches;
    if (!memberSuggestions_.isEmpty()) {
      dotCompletionActive_ = true;
      dotReplaceStart_ = memberStart;

      QString receiverChain;
      if (isDotContext) {
        int r = memberStart - 2;
        while (r >= 0 && text[r].isSpace()) --r;
        int rEnd = r + 1;
        int bd = 0, pd = 0;
        while (r >= 0) {
          QChar c = text[r];
          if (c == ']') ++bd;
          else if (c == '[') { if (bd > 0) --bd; else break; }
          else if (c == ')') ++pd;
          else if (c == '(') { if (pd > 0) --pd; else break; }
          else if (bd == 0 && pd == 0 && !c.isLetterOrNumber() && c != '_' && c != '@' && c != '.') break;
          --r;
        }
        receiverChain = text.mid(r + 1, rEnd - (r + 1)).trimmed();
      }

      QRect rect = editor->cursorRect();
      popup_ = new QListWidget(editor);
      popup_->setParent(editor);
      int maxWidth = 180;
      QFontMetrics fm(popup_->font());
      for (const QString& m : memberSuggestions_) {
        QString sig = isDotContext ? lookupSignature(m, receiverChain, text, memberStart - 1) : lookupSignature(m);
        QString display = sig.isEmpty() ? m : sig;
        QListWidgetItem* item = new QListWidgetItem(display, popup_);
        item->setData(Qt::UserRole, m);
        maxWidth = qMax(maxWidth, fm.horizontalAdvance(display) + 28);
      }
      int popupW = qMin(420, maxWidth);
      int rowH = qMax(20, fm.height() + 4);
      int popupH = qMin(200, memberSuggestions_.size() * rowH + 6);
      popup_->setGeometry(rect.right() + 60, rect.bottom(), popupW, popupH);
      popup_->setCurrentRow(0);
      connect(popup_, &QListWidget::itemClicked, this, &MainWindow::onPopupItemActivated);
      popup_->show();

      updateGhostTextFromPopup();
    }
    updateParameterHint();
    return;
  }

  // Normal symbol auto-complete & VSCode-style inline ghost recommendation.
  int searchLen = (wordStart_ >= 0) ? (pos - wordStart_) : 0;
  if (searchLen >= 2) {
    QString typedWord = text.mid(wordStart_, searchLen);
    suggestions_.clear();
    for (auto it = predictions_.constBegin(), end = predictions_.constEnd(); it != end; ++it) {
      auto const& name = it.key();
      int matchLen = name.length();
      if (matchLen <= searchLen) {
        continue;
      }
      if (name.startsWith(typedWord, Qt::CaseInsensitive)) {
        // Strongly prioritize exact prefix matches (VSCode-style inline recommendations).
        suggestions_.push_back({ name, -10000 - it.value().Count - it.value().Rank + matchLen });
      } else if (searchLen >= 3) {
        for (int i = wordStart_, j = 0; j != matchLen; ++j) {
          if (name[j].toUpper() == data[i].toUpper()) {
            ++i;
            if (i == pos) {
              suggestions_.push_back({ name, j - it.value().Count - it.value().Rank });
              break;
            }
          }
        }
      }
    }
    // Also suggest symbols discovered from #include / #tryinclude files.
    for (auto it = includedSymbols_.constBegin(), end = includedSymbols_.constEnd(); it != end; ++it) {
      auto const& name = *it;
      if (predictions_.contains(name)) {
        continue;
      }
      int matchLen = name.length();
      if (matchLen <= searchLen) {
        continue;
      }
      if (name.startsWith(typedWord, Qt::CaseInsensitive)) {
        suggestions_.push_back({ name, -10000 - 1 + matchLen });
      } else if (searchLen >= 3) {
        for (int i = wordStart_, j = 0; j != matchLen; ++j) {
          if (name[j].toUpper() == data[i].toUpper()) {
            ++i;
            if (i == pos) {
              suggestions_.push_back({ name, j });
              break;
            }
          }
        }
      }
    }
    if (suggestions_.size()) {
      std::sort(suggestions_.begin(), suggestions_.end());
      QString const& topName = suggestions_.first().Name;
      inlineSuggestionFull_ = topName;

      // Show inline ghost text if top match starts with typed prefix.
      if (topName.startsWith(typedWord, Qt::CaseInsensitive) && topName.length() > typedWord.length()) {
        editor->setGhostText(topName.mid(typedWord.length()));
      }

      // Show popup list at 3+ characters.
      if (searchLen >= 3) {
        QRect rect = editor->cursorRect();
        popup_ = new QListWidget(editor);
        popup_->setParent(editor);
        int limit = qMin(suggestions_.size(), 50);
        int maxWidth = 180;
        QFontMetrics fm(popup_->font());
        for (int k = 0; k < limit; ++k) {
          QString const& symName = suggestions_[k].Name;
          QString sig = lookupSignature(symName);
          QString kindTag;
          PawnSymbolKind kind;
          QString intelSig;
          if (intelligence_.firstSymbolInfo(symName, kind, intelSig)) {
            kindTag = QString("[%1] ").arg(PawnSymbol::kindShortTag(kind));
            if (sig.isEmpty() && !intelSig.isEmpty()) {
              sig = intelSig;
            }
          }
          QString display = kindTag + (sig.isEmpty() ? symName : sig);
          QListWidgetItem* item = new QListWidgetItem(display, popup_);
          item->setData(Qt::UserRole, symName);
          maxWidth = qMax(maxWidth, fm.horizontalAdvance(display) + 28);
        }
        int popupW = qMin(420, maxWidth);
        int rowH = qMax(20, fm.height() + 4);
        int popupH = qMin(200, limit * rowH + 6);
        popup_->setGeometry(rect.right() + 60, rect.bottom(), popupW, popupH);
        popup_->setCurrentRow(0);
        connect(popup_, &QListWidget::itemClicked, this, &MainWindow::onPopupItemActivated);
        popup_->show();
      }
    }
  }
  updateParameterHint();
  // Add this word to the predictions list.  AFTER showing suggestions so the thing we just typed
  // doesn't affect the results.  This gets called randomly when files load and the cursors are
  // initialised - this is a bug I'm not going to fix, it just means a few random words will be
  // predicted even if you delete them all.  Actually, I can fix this by setting the initial state
  // of the file parser to `NUMBER` to ignore those initial words since they're already added once.
  if (initialWord_.length() < 3) {
    (void)0;
  } else if (predictions_.contains(initialWord_)) {
    ++predictions_[initialWord_].Count;
  } else {
    predictions_.insert(initialWord_, { 1, 1 });
  }
}

void MainWindow::finishSymbol(QString const& symbol, bool add) {
  // Add or remove the symbol to the predictions list.
  if (symbol.length() < 3) {
    (void)0;
  } else if (add) {
    if (predictions_.contains(symbol)) {
      ++predictions_[symbol].Count;
    } else {
      predictions_.insert(symbol, { 1, 1 });
    }
  } else {
    if (predictions_.contains(symbol)) {
      predictions_s& prediction = predictions_[symbol];
      if (prediction.Count < 2) {
        predictions_.remove(symbol);
      } else {
        --prediction.Count;
      }
    }
  }
}

enum file_parse_state_e {
  file_parse_state_number,
  file_parse_state_symbol,
  file_parse_state_unknown,
  file_parse_state_line_comment,
  file_parse_state_block_comment,
  file_parse_state_character,
  file_parse_state_string,
  file_parse_state_preproc,
};

void MainWindow::parseFile(QString const text, bool add) {
  // When adding we start in parse state `number` because any symbols at position 0 are already
  // added to the predictions list by the text edit callback.
  file_parse_state_e state = add ? file_parse_state_number : file_parse_state_unknown;
  QChar const* data = text.data();
  int len = text.length();
  QString symbol = "";
  bool escape = false;
  while (len--) {
    QChar ch = *data++;
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' || ch == '@') {
      switch (state) {
      case file_parse_state_symbol:
        // Add this character to the current symbol.
        symbol += ch;
        break;
      case file_parse_state_unknown:
        // Start a new symbol.
        symbol = ch;
        state = file_parse_state_symbol;
        break;
      }
    } else if ((ch >= '0' && ch <= '9')) {
      switch (state) {
      case file_parse_state_symbol:
        // Add this character to the current symbol.
        symbol += ch;
        break;
      case file_parse_state_unknown:
        // Start a new number.
        state = file_parse_state_number;
        break;
      }
    } else if (ch == '/') {
      if (len && *data == '/') {
        switch (state) {
        case file_parse_state_symbol:
          finishSymbol(symbol, add);
          // Fallthrough.
        case file_parse_state_number:
        case file_parse_state_unknown:
          state = file_parse_state_line_comment;
          ++data;
          --len;
          break;
        }
      } else if (len && *data == '*') {
        switch (state) {
        case file_parse_state_symbol:
          finishSymbol(symbol, add);
          // Fallthrough.
        case file_parse_state_number:
        case file_parse_state_unknown:
          state = file_parse_state_block_comment;
          ++data;
          --len;
          break;
        }
      } else {
        switch (state) {
        case file_parse_state_symbol:
          finishSymbol(symbol, add);
          // Fallthrough.
        case file_parse_state_number:
          state = file_parse_state_unknown;
          break;
        }
      }
    } else if (ch == '*') {
      if (len && *data == '/') {
        switch (state) {
        case file_parse_state_block_comment:
          state = file_parse_state_unknown;
          ++data;
          --len;
          break;
        case file_parse_state_symbol:
          finishSymbol(symbol, add);
          // Fallthrough.
        case file_parse_state_number:
          state = file_parse_state_unknown;
          break;
        }
      } else {
        switch (state) {
        case file_parse_state_symbol:
          finishSymbol(symbol, add);
          // Fallthrough.
        case file_parse_state_number:
          state = file_parse_state_unknown;
          break;
        }
      }
    } else if (ch == '#') {
      switch (state) {
      case file_parse_state_symbol:
        finishSymbol(symbol, add);
        // Fallthrough.
      case file_parse_state_number:
        state = file_parse_state_preproc;
        break;
      }
    } else if (ch == '"') {
      switch (state) {
      case file_parse_state_string:
        if (!escape) {
          state = file_parse_state_unknown;
        }
        break;
      case file_parse_state_symbol:
        finishSymbol(symbol, add);
        // Fallthrough.
      case file_parse_state_number:
      case file_parse_state_unknown:
        state = file_parse_state_string;
        break;
      }
    } else if (ch == '\'') {
      switch (state) {
      case file_parse_state_character:
        if (!escape) {
          state = file_parse_state_unknown;
        }
        break;
      case file_parse_state_symbol:
        finishSymbol(symbol, add);
        // Fallthrough.
      case file_parse_state_number:
      case file_parse_state_unknown:
        state = file_parse_state_character;
        break;
      }
    } else if (ch == '\\') {
      switch (state) {
      case file_parse_state_string:
      case file_parse_state_character:
        escape = !escape;
        // Don't reset `escape` at the end of the loop.
        continue;
      case file_parse_state_symbol:
        finishSymbol(symbol, add);
        // Fallthrough.
      case file_parse_state_number:
      case file_parse_state_unknown:
        state = file_parse_state_character;
        break;
      }
    } else if (ch == '\r' || ch == '\n') {
      switch (state) {
      case file_parse_state_symbol:
        finishSymbol(symbol, add);
        // Fallthrough.
      case file_parse_state_number:
      case file_parse_state_line_comment:
      case file_parse_state_character:
      case file_parse_state_preproc:
        state = file_parse_state_unknown;
        break;
      }
    } else {
      switch (state) {
      case file_parse_state_symbol:
        finishSymbol(symbol, add);
        // Fallthrough.
      case file_parse_state_number:
        state = file_parse_state_unknown;
        break;
      }
    }
    escape = false;
  }
}

void MainWindow::replaceSuggestion() {
  EditorWidget* editor = getCurrentEditor();
  if (!editor) {
    return;
  }
  QString replacement;
  if (popup_ && popup_->count() > 0) {
    QListWidgetItem* item = popup_->currentRow() == -1 ? popup_->item(0) : popup_->currentItem();
    replacement = item->data(Qt::UserRole).toString();
    if (replacement.isEmpty()) {
      replacement = item->text();
    }
  } else if (!inlineSuggestionFull_.isEmpty()) {
    replacement = inlineSuggestionFull_;
  } else {
    return;
  }

  QTextCursor cursor = editor->textCursor();
  if (cursor.hasSelection()) {
    return;
  }

  int pos = cursor.selectionStart();
  if (dotCompletionActive_ && dotReplaceStart_ >= 0 && pos >= dotReplaceStart_) {
    int repStart = dotReplaceStart_;
    QString suffixToAdd = completionSuffix_;
    bool isFolder = replacement.endsWith('/');
    // Don't append closing delimiter if selecting a subfolder (ends with '/').
    if (isFolder) {
      suffixToAdd.clear();
    }
    // Don't duplicate closing delimiter if it already exists right after the cursor.
    if (!suffixToAdd.isEmpty()) {
      QString docText = editor->toPlainText();
      if (pos < docText.length() && docText.mid(pos, suffixToAdd.length()) == suffixToAdd) {
        suffixToAdd.clear();
      }
    }
    hidePopup();
    cursor.setPosition(repStart, QTextCursor::MoveAnchor);
    cursor.setPosition(pos, QTextCursor::KeepAnchor);
    cursor.insertText(replacement + suffixToAdd);
    editor->setTextCursor(cursor);
    if (!isFolder) {
      hidePopup();
    }
    startWord();
    // If we just completed an #include file, refresh the code index immediately.
    if (!suffixToAdd.isEmpty() && (suffixToAdd == ">" || suffixToAdd == "\"")) {
      rebuildCodeIndex();
    }
    return;
  }

  // Get the current cursor position and the current text.
  int start = pos;
  QString text = editor->toPlainText();
  QChar const* data = text.constData();
  int len = 0;
  while (start--) {
    QChar ch = data[start];
    // Test if the current character is a valid symbol character.
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '@') {
      ++len;
    } else {
      break;
    }
  }
  ++start;
  cursor.setPosition(start, QTextCursor::MoveAnchor);
  cursor.setPosition(start + len , QTextCursor::KeepAnchor);
  cursor.insertText(replacement);
  editor->setTextCursor(cursor);
  // Increase how popular this replacement is.
  if (predictions_.contains(replacement)) {
    predictions_[replacement] = { predictions_[replacement].Rank + 1, predictions_[replacement].Count };
  }
  hidePopup();
  startWord();
}

void MainWindow::on_actionNewGM_triggered() {
  loadFile("./gamemode.new");
}

void MainWindow::on_actionNewFS_triggered() {
  loadFile("./filterscript.new");
}

void MainWindow::on_actionNewInc_triggered() {
  loadFile("./include.new");
}

void MainWindow::on_actionNewBlank_triggered() {
  loadFile("./blank.new");
}

void MainWindow::on_actionOpen_triggered() {
  QSettings settings;
  QString dir = settings.value("LastOpenDir").toString();

  QString caption = tr("Open File");
  QString filter = tr("Pawn scripts (*.pwn *.inc)");
  QStringList fileNames = QFileDialog::getOpenFileNames(this, caption, dir, filter);

  int loaded = 0;
  bool close = fileNames_.count() == 1 && isNewFile() && !isFileModified();
  for (auto const& fileName : fileNames) {
    if (tryLoadFile(fileName) == 1) {
      ++loaded;
    }
  }

  if (loaded == 0) {
    return;
  } else if (close) {
    // Opening a first file replaces the initial new file.
    editors_.remove(0);
    fileNames_.removeAt(0);
    ui_->tabWidget->removeTab(0);
  }

  dir = QFileInfo(fileNames.first()).dir().path();
  settings.setValue("LastOpenDir", dir);
}

void MainWindow::on_actionOpenFolder_triggered() {
  QSettings settings;
  QString startDir = ui_->projectExplorer->rootPath();
  if (startDir.isEmpty()) {
    startDir = settings.value("LastFolder", settings.value("LastOpenDir").toString()).toString();
  }

  QString dir = QFileDialog::getExistingDirectory(
    this,
    tr("Open Folder"),
    startDir,
    QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

  if (!dir.isEmpty()) {
    openFolder(dir);
  }
}

void MainWindow::on_actionCloseFolder_triggered() {
  ui_->projectExplorer->clearRootPath();
  ui_->searchPanel->setRootPath(QString());
  ui_->gitPanel->setRootPath(QString());
  ui_->actionCloseFolder->setEnabled(false);

  QSettings settings;
  settings.remove("LastFolder");
}

void MainWindow::openFolder(const QString& dirPath) {
  QFileInfo info(dirPath);
  if (!info.exists() || !info.isDir()) {
    return;
  }

  QString cleanPath = QDir::cleanPath(info.absoluteFilePath());
  intelligence_.setProjectRoot(cleanPath);
  syncCompilerIncludeDirs();
  ui_->projectExplorer->setRootPath(cleanPath);
  ui_->searchPanel->setRootPath(cleanPath);
  ui_->gitPanel->setRootPath(cleanPath);
  showSidebarPage(0, false);
  ui_->actionCloseFolder->setEnabled(true);

  QSettings settings;
  settings.setValue("LastFolder", cleanPath);
  settings.setValue("LastOpenDir", cleanPath);

  int cur = getCurrentIndex();
  if (cur >= 0 && cur < fileNames_.count() && !fileNames_[cur].isEmpty()) {
    ui_->projectExplorer->selectFile(fileNames_[cur]);
  }
  if (!initializing_) {
    rebuildCodeIndex();
    refreshIntelligenceForCurrentFile(true);
  }
}

static QPixmap drawActivityPixmap(int kind, const QColor& color) {
  QPixmap pix(44, 44);
  pix.setDevicePixelRatio(2.0);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setRenderHint(QPainter::Antialiasing, true);
  QPen pen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
  p.setPen(pen);
  p.setBrush(Qt::NoBrush);

  if (kind == 0) {
    // Explorer: stacked document icons
    p.drawRoundedRect(QRectF(4, 5, 10, 13), 1.5, 1.5);
    p.drawLine(QPointF(8, 3), QPointF(16, 3));
    p.drawLine(QPointF(16, 3), QPointF(18, 5));
    p.drawLine(QPointF(18, 5), QPointF(18, 15));
    p.drawLine(QPointF(18, 15), QPointF(15, 15));
  } else if (kind == 1) {
    // Search: magnifying glass
    p.drawEllipse(QPointF(9.5, 9.5), 5.5, 5.5);
    p.drawLine(QPointF(13.8, 13.8), QPointF(18.5, 18.5));
  } else if (kind == 2) {
    // Git: branch graph
    p.drawEllipse(QPointF(6.5, 5.5), 2.2, 2.2);
    p.drawEllipse(QPointF(6.5, 16.5), 2.2, 2.2);
    p.drawEllipse(QPointF(15.5, 9.0), 2.2, 2.2);
    p.drawLine(QPointF(6.5, 7.8), QPointF(6.5, 14.2));
    p.drawLine(QPointF(15.5, 11.2), QPointF(15.5, 13.0));
    p.drawLine(QPointF(15.5, 13.0), QPointF(6.5, 14.2));
  } else if (kind == 3) {
    // Symbol Outline: structured list lines
    p.drawLine(QPointF(4, 6), QPointF(18, 6));
    p.drawLine(QPointF(7, 11), QPointF(18, 11));
    p.drawLine(QPointF(7, 16), QPointF(16, 16));
    p.drawEllipse(QPointF(4.5, 11), 1.0, 1.0);
    p.drawEllipse(QPointF(4.5, 16), 1.0, 1.0);
  } else {
    // Includes / Dependency Graph: connected hierarchy nodes
    p.drawRect(QRectF(4, 4, 5, 4));
    p.drawRect(QRectF(13, 9, 5, 4));
    p.drawRect(QRectF(13, 15, 5, 4));
    p.drawLine(QPointF(6.5, 8), QPointF(6.5, 17));
    p.drawLine(QPointF(6.5, 11), QPointF(13, 11));
    p.drawLine(QPointF(6.5, 17), QPointF(13, 17));
  }
  return pix;
}

static QIcon makeActivityIcon(int kind, const QColor& offColor, const QColor& onColor) {
  QIcon icon;
  QPixmap offPix = drawActivityPixmap(kind, offColor);
  QPixmap onPix = (onColor == offColor) ? offPix : drawActivityPixmap(kind, onColor);
  icon.addPixmap(offPix, QIcon::Normal, QIcon::Off);
  icon.addPixmap(onPix, QIcon::Normal, QIcon::On);
  icon.addPixmap(onPix, QIcon::Active, QIcon::Off);
  icon.addPixmap(onPix, QIcon::Active, QIcon::On);
  return icon;
}

void MainWindow::updateActivityBarTheme(AppTheme theme) {
  QColor offColor;
  QColor onColor;
  if (theme == AppTheme::QawnoModern) {
    offColor = QColor(ModernPaletteTokens::TextMuted);
    onColor = QColor(ModernPaletteTokens::TextPrimary);
  } else if (theme == AppTheme::NativeDark) {
    offColor = QColor(0xCCCCCC);
    onColor = offColor;
  } else {
    offColor = QColor(0x444444);
    onColor = offColor;
  }

  ui_->btnActivityExplorer->setIcon(makeActivityIcon(0, offColor, onColor));
  ui_->btnActivitySearch->setIcon(makeActivityIcon(1, offColor, onColor));
  ui_->btnActivityGit->setIcon(makeActivityIcon(2, offColor, onColor));
  ui_->btnActivityExplorer->setIconSize(QSize(20, 20));
  ui_->btnActivitySearch->setIconSize(QSize(20, 20));
  ui_->btnActivityGit->setIconSize(QSize(20, 20));
  if (btnActivityOutline_) {
    btnActivityOutline_->setIcon(makeActivityIcon(3, offColor, onColor));
    btnActivityOutline_->setIconSize(QSize(20, 20));
  }
  if (btnActivityIncludes_) {
    btnActivityIncludes_->setIcon(makeActivityIcon(4, offColor, onColor));
    btnActivityIncludes_->setIconSize(QSize(20, 20));
  }

  ui_->activityBar->setStyleSheet(Theme::activityBarStyleSheet(theme));
}

void MainWindow::showSidebarPage(int pageIndex, bool toggleIfActive) {
  bool currentlyVisible = ui_->sidebarStack->isVisible();
  int currentPage = ui_->sidebarStack->currentIndex();

  if (toggleIfActive && currentlyVisible && currentPage == pageIndex) {
    ui_->sidebarStack->setVisible(false);
    ui_->actionToggleExplorer->setChecked(false);
    ui_->btnActivityExplorer->setChecked(false);
    ui_->btnActivitySearch->setChecked(false);
    ui_->btnActivityGit->setChecked(false);
    if (btnActivityOutline_) btnActivityOutline_->setChecked(false);
    if (btnActivityIncludes_) btnActivityIncludes_->setChecked(false);
    return;
  }

  ui_->sidebarStack->setCurrentIndex(pageIndex);
  ui_->sidebarStack->setVisible(true);
  ui_->actionToggleExplorer->setChecked(true);
  ui_->btnActivityExplorer->setChecked(pageIndex == 0);
  ui_->btnActivitySearch->setChecked(pageIndex == 1);
  ui_->btnActivityGit->setChecked(pageIndex == 2);
  if (btnActivityOutline_) btnActivityOutline_->setChecked(pageIndex == 3);
  if (btnActivityIncludes_) btnActivityIncludes_->setChecked(pageIndex == 4);

  QList<int> sizes = ui_->divider->sizes();
  if (sizes.size() >= 2 && sizes[0] == 0) {
    sizes[0] = 240;
    ui_->divider->setSizes(sizes);
  }

  if (pageIndex == 1) {
    QString selected;
    if (EditorWidget* ed = getCurrentEditor()) {
      selected = ed->textCursor().selectedText();
      if (selected.contains(QChar(0x2029))) {
        selected.clear();
      }
    }
    ui_->searchPanel->focusSearchInput(selected);
  } else if (pageIndex == 2) {
    ui_->gitPanel->refresh();
  } else if (pageIndex == 3) {
    refreshIntelligenceForCurrentFile(false);
  } else if (pageIndex == 4) {
    refreshIncludeGraph();
  }
}

void MainWindow::onActivityExplorerClicked() {
  showSidebarPage(0, true);
}

void MainWindow::onActivitySearchClicked() {
  showSidebarPage(1, true);
}

void MainWindow::onActivityGitClicked() {
  showSidebarPage(2, true);
}

void MainWindow::onActivityOutlineClicked() {
  showSidebarPage(3, true);
}

void MainWindow::onActivityIncludesClicked() {
  showSidebarPage(4, true);
}

void MainWindow::on_actionSearchProject_triggered() {
  showSidebarPage(1, false);
}

void MainWindow::on_actionToggleGit_triggered() {
  showSidebarPage(2, true);
}

void MainWindow::onSearchResultActivated(const QString& filePath, int lineNumber) {
  jumpToLine(filePath, lineNumber);
}

void MainWindow::on_actionQuickOpen_triggered() {
  if (!quickOpenDialog_) {
    quickOpenDialog_ = new QuickOpenDialog(this);
    connect(quickOpenDialog_, &QuickOpenDialog::fileSelected,
            this, &MainWindow::onQuickOpenFileSelected);
  }
  quickOpenDialog_->openForProject(
    ui_->projectExplorer->rootPath(),
    fileNames_,
    currentTheme_);
}

void MainWindow::onQuickOpenFileSelected(const QString& filePath, int lineNumber) {
  if (filePath.isEmpty()) {
    if (lineNumber > 0) {
      if (EditorWidget* ed = getCurrentEditor()) {
        ed->jumpToLine(lineNumber);
      }
    }
    return;
  }

  if (lineNumber > 0) {
    jumpToLine(filePath, lineNumber);
  } else {
    onExplorerFileOpened(filePath);
  }
}

void MainWindow::onExplorerFileOpened(const QString& filePath) {
  bool closeInitial = fileNames_.count() == 1 && isNewFile() && !isFileModified();
  if (tryLoadFile(filePath) == 1 && closeInitial) {
    editors_.remove(0);
    fileNames_.removeAt(0);
    ui_->tabWidget->removeTab(0);
  }
}

void MainWindow::onExplorerFileRenamed(const QString& oldPath, const QString& newPath) {
  intelligence_.renameFile(oldPath, newPath);
  QString cleanOld = QDir::cleanPath(QFileInfo(oldPath).absoluteFilePath());
  QString cleanNew = QDir::cleanPath(QFileInfo(newPath).absoluteFilePath());
  QString oldPrefix = cleanOld + "/";

  for (int i = 0; i < fileNames_.count(); ++i) {
    if (fileNames_[i].isEmpty()) {
      continue;
    }
    QString cleanCur = QDir::cleanPath(QFileInfo(fileNames_[i]).absoluteFilePath());
    if (cleanCur.compare(cleanOld, Qt::CaseInsensitive) == 0) {
      fileNames_[i] = cleanNew;
      QFileInfo newInfo(cleanNew);
      QString tabText = newInfo.fileName();
      if (editors_[i]->document()->isModified()) {
        tabText.append(" *");
      }
      ui_->tabWidget->setTabText(i, tabText);
      ui_->tabWidget->setTabToolTip(i, cleanNew);
    } else if (cleanCur.startsWith(oldPrefix, Qt::CaseInsensitive)) {
      QString updatedPath = cleanNew + cleanCur.mid(cleanOld.length());
      fileNames_[i] = updatedPath;
      ui_->tabWidget->setTabToolTip(i, updatedPath);
    }
  }
  updateTitle();
}

void MainWindow::onExplorerFileDeleted(const QString& filePath) {
  intelligence_.removeFile(filePath);
  QString cleanDeleted = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
  QString deletedPrefix = cleanDeleted + "/";

  for (int i = fileNames_.count() - 1; i >= 0; --i) {
    if (fileNames_[i].isEmpty()) {
      continue;
    }
    QString cleanCur = QDir::cleanPath(QFileInfo(fileNames_[i]).absoluteFilePath());
    bool matches = cleanCur.compare(cleanDeleted, Qt::CaseInsensitive) == 0
      || cleanCur.startsWith(deletedPrefix, Qt::CaseInsensitive);
    if (!matches) {
      continue;
    }

    if (!editors_[i]->document()->isModified()) {
      if (markedIndex_ == i) {
        markedIndex_ = -1;
      } else if (markedIndex_ > i) {
        --markedIndex_;
      }
      parseFile(editors_[i]->toPlainText(), false);
      editors_.remove(i);
      fileNames_.removeAt(i);
      ui_->tabWidget->removeTab(i);
    }
  }

  if (fileNames_.isEmpty()) {
    on_actionNewGM_triggered();
  }
  updateTitle();
}

void MainWindow::onExplorerStatusMessage(const QString& message) {
  statusBar()->showMessage(message, 4000);
}

void MainWindow::on_actionPaste_triggered() {
  EditorWidget* cur = getCurrentEditor();
  if (cur) {
    cur->paste();
  }
}

void MainWindow::on_actionCopy_triggered() {
  EditorWidget* cur = getCurrentEditor();
  if (cur) {
    cur->copy();
  }
}

void MainWindow::on_actionCut_triggered() {
  EditorWidget* cur = getCurrentEditor();
  if (cur) {
    cur->cut();
  }
}

void MainWindow::on_actionRedo_triggered() {
  EditorWidget* cur = getCurrentEditor();
  if (cur) {
    cur->redo();
  }
}

void MainWindow::on_actionUndo_triggered() {
  EditorWidget* cur = getCurrentEditor();
  if (cur) {
    cur->undo();
  }
}

void MainWindow::scrollByLines(int n) {
  if (auto editor = getCurrentEditor()) {
    editor->verticalScrollBar()->setValue(editor->verticalScrollBar()->value() + n);
  }
}

void MainWindow::on_actionColours_triggered() {
  // Set the standard colours.

  // 23 Game Text Colours, missing white and black (both identical in CGA).
  QColorDialog::setStandardColor(0, QColor(0x90, 0x62, 0x10, 0xAA)); //
  QColorDialog::setStandardColor(6, QColor(0xD8, 0x93, 0x18, 0xAA)); // ~h~
  QColorDialog::setStandardColor(12, QColor(0xFF, 0xFF, 0x36, 0xAA)); // ~h~~h~
  QColorDialog::setStandardColor(18, QColor(0xE2, 0xC0, 0x63, 0xAA)); // ~y~
  QColorDialog::setStandardColor(24, QColor(0xFF, 0xFF, 0x94, 0xAA)); // ~y~~h~
  QColorDialog::setStandardColor(30, QColor(0xFF, 0xFF, 0xDE, 0xAA)); // ~y~~h~~h~ / ~g~~h~~h~~h~~h~
  QColorDialog::setStandardColor(37, QColor(0x36, 0x68, 0x2C, 0xFF)); // ~g~ / Positive Money
  QColorDialog::setStandardColor(43, QColor(0x51, 0x9C, 0x42, 0xFF)); // ~g~~h~
  QColorDialog::setStandardColor(42, QColor(0x79, 0xEA, 0x63, 0xFF)); // ~g~~h~~h~
  QColorDialog::setStandardColor(36, QColor(0xB5, 0xFF, 0x94, 0xFF)); // ~g~~h~~h~~h~
  QColorDialog::setStandardColor(1, QColor(0xB4, 0x19, 0x1D, 0xFF)); // ~r~ / Negative Money
  QColorDialog::setStandardColor(7, QColor(0xFF, 0x25, 0x2B, 0xFF)); // ~r~~h~
  QColorDialog::setStandardColor(13, QColor(0xFF, 0x37, 0x40, 0xFF)); // ~r~~h~~h~
  QColorDialog::setStandardColor(19, QColor(0xFF, 0x52, 0x60, 0xFF)); // ~r~~h~~h~~h~
  QColorDialog::setStandardColor(25, QColor(0xFF, 0x7B, 0x90, 0xFF)); // ~r~~h~~h~~h~~h~
  QColorDialog::setStandardColor(31, QColor(0xFF, 0xB8, 0xD8, 0xFF)); // ~r~~h~~h~~h~~h~~h~
  QColorDialog::setStandardColor(2, QColor(0x32, 0x3C, 0x7F, 0xFF)); // ~b~
  QColorDialog::setStandardColor(8, QColor(0x4B, 0x5A, 0xBE, 0xFF)); // ~b~~h~
  QColorDialog::setStandardColor(14, QColor(0x70, 0x87, 0xFF, 0xFF)); // ~b~~h~~h~
  QColorDialog::setStandardColor(20, QColor(0xA8, 0xCA, 0xFF, 0xFF)); // ~b~~h~~h~~h~
  QColorDialog::setStandardColor(26, QColor(0xA8, 0x6E, 0xFC, 0xFF)); // ~p~
  QColorDialog::setStandardColor(32, QColor(0xFC, 0xA5, 0xFF, 0xFF)); // ~p~~h~
  QColorDialog::setStandardColor(38, QColor(0xFF, 0xF7, 0xFF, 0xFF)); // ~p~~h~~h~

  // Game Text style 2/5 and stunt bonuses.  May be around 0xDDDDDB.
  QColorDialog::setStandardColor( 3, QColor(0x95, 0xB0, 0xD1, 0xFF)); // Game Text style 6
  QColorDialog::setStandardColor( 9, QColor(0xDD, 0xDD, 0xDD, 0xFF)); // GT style 6 ~h~
  QColorDialog::setStandardColor(15, QColor(0xE1, 0xE1, 0xE1, 0xFF)); // Game Text style 2/5, ~w~
  QColorDialog::setStandardColor(21, QColor(0xC3, 0xC3, 0xC3, 0xFF)); // Clock
  QColorDialog::setStandardColor(27, QColor(0x96, 0x96, 0x96, 0xFF)); // Radio switch
  QColorDialog::setStandardColor(33, QColor(0xAC, 0xCB, 0xF1, 0xFF)); // Region names

  // Black and white, the same in game text and CGA.
  QColorDialog::setStandardColor(44, QColor(0xFF, 0xFF, 0xFF, 0xFF));
  QColorDialog::setStandardColor(45, QColor(0x00, 0x00, 0x00, 0xFF));

  // 16 CGA colours (with dark yellow, without black).
  QColorDialog::setStandardColor(10, QColor(0x55, 0x55, 0xFF, 0xFF));
  QColorDialog::setStandardColor(11, QColor(0x00, 0x00, 0xAA, 0xFF));
  QColorDialog::setStandardColor(16, QColor(0x00, 0xAA, 0x00, 0xFF));
  QColorDialog::setStandardColor(17, QColor(0x55, 0xFF, 0x55, 0xFF));
  QColorDialog::setStandardColor(22, QColor(0x00, 0xAA, 0xAA, 0xFF));
  QColorDialog::setStandardColor(23, QColor(0x55, 0xFF, 0xFF, 0xFF));
  QColorDialog::setStandardColor(28, QColor(0xAA, 0x00, 0x00, 0xFF));
  QColorDialog::setStandardColor(29, QColor(0xFF, 0x55, 0x55, 0xFF));
  QColorDialog::setStandardColor(34, QColor(0xAA, 0x00, 0xAA, 0xFF));
  QColorDialog::setStandardColor(35, QColor(0xFF, 0x55, 0xFF, 0xFF));
  QColorDialog::setStandardColor(39, QColor(0xAA, 0x55, 0x00, 0xFF));
  QColorDialog::setStandardColor(40, QColor(0xAA, 0xAA, 0x00, 0xFF));
  QColorDialog::setStandardColor(41, QColor(0xFF, 0xFF, 0x55, 0xFF));
  QColorDialog::setStandardColor(46, QColor(0x55, 0x55, 0x55, 0xFF));
  QColorDialog::setStandardColor(47, QColor(0xAA, 0xAA, 0xAA, 0xFF));

  // Extra colours.
  QColorDialog::setStandardColor( 4, QColor(0x84, 0x77, 0xB7, 0xFF)); // open.mp purple
  QColorDialog::setStandardColor( 5, QColor(0xF0, 0x7B, 0x0F, 0xFF)); // SA-MP orange

  lastColour_ = QColorDialog::getColor(lastColour_, nullptr, QString(), QColorDialog::ShowAlphaChannel | QColorDialog::DontUseNativeDialog);
  if (!lastColour_.isValid()) {
    return;
  }
  if (auto editor = getCurrentEditor()) {
    QTextCursor cursor = editor->textCursor();
    if (cursor.hasSelection()) {
      return;
    }
    int position = cursor.position();
    QString str = lastColour_.name(QColor::HexArgb);
    if (position == 0 || editor->document()->toPlainText()[position - 1] != 'x') {
      // Can't work out what sort of colour we want.  Just put the raw hex.
      cursor.insertText(str.mid(3, 6).toUpper());
    } else {
      // Has `x` before it, use the alpha.
      cursor.insertText((str.mid(3, 6) + str.mid(1, 2)).toUpper());
    }
  }
}

void MainWindow::on_actionDelline_triggered() {
  if (auto editor = getCurrentEditor()) {
    editor->deleteSelection();
  }
}

void MainWindow::on_actionDupline_triggered() {
  if (auto editor = getCurrentEditor()) {
    editor->duplicateSelection(true);
  }
}

void MainWindow::on_actionDupsel_triggered() {
  if (auto editor = getCurrentEditor()) {
    editor->duplicateSelection(false);
  }
}

void MainWindow::on_actionComment_triggered() {
  if (auto editor = getCurrentEditor()) {
    // I was trying to do this in a way with cursors etc.  In the end I just decided to do it with
    // string operations and loops.  Extend the selection to cover the whole of the lines.
    QTextCursor cursor = editor->textCursor();
    int start = cursor.selectionStart();
    int end = cursor.selectionEnd();
    cursor.setPosition(end);
    int endPosInBlock = cursor.positionInBlock();
    int endBlockLen = cursor.block().length();
    cursor.setPosition(start);
    int startPosInBlock = cursor.positionInBlock();
    cursor.setPosition(start - startPosInBlock, QTextCursor::MoveAnchor);
    cursor.setPosition(end - endPosInBlock + endBlockLen - 1, QTextCursor::KeepAnchor);
    // We have the full lines selected.  Get the text in this area.
    QString text = cursor.selectedText();
    int length = text.length();
    std::string debug = text.toStdString();
    QChar const* data = text.data();
    // Newline, line separator, or paragraph separator.
    QRegularExpression search("(^|\\x{2029})[ \\t]*($|[^ \\t/]|/[^/]|/$)");
    QRegularExpression anything("[^ \\t]");
    if (text.indexOf(search) == -1) {
      // All lines are commented out.
      QRegularExpression comment("(^|\\x{2029})([ \\t]*)// ?");
      // Find where the first comment starts.
      int newStart = text.indexOf('/');
      // Find where the last comment starts.
      int newEnd = text.lastIndexOf(comment);
      if (text[newEnd] == 0x2029) {
        ++newEnd;
      }
      endBlockLen = text.indexOf(anything, newEnd) - newEnd;
      // Work out where to select again.
      if (startPosInBlock <= newStart) {
        // Start doesn't move.
      } else if (startPosInBlock == newStart + 1) {
        // Move back 1.
        start -= 1;
      } else if (startPosInBlock == newStart + 2 || text[newStart + 2] != ' ') {
        // Move back 2.
        start -= 2;
      } else {
        // Move back 3.
        start -= 3;
      }
      if (text[newEnd + endBlockLen + 2] == ' ') {
        if (endPosInBlock <= endBlockLen) {
          // Move forward 3.
          end += 3;
        } else if (endPosInBlock == endBlockLen + 1) {
          // Move forward 2.
          end += 2;
        } else if (endPosInBlock == endBlockLen + 2) {
          // Move forward 1.
          end += 1;
        } else {
          // End doesn't move.
        }
      } else {
        if (endPosInBlock <= endBlockLen) {
          // Move forward 2.
          end += 2;
        } else if (endPosInBlock == endBlockLen + 1) {
          // Move forward 1.
          end += 1;
        } else {
          // End doesn't move.
        }
      }
      // Do the replacement.
      text.replace(comment, "\\1\\2");
      end -= length - text.length();
    } else {
      // At least one line is uncommented.
      QRegularExpression comment("(^|\\x{2029})([ \\t]*)");
      QRegularExpression other("(^|\\x{2029})");
      // Find where the first line starts.
      int newStart = text.indexOf(anything);
      // Find where the last line starts.
      int newEnd = text.lastIndexOf(comment);
      if (text[newEnd] == 0x2029) {
        ++newEnd;
      }
      endBlockLen = text.indexOf(anything, newEnd) - newEnd;
      if (startPosInBlock >= newStart) {
        start += 3;
      }
      if (endPosInBlock < endBlockLen) {
        end -= 3;
      }
      text.replace(comment, "\\1\\2// ");
      end += text.length() - length;
    }
    debug = text.toStdString();
    cursor.insertText(text);
    cursor.setPosition(start, QTextCursor::MoveAnchor);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    editor->setTextCursor(cursor);
  }
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event) {
  int count = ui_->tabWidget->count();
  switch (event->type()) {
  case QKeyEvent::KeyPress:
    switch (static_cast<QKeyEvent*>(event)->key()) {
    case Qt::Key_Down:
      if (popup_) {
        int nextRow = qMin(popup_->currentRow() + 1, popup_->count() - 1);
        popup_->setCurrentRow(nextRow);
        updateGhostTextFromPopup();
        return true;
      } else if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ShiftModifier) {
          // Move the selection up.
          if (EditorWidget* editor = getCurrentEditor()) {
            editor->moveSelection(1);
          }
        } else {
          // Scroll up.
          scrollByLines(1);
        }
        return true;
      }
      break;
    case Qt::Key_Up:
      if (popup_) {
        int prevRow = qMax(popup_->currentRow() - 1, 0);
        popup_->setCurrentRow(prevRow);
        updateGhostTextFromPopup();
        return true;
      } else if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ShiftModifier) {
          // Move the selection down.
          if (EditorWidget* editor = getCurrentEditor()) {
            editor->moveSelection(-1);
          }
        } else {
          // Scroll down.
          scrollByLines(-1);
        }
        return true;
      }
      break;
    case Qt::Key_Enter:
    case Qt::Key_Return:
      if (popup_) {
        replaceSuggestion();
        return true;
      }
      break;
    case Qt::Key_Escape:
      if (popup_ || paramHint_ || (getCurrentEditor() && getCurrentEditor()->hasGhostText())) {
        hidePopup();
        hideParamHint();
        return true;
      }
      break;
    case Qt::Key_Tab:
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        if (count > 0) {
          // Tab switcher forwards.
          if (ui_->actionMRU->isChecked() && mru_.size() >= count) {
            ++mruIndex_;
            if (mruIndex_ >= count) {
              mruIndex_ = 0;
            }
            int mruPos = count - 1 - mruIndex_;
            if (mruPos >= 0 && mruPos < mru_.size()) {
              ui_->tabWidget->setCurrentIndex(mru_[mruPos]);
            }
          } else {
            ui_->tabWidget->setCurrentIndex((getCurrentIndex() + 1) % count);
          }
        }
        // Stop propagation.
        return true;
      } else if (popup_ || (getCurrentEditor() && getCurrentEditor()->hasGhostText())) {
        // Accept VSCode-style inline recommendation or popup item with Tab.
        replaceSuggestion();
        return true;
      }
      break;
    case Qt::Key_Plus:
    case Qt::Key_Equal:
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        zoomEditors(1);
        return true;
      }
      break;
    case Qt::Key_Minus:
    case Qt::Key_Underscore:
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        zoomEditors(-1);
        return true;
      }
      break;
    case Qt::Key_1:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(0);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_2:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(1);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_3:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(2);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_4:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(3);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_5:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(4);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_6:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(5);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_7:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(6);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_8:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(7);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_9:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(8);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_0:
      // What is DRY code?
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        // Jump to tab.
        ui_->tabWidget->setCurrentIndex(9);
        // Stop propagation.
        return true;
      }
      break;
    case Qt::Key_Backtab:
      if (static_cast<QKeyEvent*>(event)->modifiers() & Qt::ControlModifier) {
        if (count > 0) {
          // Tab switcher backwards.
          if (ui_->actionMRU->isChecked() && mru_.size() >= count) {
            --mruIndex_;
            if (mruIndex_ < 0) {
              mruIndex_ = count - 1;
            }
            int mruPos = count - 1 - mruIndex_;
            if (mruPos >= 0 && mruPos < mru_.size()) {
              ui_->tabWidget->setCurrentIndex(mru_[mruPos]);
            }
          } else {
            ui_->tabWidget->setCurrentIndex((getCurrentIndex() - 1 + count) % count);
          }
        }
        // Stop propagation.
        return true;
      }
      break;
    }
    break;
  case QKeyEvent::KeyRelease:
    switch (static_cast<QKeyEvent*>(event)->key()) {
    case Qt::Key_Control:
      // If they release ctrl, reset the MRU switcher, regardless of what else is happening.
      mruIndex_ = 0;
      break;
    }
    break;
  case QEvent::ApplicationDeactivate:
    if (!initializing_ && ui_->actionAutoSave->isChecked()) {
      autoSaveModifiedTabs();
    }
    break;
  }
  // Pass it on.
  return QMainWindow::eventFilter(watched, event);
}

void MainWindow::on_actionClose_triggered() {
  hidePopup();
  hideParamHint();

  bool canClose = true;
  int cur = getCurrentIndex();
  if (cur < 0) {
    return;
  }

  if (isFileModified() && !isFileEmpty()) {
    QString message = (!isNewFile())
      ? tr("Save changes to %1?").arg(fileNames_.at(cur))
      : tr("Save changes to a new file?");
    int result = QMessageBox::question(this,
                                       QCoreApplication::applicationName(),
                                       message,
                                       QMessageBox::Yes | QMessageBox::No
                                                        | QMessageBox::Cancel);
    switch (result) {
      case QMessageBox::Yes:
        on_actionSave_triggered();
        canClose = !isFileModified();
        break;
      case QMessageBox::No:
        canClose = true;
        break;
      case QMessageBox::Cancel:
        canClose = false;
        break;
    }
  }

  if (canClose) {
    parseFile(getCurrentEditor()->toPlainText(), false);
    editors_.remove(cur);
    fileNames_.removeAt(cur);
    ui_->tabWidget->removeTab(cur);

    if (fileNames_.count() == 0) {
      on_actionNewGM_triggered();
    }
  }

  updateTitle();
  startWord();
}

void MainWindow::on_actionQuit_triggered() {
  bool canClose = true;
  int cur = getCurrentIndex();

  for (int i = 0, j = ui_->tabWidget->count(); i != j; ++i) {
    ui_->tabWidget->setCurrentIndex(i);
    if (isFileModified() && !isFileEmpty()) {
      QString message = (!isNewFile())
        ? tr("Save changes to %1?").arg(fileNames_.at(i))
        : tr("Save changes to a new file?");
      int result = QMessageBox::question(this,
                                         QCoreApplication::applicationName(),
                                         message,
                                         QMessageBox::Yes | QMessageBox::No
                                                          | QMessageBox::Cancel);
      switch (result) {
        case QMessageBox::Yes:
          on_actionSave_triggered();
          canClose = canClose && !isFileModified();
          break;
        case QMessageBox::No:
          break;
        case QMessageBox::Cancel:
          canClose = false;
          break;
      }
    }
  }

  if (canClose) {
    QApplication::instance()->quit();
  } else if (cur != -1) {
    ui_->tabWidget->setCurrentIndex(cur);
    updateTitle();
  }
}

void MainWindow::on_actionSave_triggered() {
  if (!getCurrentEditor()) {
    return;
  }
  if (isNewFile()) {
    on_actionSaveAs_triggered();
    return;
  }

  QFile file(fileNames_[getCurrentIndex()]);
  if (!file.open(QIODevice::WriteOnly)) {
    QString message =
      tr("Could not save to %1: %2.").arg(fileNames_[getCurrentIndex()], file.errorString());
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          message,
                          QMessageBox::Ok);
    return;
  }

  QTextStream output(&file);
  output.setCodec(QTextCodec::codecForName("Windows-1251"));
  output << getCurrentEditor()->toPlainText();
  file.close();
  setFileModified(false);
  if (ui_->sidebarStack->isVisible() && ui_->sidebarStack->currentIndex() == 2) {
    ui_->gitPanel->refresh();
  }
}

void MainWindow::on_actionSaveAs_triggered() {
  QSettings settings;
  QString dir = settings.value("LastSaveDir", "../gamemodes").toString();

  QString caption = tr("Save File As");
  QString filter = tr("Pawn scripts (*.pwn *.inc)");
  QString fileName = QFileDialog::getSaveFileName(this, caption, dir, filter);

  if (fileName.isEmpty()) {
    return;
  }

  QFileInfo fileInfo(fileName);
  dir = fileInfo.dir().path();
  settings.setValue("LastSaveDir", dir);

  ui_->tabWidget->setTabText(getCurrentIndex(), QFileInfo(fileInfo).fileName());
  fileNames_[getCurrentIndex()] = fileName;
  return on_actionSave_triggered();
}

void MainWindow::on_actionFind_triggered() {
  if (!getCurrentEditor()) {
    return;
  }
  int found = 0;
  {
    FindDialog dialog;
    dialog.exec();
    found = dialog.result();
  }
  switch (found) {
  case 1:
    // "Find".
    findStart_ = getCurrentEditor()->textCursor().position();
    findRound_ = 0;
    on_actionFindNext_triggered();
    break;
  case 2:
    // "Replace".
    findStart_ = getCurrentEditor()->textCursor().position();
    findRound_ = 0;
    on_actionReplaceNext_triggered();
    break;
  case 3:
    // "All".
    findStart_ = getCurrentEditor()->textCursor().position();
    findRound_ = 0;
    on_actionReplaceAll_triggered();
    break;
  }
}

void MainWindow::on_actionFindNext_triggered() {
  if (!getCurrentEditor()) {
    return;
  }
  FindDialog dialog;
  QTextDocument::FindFlags flags;

  if (dialog.matchCase()) {
    flags |= QTextDocument::FindCaseSensitively;
  }
  if (dialog.matchWholeWords()) {
    flags |= QTextDocument::FindWholeWords;
  }
  if (dialog.searchBackwards()) {
    flags |= QTextDocument::FindBackward;
  }

  QTextCursor current = getCurrentEditor()->textCursor();
  QTextCursor next;

  if (dialog.useRegExp()) {
    Qt::CaseSensitivity sens = dialog.matchCase()? Qt::CaseSensitive:
                                                   Qt::CaseInsensitive;
    QRegExp regexp(dialog.findWhatText(), sens);
    next = getCurrentEditor()->document()->find(regexp, current, flags);
  } else {
    next = getCurrentEditor()->document()->find(dialog.findWhatText(), current, flags);
  }

  bool found = !next.isNull() &&
    (findRound_ == 0 || next.position() < findStart_);

  if (!found && findRound_ > 0) {
    QString string = dialog.findWhatText();
    QString message = tr("No matching text found for \"%1\".").arg(string);
    QMessageBox::information(this,
                              QCoreApplication::applicationName(),
                              message,
                              QMessageBox::Ok);
    findStart_ = next.position();
    findRound_ = 0;
    return;
  }

  if (!found && findRound_ == 0) {
    next = current;
    if (dialog.searchBackwards()) {
      next.movePosition(QTextCursor::End);
    } else {
      next.movePosition(QTextCursor::Start);
    }
  }

  getCurrentEditor()->setTextCursor(next);

  if (!found && findRound_ == 0) {
    findRound_++;
    on_actionFindNext_triggered();
  }
}

void MainWindow::on_actionReplaceNext_triggered() {
  if (!getCurrentEditor()) {
    return;
  }
  FindDialog dialog;
  QTextDocument::FindFlags flags;

  if (dialog.matchCase()) {
    flags |= QTextDocument::FindCaseSensitively;
  }
  if (dialog.matchWholeWords()) {
    flags |= QTextDocument::FindWholeWords;
  }
  if (dialog.searchBackwards()) {
    flags |= QTextDocument::FindBackward;
  }

  QTextCursor current = getCurrentEditor()->textCursor();
  QTextCursor next;

  if (dialog.useRegExp()) {
    Qt::CaseSensitivity sens = dialog.matchCase()? Qt::CaseSensitive:
                                                   Qt::CaseInsensitive;
    QRegExp regexp(dialog.findWhatText(), sens);
    next = getCurrentEditor()->document()->find(regexp, current, flags);
  } else {
    next = getCurrentEditor()->document()->find(dialog.findWhatText(), current, flags);
  }

  bool found = !next.isNull() &&
    (findRound_ == 0 || next.position() < findStart_);

  if (!found && findRound_ > 0) {
    QString string = dialog.findWhatText();
    QString message = tr("No matching text found for \"%1\".").arg(string);
    QMessageBox::information(this,
                              QCoreApplication::applicationName(),
                              message,
                              QMessageBox::Ok);
    findStart_ = next.position();
    findRound_ = 0;
    return;
  }

  if (!found && findRound_ == 0) {
    next = current;
    if (dialog.searchBackwards()) {
      next.movePosition(QTextCursor::End);
    } else {
      next.movePosition(QTextCursor::Start);
    }
  }

  getCurrentEditor()->setTextCursor(next);
  
  if (next.hasSelection()) {
    next.insertText(dialog.replaceText());
  }

  if (!found && findRound_ == 0) {
    findRound_++;
    on_actionReplaceNext_triggered();
  }
}

void MainWindow::on_actionReplaceAll_triggered() {
  if (!getCurrentEditor()) {
    return;
  }
  FindDialog dialog;
  QTextDocument::FindFlags flags;
  bool first = true;

  if (dialog.matchCase()) {
    flags |= QTextDocument::FindCaseSensitively;
  }
  if (dialog.matchWholeWords()) {
    flags |= QTextDocument::FindWholeWords;
  }
  if (dialog.searchBackwards()) {
    flags |= QTextDocument::FindBackward;
  }

  for ( ; ; ) {
    QTextCursor current = getCurrentEditor()->textCursor();
    QTextCursor next;

    if (dialog.useRegExp()) {
      Qt::CaseSensitivity sens = dialog.matchCase()? Qt::CaseSensitive:
                                                     Qt::CaseInsensitive;
      QRegExp regexp(dialog.findWhatText(), sens);
      next = getCurrentEditor()->document()->find(regexp, current, flags);
    } else {
      next = getCurrentEditor()->document()->find(dialog.findWhatText(), current, flags);
    }

    bool found = !next.isNull() &&
      (findRound_ == 0 || next.position() < findStart_);

    if (!found && findRound_ > 0) {
      QString string = dialog.findWhatText();
      QString message = tr("All instances replaced.");
      QMessageBox::information(this,
                                QCoreApplication::applicationName(),
                                message,
                                QMessageBox::Ok);
      findStart_ = next.position();
      findRound_ = 0;
      return;
    }

    if (!found && findRound_ == 0) {
      next = current;
      if (dialog.searchBackwards()) {
        next.movePosition(QTextCursor::End);
      } else {
        next.movePosition(QTextCursor::Start);
      }
    }

    getCurrentEditor()->setTextCursor(next);
    
    if (next.hasSelection()) {
      if (first) {
        next.beginEditBlock();
        first = false;
      } else {
        next.joinPreviousEditBlock();
      }
      next.insertText(dialog.replaceText());
      next.endEditBlock();
    }

    if (!found && findRound_ == 0) {
      findRound_++;
    }
  }
}

void MainWindow::on_actionGoToLine_triggered() {
  if (!getCurrentEditor()) {
    return;
  }
  GoToDialog dialog;
  dialog.exec();
  getCurrentEditor()->jumpToLine(dialog.targetLineNumber());
}

void MainWindow::on_actionEditorFont_triggered() {
  if (!getCurrentEditor()) {
    return;
  }
  QFontDialog fontDialog(this);

  bool ok = false;
  QFont newFont = fontDialog.getFont(&ok, getCurrentEditor()->font(), this,
                                     tr("Editor Font"));

  if (ok) {
    getCurrentEditor()->setFont(newFont);
  }
}

void MainWindow::on_actionOutputFont_triggered() {
  QFontDialog fontDialog(this);

  bool ok = false;
  QFont newFont = fontDialog.getFont(&ok, ui_->output->font(), this,
  tr("Output Font"));

  if (ok) {
    ui_->output->setFont(newFont);
  }
}

void MainWindow::applyTheme(AppTheme theme) {
  currentTheme_ = theme;
  QPalette pal = Theme::buildPalette(theme, defaultPalette);
  qApp->setPalette(pal);
  ui_->outerWidget->setPalette(pal);
  qApp->setStyleSheet(Theme::applicationStyleSheet(theme));

  ui_->projectExplorer->setTheme(theme);
  ui_->searchPanel->setTheme(theme);
  ui_->gitPanel->setTheme(theme);
  ui_->output->setTheme(theme);
  if (symbolOutline_) symbolOutline_->setTheme(theme);
  if (includeGraph_) includeGraph_->setTheme(theme);
  if (problemsPanel_) problemsPanel_->setTheme(theme);
  if (referencesPanel_) referencesPanel_->setTheme(theme);
  updateActivityBarTheme(theme);
  updateOutputPanelTheme(theme);
}

void MainWindow::setTheme(AppTheme theme) {
  QSettings settings;
  Theme::saveToSettings(settings, theme);

  ui_->actionThemeNativeLight->setChecked(theme == AppTheme::NativeLight);
  ui_->actionThemeNativeDark->setChecked(theme == AppTheme::NativeDark);
  ui_->actionThemeModern->setChecked(theme == AppTheme::QawnoModern);

  setUpdatesEnabled(false);
  applyTheme(theme);

  EditorWidget* current = getCurrentEditor();
  for (auto ed : editors_) {
    // Only rehighlight the currently visible tab synchronously for an instant theme switch.
    ed->setTheme(theme, ed == current);
  }
  setUpdatesEnabled(true);

  // Rehighlight background tabs asynchronously on the next tick.
  QTimer::singleShot(0, this, [this, current]() {
    for (auto ed : editors_) {
      if (ed && ed != current) {
        ed->rehighlight();
      }
    }
  });
}

void MainWindow::on_actionThemeNativeLight_triggered() {
  setTheme(AppTheme::NativeLight);
}

void MainWindow::on_actionThemeNativeDark_triggered() {
  setTheme(AppTheme::NativeDark);
}

void MainWindow::on_actionThemeModern_triggered() {
  setTheme(AppTheme::QawnoModern);
}

void MainWindow::updateOutputPanelTheme(AppTheme theme) {
  QFont titleFont = ui_->outputTitleLabel->font();
  titleFont.setBold(true);
  ui_->outputTitleLabel->setFont(titleFont);

  ui_->outputHeader->setStyleSheet(Theme::outputHeaderStyleSheet(theme));
}

void MainWindow::showOutputPanel() {
  ui_->outputContainer->setVisible(true);
  ui_->actionToggleOutput->setChecked(true);
  QList<int> sizes = ui_->splitter->sizes();
  if (sizes.size() >= 2 && sizes[1] == 0) {
    int total = sizes[0] + sizes[1];
    int outHeight = qMin(180, total / 3);
    if (outHeight < 80) {
      outHeight = 140;
    }
    sizes[0] = qMax(100, total - outHeight);
    sizes[1] = outHeight;
    ui_->splitter->setSizes(sizes);
  }
}

void MainWindow::onCloseOutputClicked() {
  ui_->outputContainer->setVisible(false);
  ui_->actionToggleOutput->setChecked(false);
}

void MainWindow::onClearOutputClicked() {
  ui_->output->clear();
  ui_->output->resetErrorCounter();
}

void MainWindow::on_actionToggleOutput_triggered() {
  if (ui_->actionToggleOutput->isChecked()) {
    showOutputPanel();
  } else {
    onCloseOutputClicked();
  }
}

void MainWindow::on_actionMRU_triggered() {
  QSettings settings;
  bool useDarkMode = !settings.value("MRU", false).toBool();
  settings.setValue("MRU", useDarkMode);
}

void MainWindow::on_actionToggleExplorer_triggered() {
  bool visible = ui_->actionToggleExplorer->isChecked();
  if (visible) {
    showSidebarPage(ui_->sidebarStack->currentIndex(), false);
  } else {
    ui_->sidebarStack->setVisible(false);
    ui_->btnActivityExplorer->setChecked(false);
    ui_->btnActivitySearch->setChecked(false);
    ui_->btnActivityGit->setChecked(false);
  }
}

void MainWindow::on_actionCompiler_triggered() {
  Compiler compiler;
  CompilerSettingsDialog dialog;

  dialog.setCompilerPath(compiler.path());
  dialog.setCompilerOptions(compiler.options().join(" "));

  dialog.exec();

  if (dialog.result() == QDialog::Accepted) {
    compiler.setPath(dialog.compilerPath());
    compiler.setOptions(dialog.compilerOptions());
  }
}

void MainWindow::on_actionServer_triggered() {
  ServerSettingsDialog dialog;

  dialog.setServerPath(server_.path());
  dialog.setServerOptions(server_.options().join(" "));
  dialog.setServerExtras(server_.extras().join(" "));

  dialog.exec();

  if (dialog.result() == QDialog::Accepted) {
    server_.setPath(dialog.serverPath());
    server_.setOptions(dialog.serverOptions());
    server_.setExtras(dialog.serverExtras());
  }
}

void MainWindow::on_actionSaveAll_triggered() {
  int cur = getCurrentIndex(), count = fileNames_.count();
  if (count == 0) {
    return;
  }
  bool anySaved = false;
  // Save only modified or unsaved tabs without unnecessary tab switching.
  for (int i = 0; i != count; ++i) {
    EditorWidget* ed = editors_[i];
    if (!ed) continue;
    if (fileNames_[i].isEmpty()) {
      if (ed->document()->isModified()) {
        ui_->tabWidget->setCurrentIndex(i);
        on_actionSaveAs_triggered();
        anySaved = true;
      }
    } else if (ed->document()->isModified()) {
      QFile file(fileNames_[i]);
      if (file.open(QIODevice::WriteOnly)) {
        QTextStream out(&file);
        out.setCodec(QTextCodec::codecForName("Windows-1251"));
        out << ed->toPlainText();
        file.close();
        ed->document()->setModified(false);
        ui_->tabWidget->setTabText(i, QFileInfo(fileNames_[i]).fileName());
        anySaved = true;
      }
    }
  }
  if (ui_->tabWidget->currentIndex() != cur && cur >= 0 && cur < ui_->tabWidget->count()) {
    ui_->tabWidget->setCurrentIndex(cur);
  }
  if (anySaved) {
    updateTitle();
  }
}

void MainWindow::appendOutputText(const QString& text) {
  if (text.isEmpty()) {
    return;
  }
  QTextCursor c = ui_->output->textCursor();
  c.movePosition(QTextCursor::End);
  c.insertText(text);
  ui_->output->setTextCursor(c);
  ui_->output->ensureCursorVisible();
}

void MainWindow::startCompile(bool runAfter) {
  if (fileNames_.isEmpty()) {
    return;
  }
  if (compileProcess_ && compileProcess_->state() != QProcess::NotRunning) {
    statusBar()->showMessage(tr("Compilation already in progress..."), 3000);
    return;
  }

  on_actionSaveAll_triggered();
  showOutputPanel();

  Compiler compiler;
  const QString& fileName = fileNames_[markedIndex_ == -1 ? getCurrentIndex() : markedIndex_];
  compilingFile_ = fileName;
  runAfterCompile_ = runAfter;

  QString command = compiler.commandFor(fileName);
  ui_->output->clear();
  ui_->output->resetErrorCounter();
  appendOutputText(command + "\n\n");

  if (compileProcess_) {
    compileProcess_->disconnect();
    compileProcess_->deleteLater();
    compileProcess_ = nullptr;
  }

  compileProcess_ = new QProcess(this);
  compileProcess_->setProcessChannelMode(QProcess::MergedChannels);
  compileProcess_->setWorkingDirectory(QCoreApplication::applicationDirPath());

  connect(compileProcess_, &QProcess::readyReadStandardOutput,
          this, &MainWindow::onCompileReadyRead);
  connect(compileProcess_, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
          this, &MainWindow::onCompileFinished);
  connect(compileProcess_, &QProcess::errorOccurred,
          this, &MainWindow::onCompileError);

  compileTimer_.start();
  statusBar()->showMessage(tr("Compiling %1...").arg(QFileInfo(fileName).fileName()));

  QStringList parts = QProcess::splitCommand(command);
  if (parts.isEmpty()) {
    appendOutputText(tr("Invalid compiler command.\n"));
    return;
  }
  QString program = parts.takeFirst();
  QFileInfo progInfo(program);
  if (progInfo.isRelative()) {
    QString resolvedProg = QDir(QCoreApplication::applicationDirPath()).filePath(program);
    if (QFileInfo::exists(resolvedProg) || QFileInfo::exists(resolvedProg + ".exe")) {
      program = QDir::toNativeSeparators(resolvedProg);
    }
  }

  // Ensure the source file's directory is always in include search paths and working dir,
  // so relative includes like #include "./src/..." always resolve cleanly on Windows.
  QString fileDir = QDir::toNativeSeparators(QFileInfo(fileName).absolutePath());
  QString appIncludeDir = QDir::toNativeSeparators(QDir(QCoreApplication::applicationDirPath()).filePath("include"));
  QString fileDirFlag = "-i" + fileDir;
  if (!parts.contains(fileDirFlag, Qt::CaseInsensitive)) {
    parts.prepend(fileDirFlag);
  }
  QString appIncFlag = "-i" + appIncludeDir;
  if (!parts.contains(appIncFlag, Qt::CaseInsensitive)) {
    parts.prepend(appIncFlag);
  }

  compileProcess_->setWorkingDirectory(fileDir);
  compileProcess_->start(program, parts, QIODevice::ReadOnly);
}

void MainWindow::onCompileReadyRead() {
  if (!compileProcess_) {
    return;
  }
  QByteArray data = compileProcess_->readAllStandardOutput();
  if (!data.isEmpty()) {
    appendOutputText(QString::fromLocal8Bit(data));
  }
}

void MainWindow::onCompileFinished(int exitCode, QProcess::ExitStatus exitStatus) {
  if (compileProcess_) {
    // Drain any remaining buffered output (ensures caption & final summary always appear).
    QByteArray remaining = compileProcess_->readAllStandardOutput();
    if (!remaining.isEmpty()) {
      appendOutputText(QString::fromLocal8Bit(remaining));
    }
    QByteArray remainingErr = compileProcess_->readAllStandardError();
    if (!remainingErr.isEmpty()) {
      appendOutputText(QString::fromLocal8Bit(remainingErr));
    }
  }

  double secs = compileTimer_.elapsed() / 1000.0;
  QString fullOut = ui_->output->toPlainText();
  applyCompilerDiagnosticsFromOutput(fullOut);
  if (problemsPanel_) {
    QString baseDir = compilingFile_.isEmpty() ? QString() : QFileInfo(compilingFile_).absolutePath();
    QVector<PawnProblem> probs = PawnIntelligence::parseCompilerOutput(fullOut, baseDir);
    problemsPanel_->setProblems(probs);
    if (bottomTabs_) {
      bottomTabs_->setTabText(1, probs.isEmpty() ? tr("Problems") : tr("Problems (%1)").arg(probs.size()));
    }
  }
  if (exitStatus == QProcess::NormalExit && exitCode == 0) {
    statusBar()->showMessage(tr("Compiled successfully in %1s").arg(secs, 0, 'f', 2), 5000);
    if (runAfterCompile_) {
      server_.run(compilingFile_);
    }
  } else {
    statusBar()->showMessage(tr("Compilation finished with exit code %1 (%2s)").arg(exitCode).arg(secs, 0, 'f', 2), 5000);
  }
  runAfterCompile_ = false;
}

void MainWindow::applyCompilerDiagnosticsFromOutput(const QString& outputText) {
  QHash<QString, QVector<EditorWidget::Diagnostic>> perFile;

  // Classic Pawn format: path\file.pwn(42) : error 001: expected token: ";", but found ...
  // Also matches warning / fatal error.
  QRegularExpression classicRe("^(.+?)\\((\\d+)(?:\\s*--\\s*\\d+)?\\)\\s*:\\s*(fatal error|error|warning)\\s+\\d+\\s*:\\s*(.+)$");
  // Modern compiler format: path/file.pwn:42:5: error: ...
  QRegularExpression modernRe("^((?:[A-Za-z]:)?[^:\\s]+\\.(?:pwn|inc|p|pawn)):(\\d+):(\\d+)\\s*:\\s*(error|warning)\\s*:\\s*(.+)$");

  QString baseDir = compilingFile_.isEmpty() ? QString() : QFileInfo(compilingFile_).absolutePath();
  QStringList lines = outputText.split('\n');

  for (const QString& rawLine : lines) {
    QString line = rawLine.trimmed();
    if (line.isEmpty()) continue;

    QString filePath;
    EditorWidget::Diagnostic d;

    QRegularExpressionMatch cm = classicRe.match(line);
    if (cm.hasMatch()) {
      filePath = cm.captured(1).trimmed();
      d.line = cm.captured(2).toInt();
      d.isWarning = (cm.captured(3).compare("warning", Qt::CaseInsensitive) == 0);
      d.message = cm.captured(4).trimmed();
    } else {
      QRegularExpressionMatch mm = modernRe.match(line);
      if (mm.hasMatch()) {
        filePath = mm.captured(1).trimmed();
        d.line = mm.captured(2).toInt();
        d.colStart = qMax(0, mm.captured(3).toInt() - 1);
        d.isWarning = (mm.captured(4).compare("warning", Qt::CaseInsensitive) == 0);
        d.message = mm.captured(5).trimmed();
      } else {
        continue;
      }
    }

    QFileInfo fi(filePath);
    if (fi.isRelative() && !baseDir.isEmpty()) {
      fi = QFileInfo(QDir(baseDir).filePath(filePath));
    }
    QString key = QDir::cleanPath(fi.absoluteFilePath()).toLower();
    perFile[key].append(d);
  }

  for (int i = 0; i < editors_.count() && i < fileNames_.count(); ++i) {
    if (!editors_[i]) continue;
    if (fileNames_[i].isEmpty()) {
      editors_[i]->clearCompilerDiagnostics();
      continue;
    }
    QString key = QDir::cleanPath(QFileInfo(fileNames_[i]).absoluteFilePath()).toLower();
    if (perFile.contains(key)) {
      editors_[i]->setCompilerDiagnostics(perFile.value(key));
    } else {
      editors_[i]->clearCompilerDiagnostics();
    }
  }
}

void MainWindow::onCompileError(QProcess::ProcessError) {
  if (compileProcess_) {
    appendOutputText("\n" + tr("Compiler error: %1\n").arg(compileProcess_->errorString()));
  }
  statusBar()->showMessage(tr("Failed to start compiler."), 5000);
  runAfterCompile_ = false;
}

void MainWindow::on_actionCompile_triggered() {
  startCompile(false);
}

void MainWindow::errorClicked() {
  QTextCursor cursor = ui_->output->textCursor();
  if (!cursor.hasSelection()) {
    return;
  }
  cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
  cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
  // Classic Pawn format:  D:\open.mp\gamemodes\mode.pwn(9) : warning 203: ...
  // Modern compiler format: --> D:\open.mp\gamemodes\mode.pwn:9:5  or  mode.pwn:9:5: error ...
  QString text = cursor.selectedText();
  QRegularExpression classicRe("^(.*?)\\((\\d+)\\)");
  QRegularExpression modernRe("(?:-->\\s*)?((?:[A-Za-z]:)?[^:\\s]+\\.(?:pwn|inc|p|pawn)):(\\d+)");
  QRegularExpressionMatch match = classicRe.match(text);
  if (!match.hasMatch()) {
    match = modernRe.match(text);
  }
  if (match.hasMatch()) {
    QString fileName = match.captured(1).trimmed();
    QString line = match.captured(2);
    ui_->output->setTextCursor(cursor);
    // Normalise the filename so we can compare it to open tabs.
    QFileInfo info(fileName);
    jumpToLine(info.absoluteFilePath(), line.toInt());
  }
}

void MainWindow::on_actionMark_triggered() {
  if (markedIndex_ == -1) {
    markedIndex_ = getCurrentIndex();
    if (markedIndex_ != -1) {
      ui_->tabWidget->setTabIcon(markedIndex_, getCurrentEditor()->style()->standardIcon(QStyle::SP_DialogApplyButton));
    }
  } else {
    ui_->tabWidget->setTabIcon(markedIndex_, QIcon(""));
    markedIndex_ = -1;
  }
}

void MainWindow::on_actionRun_triggered() {
  if (fileNames_.isEmpty()) {
    return;
  }
  server_.run(fileNames_[markedIndex_ == -1 ? getCurrentIndex() : markedIndex_]);
}

void MainWindow::on_actionCompileRun_triggered() {
  startCompile(true);
}

void MainWindow::on_actionNextErr_triggered() {
  ui_->output->advanceErrorCounter();
}

void MainWindow::on_actionAbout_triggered() {
  AboutDialog dialog;
  dialog.exec();
}

void MainWindow::on_actionAboutQt_triggered() {
  QMessageBox::aboutQt(this);
}

void MainWindow::on_editor_cursorPositionChanged() {
  if (!getCurrentEditor()) {
    return;
  }
  hidePopup();
  prevWord_ = initialWord_;
  prevEnd_ = wordEnd_;
  startWord();
  updateParameterHint();
  QTextCursor cursor = getCurrentEditor()->textCursor();
  int line = cursor.blockNumber() + 1;
  int column = cursor.columnNumber() + 1;
  int selected = cursor.selectionEnd() - cursor.selectionStart();
  if (auto* sb = qobject_cast<StatusBar*>(statusBar())) {
    sb->setCursorPosition(line, column, selected);
  }
}

void MainWindow::closeEvent(QCloseEvent *event) {
  on_actionQuit_triggered();
  if (isFileEmpty()) {
    event->accept();
  } else {
    event->ignore();
  }
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
  if (event->mimeData()->hasUrls()) {
    event->acceptProposedAction();
  }
}

void MainWindow::dropEvent(QDropEvent *event) {
  QList<QUrl> urls = event->mimeData()->urls();
  foreach (QUrl url, urls) {
    if (url.isLocalFile()) {
      QString localPath = url.toLocalFile();
      if (QFileInfo(localPath).isDir()) {
        openFolder(localPath);
      } else {
        tryLoadFile(localPath);
      }
    }
  }
}

const QString& MainWindow::getCurrentName() const {
  static QString none = "";
  int idx = getCurrentIndex();
  if (idx < 0 || idx >= fileNames_.size()) {
    return none;
  }
  return fileNames_[idx];
}

EditorWidget* MainWindow::getCurrentEditor() const {
  int idx = getCurrentIndex();
  if (idx < 0 || idx >= editors_.size()) {
    return nullptr;
  }
  return editors_[idx];
}

int MainWindow::getCurrentIndex() const {
  return ui_->tabWidget->currentIndex();
}

void MainWindow::updateTitle() {
  QString title;

  if (fileNames_.isEmpty()) {
    title = "No File";
  } else if (isNewFile()) {
    if (isFileModified()) {
      title = "Untitled File *";
    } else {
      title = "Untitled File";
    }
  } else {
    title = QFileInfo(fileNames_[getCurrentIndex()]).fileName();
    if (isFileModified()) {
      title.append(" *");
    }
    ui_->tabWidget->setTabText(getCurrentIndex(), title);
  }
  title.append(" - ");
  title.append(QCoreApplication::applicationName());

  setWindowTitle(title);
}

int MainWindow::tryLoadFile(const QString &fileName) {
  QFileInfo targetInfo(fileName);
  for (int i = fileNames_.count(); i--; ) {
    if (!fileNames_[i].isEmpty() && QFileInfo(fileNames_[i]) == targetInfo) {
      ui_->tabWidget->setCurrentIndex(i);
      // It wasn't loaded (but is open).
      return -1;
    }
  }

  return loadFile(fileName) ? 1 : 0;
}

void MainWindow::jumpToLine(const QString& fileName, int line) {
  if (tryLoadFile(fileName)) {
    // Was just opened, or was already open.  Either way, we're now on the correct tab.
    if (EditorWidget* editor = getCurrentEditor()) {
      editor->jumpToLine(line);
    }
  }
}

bool MainWindow::loadFile(const QString &fileName, const char* encoding) {
  bool nu = fileName.startsWith(".");
  QFile file(fileName);
  if (!file.open(QIODevice::ReadOnly)) {
    QString message = tr("Could not open %1: %2.").arg(fileName)
                                                  .arg(file.errorString());
    QMessageBox::critical(this,
                          QCoreApplication::applicationName(),
                          message,
                          QMessageBox::Ok);
    return false;
  }

  QTextStream input(&file);
  input.setCodec(QTextCodec::codecForName(encoding));

  fileNames_.push_back(nu ? "" : fileName);
  QString path = nu ? QString("New %1").arg(++newCount_) : fileName;
  createTab(nu ? path : file.fileName(), path);
  editors_.last()->setPlainText(input.readAll());
  parseFile(editors_.last()->toPlainText(), true);
  editors_.last()->runRealtimeSyntaxCheck();
  if (!initializing_) {
    rebuildCodeIndex();
  }
  setFileModified(false);
  file.close();

  return true;
}

bool MainWindow::isNewFile() const {
  return fileNames_.isEmpty() || fileNames_[getCurrentIndex()].isEmpty();
}

bool MainWindow::isFileModified() const {
  return !editors_.isEmpty() && editors_[getCurrentIndex()]->document()->isModified();
}

void MainWindow::setFileModified(bool isModified) {
  if (!editors_.isEmpty()) {
    editors_[getCurrentIndex()]->document()->setModified(isModified);
    updateTitle();
  }
}

bool MainWindow::isFileEmpty() const {
  if (editors_.isEmpty()) {
    return true;
  }
  QTextDocument *document = editors_[getCurrentIndex()]->document();
  return document->isEmpty()
    || (isNewFile() && !document->toPlainText().contains(QRegExp("\\S")));
}

void MainWindow::createTab(const QString& title, const QString& tooltip) {
  mru_.push(ui_->tabWidget->count());
  QWidget* tab = new QWidget();
  QHBoxLayout* horizontalLayout = new QHBoxLayout(tab);
  horizontalLayout->setObjectName(QString::fromUtf8("horizontalLayout"));
  horizontalLayout->setMargin(0);
  EditorWidget* editor = new EditorWidget(tab);
  editor->setObjectName(QString::fromUtf8("editor"));
  QSizePolicy sizePolicy2(QSizePolicy::Expanding, QSizePolicy::Expanding);
  sizePolicy2.setHorizontalStretch(0);
  sizePolicy2.setVerticalStretch(0);
  sizePolicy2.setHeightForWidth(editor->sizePolicy().hasHeightForWidth());
  editor->setSizePolicy(sizePolicy2);
  editor->setAcceptDrops(false);
  horizontalLayout->addWidget(editor);
  ui_->tabWidget->addTab(tab, QString());
  int idx = ui_->tabWidget->indexOf(tab);
  ui_->tabWidget->setTabText(idx, title);
  ui_->tabWidget->setTabToolTip(idx, tooltip);
  editor->setTheme(currentTheme_);
  editor->setHoverProvider([this](const QString& sym) {
    return hoverHtmlForSymbol(sym);
  });
  connect(editor, &EditorWidget::goToDefinitionRequested,
          this, &MainWindow::goToDefinitionForSymbol);
  connect(editor, &EditorWidget::zoomRequested,
          this, &MainWindow::zoomEditors);
  editors_.push_back(editor);
  editor->focusWidget();
  connect(editor, SIGNAL(textChanged()), SLOT(on_editor_textChanged()));
  connect(editor, SIGNAL(cursorPositionChanged()), SLOT(on_editor_cursorPositionChanged()));
  ui_->tabWidget->setCurrentIndex(ui_->tabWidget->count() - 1);
  editor->setFocus(Qt::OtherFocusReason);
}


// ============================================================================
// PAWN Intelligence, Command Palette, Outline, Includes, Problems & References
// ============================================================================

void MainWindow::setupIntelligencePanels() {
  // 1. Debounced incremental intelligence & code-index timers (never block typing).
  intelligenceTimer_ = new QTimer(this);
  intelligenceTimer_->setSingleShot(true);
  intelligenceTimer_->setInterval(450);
  connect(intelligenceTimer_, &QTimer::timeout,
          this, &MainWindow::onIntelligenceDebounceTimeout);

  codeIndexTimer_ = new QTimer(this);
  codeIndexTimer_->setSingleShot(true);
  codeIndexTimer_->setInterval(700);
  connect(codeIndexTimer_, &QTimer::timeout,
          this, &MainWindow::rebuildCodeIndex);

  autoSaveTimer_ = new QTimer(this);
  autoSaveTimer_->setSingleShot(true);
  autoSaveTimer_->setInterval(1200);
  connect(autoSaveTimer_, &QTimer::timeout,
          this, &MainWindow::autoSaveModifiedTabs);

  // 2. Add Symbol Outline & Include Dependencies buttons to the Activity Bar.
  auto makeActBtn = [this](const QString& tip) -> QToolButton* {
    QToolButton* btn = new QToolButton(ui_->activityBar);
    btn->setMinimumSize(44, 40);
    btn->setToolTip(tip);
    btn->setCheckable(true);
    btn->setAutoRaise(true);
    return btn;
  };
  btnActivityOutline_ = makeActBtn(tr("Symbol Outline (Ctrl+T)"));
  btnActivityIncludes_ = makeActBtn(tr("Include Dependencies & Manager"));
  ui_->activityBarLayout->insertWidget(3, btnActivityOutline_);
  ui_->activityBarLayout->insertWidget(4, btnActivityIncludes_);
  connect(btnActivityOutline_, &QToolButton::clicked, this, &MainWindow::onActivityOutlineClicked);
  connect(btnActivityIncludes_, &QToolButton::clicked, this, &MainWindow::onActivityIncludesClicked);

  // 3. Add Symbol Outline & Include Graph widgets to sidebarStack.
  symbolOutline_ = new SymbolOutlineWidget(ui_->sidebarStack);
  includeGraph_ = new IncludeGraphWidget(ui_->sidebarStack);
  ui_->sidebarStack->addWidget(symbolOutline_); // index 3
  ui_->sidebarStack->addWidget(includeGraph_);  // index 4

  connect(symbolOutline_, &SymbolOutlineWidget::symbolActivated,
          this, [this](const QString& filePath, int line) {
    if (!filePath.isEmpty()) {
      jumpToLine(filePath, line);
    } else if (EditorWidget* ed = getCurrentEditor()) {
      ed->jumpToLine(line);
      ed->setFocus(Qt::OtherFocusReason);
    }
  });
  connect(includeGraph_, &IncludeGraphWidget::fileOpenRequested,
          this, [this](const QString& filePath, int line) {
    jumpToLine(filePath, line);
  });
  connect(includeGraph_, &IncludeGraphWidget::refreshRequested,
          this, &MainWindow::refreshIncludeGraph);

  // 4. Upgrade bottom output container to tabbed panel: Output | Problems | References.
  bottomTabs_ = new QTabWidget(ui_->outputContainer);
  bottomTabs_->setDocumentMode(true);
  ui_->outputLayout->removeWidget(ui_->output);
  problemsPanel_ = new ProblemsPanelWidget(bottomTabs_);
  referencesPanel_ = new ReferencesPanelWidget(bottomTabs_);

  bottomTabs_->addTab(ui_->output, tr("Output"));
  bottomTabs_->addTab(problemsPanel_, tr("Problems"));
  bottomTabs_->addTab(referencesPanel_, tr("References"));
  ui_->outputLayout->addWidget(bottomTabs_, 1);

  connect(problemsPanel_, &ProblemsPanelWidget::problemActivated,
          this, [this](const QString& filePath, int line) {
    jumpToLine(filePath, line);
  });
  connect(referencesPanel_, &ReferencesPanelWidget::referenceActivated,
          this, [this](const QString& filePath, int line) {
    jumpToLine(filePath, line);
  });

  // 5. Enhance the right-side Native Browser with search filter, preview, and context menu.
  QWidget* nativeContainer = new QWidget(ui_->divider);
  QVBoxLayout* nativeLayout = new QVBoxLayout(nativeContainer);
  nativeLayout->setContentsMargins(0, 0, 0, 0);
  nativeLayout->setSpacing(0);

  nativeFilterEdit_ = new QLineEdit(nativeContainer);
  nativeFilterEdit_->setPlaceholderText(tr("Filter natives..."));
  nativeFilterEdit_->setClearButtonEnabled(true);

  nativePreviewLabel_ = new QLabel(nativeContainer);
  nativePreviewLabel_->setWordWrap(true);
  nativePreviewLabel_->setMargin(6);
  nativePreviewLabel_->setMaximumHeight(72);
  nativePreviewLabel_->setText(tr("Select a native to inspect signature & source."));

  int fnIndex = ui_->divider->indexOf(ui_->functions);
  ui_->functions->setParent(nativeContainer);
  ui_->functions->setContextMenuPolicy(Qt::CustomContextMenu);
  nativeLayout->addWidget(nativeFilterEdit_);
  nativeLayout->addWidget(ui_->functions, 1);
  nativeLayout->addWidget(nativePreviewLabel_);
  ui_->divider->insertWidget(fnIndex >= 0 ? fnIndex : 2, nativeContainer);

  connect(nativeFilterEdit_, &QLineEdit::textChanged,
          this, &MainWindow::onNativeFilterChanged);
  connect(ui_->functions, &QListWidget::customContextMenuRequested,
          this, &MainWindow::onNativeContextMenu);
}

void MainWindow::syncCompilerIncludeDirs() {
  Compiler compiler;
  QStringList dirs;
  QString qDir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
  for (const QString& opt : compiler.options()) {
    QString clean = opt.trimmed();
    if (clean.startsWith('"') && clean.endsWith('"') && clean.length() >= 2) {
      clean = clean.mid(1, clean.length() - 2);
    }
    if (clean.startsWith("-i", Qt::CaseInsensitive) && clean.length() > 2) {
      QString path = clean.mid(2);
      path.replace("%q", qDir);
      if (!path.contains('%') && QDir(path).exists()) {
        dirs.append(path);
      }
    }
  }
  intelligence_.setExtraIncludeDirs(dirs);
}

void MainWindow::onIntelligenceDebounceTimeout() {
  refreshIntelligenceForCurrentFile(false);
}

void MainWindow::refreshIntelligenceForCurrentFile(bool includeRecursive) {
  EditorWidget* editor = getCurrentEditor();
  int idx = getCurrentIndex();
  if (!editor || idx < 0 || idx >= fileNames_.count()) {
    if (symbolOutline_) symbolOutline_->clearSymbols();
    return;
  }

  QString filePath = fileNames_[idx];
  QString keyPath = filePath.isEmpty() ? QString("__unsaved_%1.pwn").arg(idx) : filePath;
  QString content = editor->toPlainText();

  if (includeRecursive && !filePath.isEmpty()) {
    intelligence_.indexIncludesRecursive(filePath, content, 4);
  } else {
    intelligence_.updateFile(keyPath, content);
  }

  if (symbolOutline_) {
    symbolOutline_->setSymbols(filePath, intelligence_.symbolsInFile(keyPath));
  }
  if (includeGraph_ && ui_->sidebarStack->isVisible() && ui_->sidebarStack->currentIndex() == 4) {
    refreshIncludeGraph();
  }
}

void MainWindow::refreshIncludeGraph() {
  if (!includeGraph_) return;
  EditorWidget* editor = getCurrentEditor();
  int idx = getCurrentIndex();
  QString filePath = (idx >= 0 && idx < fileNames_.count()) ? fileNames_[idx] : QString();
  QString content = editor ? editor->toPlainText() : QString();

  syncCompilerIncludeDirs();
  if (!filePath.isEmpty()) {
    intelligence_.updateFile(filePath, content);
  }

  PawnIncludeNode root = intelligence_.buildIncludeGraph(filePath, content);
  QStringList dirs = intelligence_.configuredIncludeDirs(filePath);
  QStringList unused = intelligence_.findPossiblyUnusedIncludes(filePath, content);
  includeGraph_->updateView(root, dirs, unused);
}

void MainWindow::showBottomTab(int tabIndex) {
  showOutputPanel();
  if (bottomTabs_ && tabIndex >= 0 && tabIndex < bottomTabs_->count()) {
    bottomTabs_->setCurrentIndex(tabIndex);
  }
}

QString MainWindow::hoverHtmlForSymbol(const QString& symbolName) {
  if (symbolName.isEmpty()) return QString();
  int idx = getCurrentIndex();
  QString curFile = (idx >= 0 && idx < fileNames_.count()) ? fileNames_[idx] : QString();
  QVector<PawnSymbol> defs = intelligence_.findDefinitions(symbolName, curFile);
  if (defs.isEmpty()) {
    // Fallback to known native signatures if not yet indexed from disk
    QString natSig = nativeSignatures_.value(symbolName);
    if (!natSig.isEmpty()) {
      PawnSymbol sym;
      sym.name = symbolName;
      sym.kind = PawnSymbolKind::Native;
      sym.signature = "native " + natSig;
      return PawnIntelligence::formatHoverHtml(sym, Theme::isDark(currentTheme_),
                                               currentTheme_ == AppTheme::QawnoModern);
    }
    return QString();
  }
  return PawnIntelligence::formatHoverHtml(defs.first(), Theme::isDark(currentTheme_),
                                           currentTheme_ == AppTheme::QawnoModern);
}

void MainWindow::goToDefinitionForSymbol(const QString& symbolName) {
  if (symbolName.isEmpty()) return;
  refreshIntelligenceForCurrentFile(true);

  int idx = getCurrentIndex();
  QString curFile = (idx >= 0 && idx < fileNames_.count()) ? fileNames_[idx] : QString();
  QVector<PawnSymbol> defs = intelligence_.findDefinitions(symbolName, curFile);

  if (defs.isEmpty()) {
    statusBar()->showMessage(tr("No definition found for '%1'.").arg(symbolName), 3000);
    return;
  }

  auto navigateTo = [this](const PawnSymbol& sym) {
    if (sym.filePath.isEmpty() || sym.filePath.startsWith("__unsaved_")) {
      if (EditorWidget* ed = getCurrentEditor()) {
        ed->jumpToLine(sym.line);
        ed->setFocus(Qt::OtherFocusReason);
      }
    } else {
      jumpToLine(sym.filePath, sym.line);
    }
    if (EditorWidget* ed = getCurrentEditor()) {
      QTextCursor c = ed->textCursor();
      c.movePosition(QTextCursor::StartOfBlock);
      c.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor, sym.column);
      c.movePosition(QTextCursor::Right, QTextCursor::KeepAnchor, sym.name.length());
      ed->setTextCursor(c);
      ed->centerCursor();
    }
  };

  if (defs.size() == 1) {
    navigateTo(defs.first());
    return;
  }

  // Multiple definitions (e.g. forward + implementation): show a quick menu
  QMenu menu(this);
  for (const PawnSymbol& sym : defs) {
    QString label = QString("[%1] %2 — %3:%4")
      .arg(PawnSymbol::kindShortTag(sym.kind),
           sym.signature.isEmpty() ? sym.name : sym.signature,
           QFileInfo(sym.filePath).fileName())
      .arg(sym.line);
    QAction* act = menu.addAction(label);
    connect(act, &QAction::triggered, this, [navigateTo, sym]() {
      navigateTo(sym);
    });
  }
  if (EditorWidget* ed = getCurrentEditor()) {
    QPoint p = ed->viewport()->mapToGlobal(ed->cursorRect().bottomLeft());
    menu.exec(p);
  } else {
    menu.exec(QCursor::pos());
  }
}

void MainWindow::on_actionGoToDefinition_triggered() {
  EditorWidget* ed = getCurrentEditor();
  if (!ed) return;
  QString sym = ed->symbolUnderCursor();
  if (sym.isEmpty()) {
    statusBar()->showMessage(tr("Place cursor on a symbol to go to definition."), 2500);
    return;
  }
  goToDefinitionForSymbol(sym);
}

void MainWindow::on_actionFindReferences_triggered() {
  EditorWidget* ed = getCurrentEditor();
  if (!ed) return;
  QString sym = ed->symbolUnderCursor();
  if (sym.isEmpty()) {
    statusBar()->showMessage(tr("Place cursor on a symbol to find references."), 2500);
    return;
  }

  refreshIntelligenceForCurrentFile(true);

  // Include unsaved open editor buffers so references reflect live edits.
  QHash<QString, QString> openBuffers;
  for (int i = 0; i < editors_.count() && i < fileNames_.count(); ++i) {
    if (editors_[i] && !fileNames_[i].isEmpty()) {
      openBuffers.insert(fileNames_[i], editors_[i]->toPlainText());
    }
  }

  QVector<PawnReference> refs = intelligence_.findReferences(sym, openBuffers);
  if (referencesPanel_) {
    referencesPanel_->setReferences(sym, refs);
    if (bottomTabs_) {
      bottomTabs_->setTabText(2, tr("References (%1)").arg(refs.size()));
    }
    showBottomTab(2);
  }
}

void MainWindow::on_actionGoToSymbol_triggered() {
  showSidebarPage(3, false);
  if (symbolOutline_) {
    symbolOutline_->focusFilter();
  }
}

void MainWindow::on_actionCommandPalette_triggered() {
  if (!commandPalette_) {
    commandPalette_ = new CommandPaletteDialog(this);
  }

  QVector<CommandPaletteDialog::CommandEntry> cmds;
  auto addAction = [&cmds](const QString& cat, QAction* act) {
    if (!act) return;
    QString title = act->text().remove('&');
    cmds.append({ title, cat, act->shortcut().toString(QKeySequence::NativeText), act, nullptr });
  };

  addAction("Build", ui_->actionCompile);
  addAction("Build", ui_->actionCompileRun);
  addAction("Build", ui_->actionRun);
  addAction("Build", ui_->actionNextErr);
  addAction("Build", ui_->actionMark);

  addAction("File", ui_->actionQuickOpen);
  addAction("File", ui_->actionOpen);
  addAction("File", ui_->actionOpenFolder);
  addAction("File", ui_->actionCloseFolder);
  addAction("File", ui_->actionSave);
  addAction("File", ui_->actionSaveAs);
  addAction("File", ui_->actionSaveAll);
  addAction("File", ui_->actionNewGM);
  addAction("File", ui_->actionNewFS);
  addAction("File", ui_->actionNewInc);
  addAction("File", ui_->actionNewBlank);
  addAction("File", ui_->actionClose);

  addAction("Navigation", ui_->actionGoToDefinition);
  addAction("Navigation", ui_->actionFindReferences);
  addAction("Navigation", ui_->actionGoToSymbol);
  addAction("Navigation", ui_->actionGoToLine);
  addAction("Navigation", ui_->actionFind);
  addAction("Navigation", ui_->actionSearchProject);

  addAction("View", ui_->actionToggleExplorer);
  addAction("View", ui_->actionToggleGit);
  addAction("View", ui_->actionToggleOutput);
  cmds.append({ tr("Show Symbol Outline"), "View", "Ctrl+T", nullptr, [this]() { showSidebarPage(3, false); } });
  cmds.append({ tr("Show Include Dependencies"), "View", "", nullptr, [this]() { showSidebarPage(4, false); } });
  cmds.append({ tr("Show Problems Panel"), "View", "", nullptr, [this]() { showBottomTab(1); } });
  cmds.append({ tr("Show References Panel"), "View", "", nullptr, [this]() { showBottomTab(2); } });
  cmds.append({ tr("Zoom In"), "View", "Ctrl++", nullptr, [this]() { zoomEditors(1); } });
  cmds.append({ tr("Zoom Out"), "View", "Ctrl+-", nullptr, [this]() { zoomEditors(-1); } });
  cmds.append({ tr("Reset Zoom"), "View", "", nullptr, [this]() { resetEditorZoom(); } });

  addAction("Theme", ui_->actionThemeNativeLight);
  addAction("Theme", ui_->actionThemeNativeDark);
  addAction("Theme", ui_->actionThemeModern);

  addAction("Settings", ui_->actionCompiler);
  addAction("Settings", ui_->actionServer);
  addAction("Settings", ui_->actionEditorFont);
  addAction("Settings", ui_->actionOutputFont);
  addAction("Settings", ui_->actionAutoSave);
  addAction("Settings", ui_->actionMRU);

  addAction("Edit", ui_->actionComment);
  addAction("Edit", ui_->actionDupline);
  addAction("Edit", ui_->actionDelline);
  addAction("Edit", ui_->actionColours);

  commandPalette_->openWithCommands(cmds, currentTheme_);
}

void MainWindow::onNativeFilterChanged(const QString& text) {
  QString q = text.trimmed().toLower();
  for (int i = 0; i < ui_->functions->count(); ++i) {
    QListWidgetItem* item = ui_->functions->item(i);
    if (!item) continue;
    bool isHeading = !(item->flags() & Qt::ItemIsSelectable);
    if (q.isEmpty()) {
      item->setHidden(false);
    } else if (isHeading) {
      item->setHidden(true);
    } else {
      bool match = item->text().toLower().contains(q) ||
                   item->data(Qt::ToolTipRole).toString().toLower().contains(q);
      item->setHidden(!match);
    }
  }
}

void MainWindow::onNativeContextMenu(const QPoint& pos) {
  QListWidgetItem* item = ui_->functions->itemAt(pos);
  if (!item || !(item->flags() & Qt::ItemIsSelectable)) {
    return;
  }

  QMenu menu(this);
  QAction* insertAct = menu.addAction(tr("Insert Native Call"));
  QAction* gotoAct = menu.addAction(tr("Go to Declaration"));

  QAction* chosen = menu.exec(ui_->functions->viewport()->mapToGlobal(pos));
  if (chosen == insertAct) {
    itemDoubleClicked(item);
  } else if (chosen == gotoAct) {
    goToDefinitionForSymbol(item->text().trimmed());
  }
}

void MainWindow::on_actionAutoSave_triggered() {
  bool enabled = ui_->actionAutoSave->isChecked();
  QSettings settings;
  settings.setValue("AutoSave", enabled);
  statusBar()->showMessage(enabled ? tr("Auto Save enabled.") : tr("Auto Save disabled."), 2500);
  if (enabled) {
    autoSaveModifiedTabs();
  }
}

void MainWindow::autoSaveModifiedTabs() {
  if (initializing_) {
    return;
  }
  bool anySaved = false;
  int count = qMin(editors_.count(), fileNames_.count());
  for (int i = 0; i < count; ++i) {
    EditorWidget* ed = editors_[i];
    if (!ed || fileNames_[i].isEmpty() || !ed->document()->isModified()) {
      continue;
    }
    QFile file(fileNames_[i]);
    if (file.open(QIODevice::WriteOnly)) {
      QTextStream out(&file);
      out.setCodec(QTextCodec::codecForName("Windows-1251"));
      out << ed->toPlainText();
      file.close();
      ed->document()->setModified(false);
      if (i < ui_->tabWidget->count()) {
        ui_->tabWidget->setTabText(i, QFileInfo(fileNames_[i]).fileName());
      }
      anySaved = true;
    }
  }
  if (anySaved) {
    updateTitle();
  }
}

void MainWindow::zoomEditors(int deltaPoints) {
  EditorWidget* cur = getCurrentEditor();
  if (!cur) return;

  QFont font = cur->font();
  int curSize = font.pointSize();
  if (curSize <= 0) curSize = 10;
  int newSize = qBound(7, curSize + deltaPoints, 36);
  if (newSize == curSize) return;

  font.setPointSize(newSize);
  for (EditorWidget* ed : editors_) {
    if (ed) {
      ed->setFont(font);
      ed->setTabWidth(ed->tabWidth());
    }
  }
  QSettings settings;
  settings.setValue("EditorFont", font.toString());
  statusBar()->showMessage(tr("Editor font size: %1pt").arg(newSize), 2000);
}

void MainWindow::resetEditorZoom() {
  EditorWidget* cur = getCurrentEditor();
  if (!cur) return;

  QFont font = cur->font();
  font.setPointSize(10);
  for (EditorWidget* ed : editors_) {
    if (ed) {
      ed->setFont(font);
      ed->setTabWidth(ed->tabWidth());
    }
  }
  QSettings settings;
  settings.setValue("EditorFont", font.toString());
  statusBar()->showMessage(tr("Editor font size reset to 10pt"), 2000);
}
