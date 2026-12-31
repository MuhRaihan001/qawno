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

#include <QHash>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStack>
#include <QTextEdit>
#include <QTextBlock>
#include <QTextCursor>
#include <QToolTip>
#include <QWheelEvent>

#include "EditorWidget.h"
#include "SyntaxHighlighter.h"

EditorLineNumberWidget::EditorLineNumberWidget(EditorWidget *editor)
  : QWidget(editor)
{
  connect(editor, SIGNAL(updateRequest(QRect, int)), SLOT(update(QRect, int)));
  connect(editor, SIGNAL(blockCountChanged(int)), SLOT(updateWidth(int)));
  connect(editor, SIGNAL(blockCountChanged(int)), SLOT(updateGeometry()));
}

EditorLineNumberWidget::~EditorLineNumberWidget() {
  // nothing
}

EditorWidget *EditorLineNumberWidget::editor() const {
  return static_cast<EditorWidget*>(parent());
}

QSize EditorLineNumberWidget::sizeHint() const {
  int lineCount = editor()->blockCount();
  int digitWidth = fontMetrics().horizontalAdvance(QLatin1Char('0'));
  int numDigits = QString::number(lineCount).length();
  int width =  digitWidth * (numDigits + 2);
  return QSize(width, 0);
}

void EditorLineNumberWidget::paintEvent(QPaintEvent *event) {
  QPainter painter(this);
  AppTheme theme = editor()->theme();
  bool isModern = (theme == AppTheme::QawnoModern);
  bool dark = editor()->isDarkMode();

  QColor bgColor = isModern ? QColor(0x17191F)
                            : (dark ? QColor(0x282C34) : QColor(0xF0F0F0));
  QColor fgColor = isModern ? QColor(0x697384)
                            : (dark ? QColor(0x636D83) : QColor(0x6E6E6E));
  QColor activeFgColor = isModern ? QColor(0xD9DEE8) : fgColor;
  QColor borderColor = isModern ? QColor(0x292D37)
                                : (dark ? QColor(0x181A1F) : QColor(0xDCDCDC));

  painter.fillRect(event->rect(), bgColor);
  painter.setPen(borderColor);
  painter.drawLine(width() - 1, event->rect().top(), width() - 1, event->rect().bottom());

  int currentBlockNumber = editor()->textCursor().blockNumber();
  QTextBlock block = editor()->firstVisibleBlock();
  QPointF contentOffset = editor()->contentOffset();
  QRectF boundingGeometry = editor()->blockBoundingGeometry(block);

  qreal top = boundingGeometry.translated(contentOffset).top();
  qreal bottom = top + editor()->blockBoundingRect(block).height();

  do {
    if (bottom >= event->rect().top()) {
      painter.setPen(block.blockNumber() == currentBlockNumber ? activeFgColor : fgColor);
      QString lineNumber = QString::number(block.blockNumber() + 1);
      int digitWidth = fontMetrics().horizontalAdvance(QLatin1Char('0'));
      int numDigits = lineNumber.length();
      QRect rect(digitWidth, static_cast<int>(top), digitWidth * numDigits, static_cast<int>(bottom));
      painter.drawText(rect, Qt::AlignRight, lineNumber);
    }
    block = block.next();
    top = bottom;
    bottom = top + editor()->blockBoundingRect(block).height();
  }
  while (block.isValid() && block.isVisible()
         && top <= event->rect().bottom());
}

void EditorLineNumberWidget::resizeEvent(QResizeEvent *event) {
  Q_UNUSED(event);
  updateGeometry();
  updateWidth();
}

void EditorLineNumberWidget::update(const QRect &rect, int dy) {
  if (dy != 0) {
    scroll(0, dy);
  } else {
    QWidget::update(0, rect.y(), sizeHint().width(), rect.height());
  }
}

void EditorLineNumberWidget::updateWidth(int) {
  editor()->setViewportMargins(sizeHint().width(), 0, 0, 0);
}

void EditorLineNumberWidget::updateGeometry() {
  QRect cr = editor()->contentsRect();
  setGeometry(cr.left(), cr.top(), sizeHint().width(), cr.height());
}

static QFont defaultFont() {
  #ifdef Q_OS_WIN32
    QFont font("Courier New");
  #else
    QFont font("Monospace");
  #endif
  font.setStyleHint(QFont::Monospace);
  font.setPointSize(10);
  return font;
}

EditorWidget::EditorWidget(QWidget *parent)
  : QPlainTextEdit(parent),
    lineNumberArea_(this),
    highlighter_(this)
{
  QSettings settings;

  QFont font = defaultFont();
  font.fromString(settings.value("EditorFont", font).toString());
  setFont(font);

  setTabWidth(tabWidth_);
  setIndentWidth(indentWidth_);

  setLineWrapMode(NoWrap);
  setUndoRedoEnabled(true);
  setCursorWidth(2);

  QPalette palette;
  palette.setColor(lineNumberArea_.backgroundRole(), Qt::lightGray);
  palette.setColor(lineNumberArea_.foregroundRole(), Qt::black);
  lineNumberArea_.setPalette(palette);

  highlighter_.setDocument(document());

  connect(this, SIGNAL(cursorPositionChanged()), SLOT(highlightCurrentLine()));
  connect(this, SIGNAL(textChanged()), SLOT(onTextChangedForDiagnostics()));

  diagTimer_.setSingleShot(true);
  diagTimer_.setInterval(450);
  connect(&diagTimer_, &QTimer::timeout, this, &EditorWidget::runRealtimeSyntaxCheck);

  highlightCurrentLine();
}

EditorWidget::~EditorWidget() {
  QSettings settings;
}

int EditorWidget::tabWidth() const {
  return tabWidth_;
}

void EditorWidget::setTabWidth(int width) {
  tabWidth_ = width;
  setTabStopDistance(static_cast<double>(fontMetrics().horizontalAdvance(' ')) * static_cast<double>(width));
}

int EditorWidget::indentWidth() const {
  return indentWidth_;
}

void EditorWidget::setIndentWidth(int width) {
  indentWidth_ = width;
}

void EditorWidget::setTheme(AppTheme theme, bool rehighlightNow) {
  theme_ = theme;
  usingDarkMode = Theme::isDark(theme);
  if (theme == AppTheme::QawnoModern) {
    highlighter_.setColorScheme(SyntaxHighlighter::modernColorScheme);
  } else if (theme == AppTheme::NativeDark) {
    highlighter_.setColorScheme(SyntaxHighlighter::darkModeColorScheme);
  } else {
    highlighter_.setColorScheme(SyntaxHighlighter::defaultColorScheme);
  }
  if (rehighlightNow) {
    highlighter_.rehighlight();
  }
  lineNumberArea_.QWidget::update();
  highlightCurrentLine();
}

void EditorWidget::toggleDarkMode(bool toggle, bool rehighlightNow) {
  setTheme(toggle ? AppTheme::NativeDark : AppTheme::NativeLight, rehighlightNow);
}

void EditorWidget::rehighlight() {
  highlighter_.rehighlight();
}

void EditorWidget::jumpToLine(long line) {
  if (line > 0 && line <= blockCount()) {
    QTextCursor cursor = textCursor();
    int pos = document()->findBlockByLineNumber(line - 1).position();
    cursor.setPosition(pos);
    setTextCursor(cursor);
  }
}

void EditorWidget::setGhostText(const QString &text) {
  if (ghostText_ != text) {
    ghostText_ = text;
    viewport()->update();
  }
}

QString EditorWidget::ghostText() const {
  return ghostText_;
}

bool EditorWidget::hasGhostText() const {
  return !ghostText_.isEmpty();
}

void EditorWidget::clearGhostText() {
  setGhostText(QString());
}

void EditorWidget::paintEvent(QPaintEvent *event) {
  QPlainTextEdit::paintEvent(event);

  QPainter painter(viewport());

  // 1. Draw VSCode-style Error Lens inline messages at the end of visible lines.
  if (!allDiagnostics_.isEmpty()) {
    QHash<int, Diagnostic> diagByLine;
    for (const Diagnostic &d : allDiagnostics_) {
      if (!diagByLine.contains(d.line) || (diagByLine[d.line].isWarning && !d.isWarning)) {
        diagByLine.insert(d.line, d);
      }
    }

    QTextBlock block = firstVisibleBlock();
    QPointF offset = contentOffset();
    qreal top = blockBoundingGeometry(block).translated(offset).top();
    qreal bottom = top + blockBoundingRect(block).height();
    int viewBottom = event->rect().bottom();

    QFont diagFont = font();
    painter.setFont(diagFont);
    QFontMetrics fm(diagFont);

    while (block.isValid() && top <= viewBottom) {
      if (block.isVisible() && bottom >= event->rect().top()) {
        int lineNum = block.blockNumber() + 1;
        auto it = diagByLine.constFind(lineNum);
        if (it != diagByLine.constEnd()) {
          const Diagnostic &d = it.value();
          QTextCursor endCur(block);
          endCur.movePosition(QTextCursor::EndOfBlock);
          QRect endRect = cursorRect(endCur);

          int x = endRect.right() + 26;
          int availW = viewport()->width() - x - 8;
          if (availW > 30) {
            QColor textColor;
            if (theme_ == AppTheme::QawnoModern) {
              textColor = d.isWarning ? QColor(0xE6B566) : QColor(0xE47777);
            } else {
              textColor = d.isWarning
                ? (usingDarkMode ? QColor(0xCCA700) : QColor(0xA67C00))
                : (usingDarkMode ? QColor(0xF14C4C) : QColor(0xD32F2F));
            }
            painter.setPen(textColor);
            QString elided = fm.elidedText(d.message, Qt::ElideRight, availW);
            QRect drawRect(x, endRect.top(), availW, endRect.height());
            painter.drawText(drawRect, Qt::AlignLeft | Qt::AlignVCenter, elided);
          }
        }
      }
      block = block.next();
      top = bottom;
      bottom = top + blockBoundingRect(block).height();
    }
  }

  // 2. Draw VSCode-style inline ghost text recommendation at the cursor.
  if (ghostText_.isEmpty()) {
    return;
  }

  QTextCursor cursor = textCursor();
  if (cursor.hasSelection()) {
    return;
  }

  // Only draw inline ghost text when nothing non-whitespace follows the cursor on this line.
  QString lineText = cursor.block().text();
  int col = cursor.positionInBlock();
  if (col < lineText.length() && !lineText.mid(col).trimmed().isEmpty()) {
    return;
  }

  QRect cr = cursorRect(cursor);
  QFont ghostFont = font();
  ghostFont.setItalic(true);
  painter.setFont(ghostFont);
  painter.setPen(theme_ == AppTheme::QawnoModern
                   ? QColor(0x697384)
                   : (usingDarkMode ? QColor(0x6C7380) : QColor(0x909090)));

  int textWidth = QFontMetrics(ghostFont).horizontalAdvance(ghostText_);
  QRect drawRect(cr.right() + 1, cr.top(), textWidth + 8, cr.height());
  painter.drawText(drawRect, Qt::AlignLeft | Qt::AlignVCenter, ghostText_);
}

void EditorWidget::onTextChangedForDiagnostics() {
  if (!compilerDiagnostics_.isEmpty()) {
    compilerDiagnostics_.clear();
  }
  diagTimer_.start();
}

void EditorWidget::setCompilerDiagnostics(const QVector<Diagnostic> &diagnostics) {
  compilerDiagnostics_ = diagnostics;
  rebuildDiagnostics();
}

void EditorWidget::clearCompilerDiagnostics() {
  if (!compilerDiagnostics_.isEmpty()) {
    compilerDiagnostics_.clear();
    rebuildDiagnostics();
  }
}

void EditorWidget::setKnownSymbols(const QSet<QString> &symbols) {
  knownSymbols_ = symbols;
  if (isVisible()) {
    diagTimer_.start();
  }
}

void EditorWidget::setHoverProvider(std::function<QString(const QString &symbol)> provider) {
  hoverProvider_ = std::move(provider);
}

static QString extractSymbolAtCursor(const QTextCursor &cur) {
  QString line = cur.block().text();
  int col = cur.positionInBlock();
  if (col < 0 || col > line.length()) return QString();
  auto isSym = [](QChar c) { return c.isLetterOrNumber() || c == '_' || c == '@'; };
  if (col == line.length() || !isSym(line[col])) {
    if (col > 0 && isSym(line[col - 1])) {
      --col;
    } else {
      return QString();
    }
  }
  int start = col;
  while (start > 0 && isSym(line[start - 1])) --start;
  int end = col;
  while (end < line.length() && isSym(line[end])) ++end;
  QString word = line.mid(start, end - start);
  if (word.isEmpty() || word[0].isDigit()) return QString();
  return word;
}

QString EditorWidget::symbolUnderCursor() const {
  return extractSymbolAtCursor(textCursor());
}

QString EditorWidget::symbolAtPosition(const QPoint &viewportPos) const {
  QTextCursor cur = cursorForPosition(viewportPos);
  return extractSymbolAtCursor(cur);
}

void EditorWidget::mousePressEvent(QMouseEvent *event) {
  if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ControlModifier)) {
    QString sym = symbolAtPosition(event->pos());
    if (!sym.isEmpty()) {
      emit goToDefinitionRequested(sym);
      event->accept();
      return;
    }
  }
  QPlainTextEdit::mousePressEvent(event);
}

void EditorWidget::wheelEvent(QWheelEvent *event) {
  if (event->modifiers() & Qt::ControlModifier) {
    int dy = event->angleDelta().y();
    if (dy != 0) {
      emit zoomRequested(dy > 0 ? 1 : -1);
      event->accept();
      return;
    }
  }
  QPlainTextEdit::wheelEvent(event);
}

bool EditorWidget::viewportEvent(QEvent *event) {
  if (event->type() == QEvent::ToolTip && hoverProvider_) {
    QHelpEvent *helpEvent = static_cast<QHelpEvent *>(event);
    QString sym = symbolAtPosition(helpEvent->pos());
    if (!sym.isEmpty()) {
      QString html = hoverProvider_(sym);
      if (!html.isEmpty()) {
        QToolTip::showText(helpEvent->globalPos(), html, this);
        return true;
      }
    }
    QToolTip::hideText();
    event->ignore();
    return true;
  }
  return QPlainTextEdit::viewportEvent(event);
}

void EditorWidget::rebuildDiagnostics() {
  allDiagnostics_.clear();
  QHash<int, bool> hasLine;

  // Compiler diagnostics take priority per line when present.
  for (const Diagnostic &d : compilerDiagnostics_) {
    allDiagnostics_.append(d);
    hasLine.insert(d.line, true);
  }
  for (const Diagnostic &d : realtimeDiagnostics_) {
    if (!hasLine.contains(d.line)) {
      allDiagnostics_.append(d);
      hasLine.insert(d.line, true);
    }
  }

  highlightCurrentLine();
  viewport()->update();
}

void EditorWidget::runRealtimeSyntaxCheck() {
  if (!isVisible()) {
    return;
  }
  realtimeDiagnostics_.clear();
  if (blockCount() > 8000) {
    // Avoid blocking UI thread on extremely large files.
    rebuildDiagnostics();
    return;
  }

  struct OpenDelim {
    QChar ch;
    int line;
    int col;
  };
  struct BlockScope {
    int id = 0;
    bool isLoop = false;
    bool isSwitch = false;
    bool isClass = false;
    bool classHasExtends = false;
    bool isFunction = false;
    QString funcReturnType;
    bool afterTerminator = false; // after return/break/continue
    QSet<QString> declaredVars;
    QHash<QString, QString> varTypes;
    QSet<QString> movedVars;
    QSet<QString> deletedVars;
    QSet<QString> constBorrowedVars;
    QSet<QString> mutBorrowedTargets;
  };

  QStack<OpenDelim> delimStack;
  QVector<BlockScope> scopes;
  int nextScopeId = 1;
  scopes.append(BlockScope{ nextScopeId++ }); // global scope (index 0)

  bool inBlockComment = false;
  int blockCommentStartLine = -1;
  int blockCommentStartCol = -1;

  // Pre-collect all symbols declared anywhere in this file for undefined-symbol checking.
  QSet<QString> fileDeclaredSymbols;
  if (!knownSymbols_.isEmpty()) {
    QString fullDoc = toPlainText();
    static const QRegularExpression declFuncRe("(?:^|[;}\\n])\\s*(?:(?:stock|public|forward|static|native|private|async|__inline|hook)\\s+)*(?:public:|CMD:|USE_ITEM_CALLBACK:)?\\s*(?:[A-Za-z_@][A-Za-z0-9_@]*\\s*:\\s*)?([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\(([^)\\n]*)\\)");
    QRegularExpressionMatchIterator dfIt = declFuncRe.globalMatch(fullDoc);
    while (dfIt.hasNext()) {
      QRegularExpressionMatch m = dfIt.next();
      fileDeclaredSymbols.insert(m.captured(1));
      // Collect parameter names inside (...)
      QString params = m.captured(2);
      static const QRegularExpression paramIdentRe("\\b([A-Za-z_@][A-Za-z0-9_@]*)\\b");
      QRegularExpressionMatchIterator pIt = paramIdentRe.globalMatch(params);
      while (pIt.hasNext()) {
        fileDeclaredSymbols.insert(pIt.next().captured(1));
      }
    }
    static const QRegularExpression declVarRe("\\b(?:(?:new|static|stock|const|class|interface|namespace|enum)\\s+)+(?:\\[\\]\\s*)?(?:[A-Za-z_@][A-Za-z0-9_@]*\\s*:\\s*)?([A-Za-z_@][A-Za-z0-9_@]*)");
    QRegularExpressionMatchIterator dvIt = declVarRe.globalMatch(fullDoc);
    while (dvIt.hasNext()) {
      fileDeclaredSymbols.insert(dvIt.next().captured(1));
    }
    // Also collect comma-separated `new a, b, c;` declarations and `foreach (new i : ...)`
    static const QRegularExpression multiNewRe("\\bnew\\s+([^;\\{\\r\\n]+)");
    QRegularExpressionMatchIterator mnIt = multiNewRe.globalMatch(fullDoc);
    while (mnIt.hasNext()) {
      QString declLine = mnIt.next().captured(1);
      static const QRegularExpression varChunkRe("(?:^|,)\\s*(?:const\\s+|static\\s+)?(?:\\[\\]\\s*)?(?:[A-Za-z_@][A-Za-z0-9_@]*\\s*:\\s*)?([A-Za-z_@][A-Za-z0-9_@]*)");
      QRegularExpressionMatchIterator vcIt = varChunkRe.globalMatch(declLine);
      while (vcIt.hasNext()) {
        fileDeclaredSymbols.insert(vcIt.next().captured(1));
      }
    }
    static const QRegularExpression defMacroRe("^\\s*#define\\s+([A-Za-z_@][A-Za-z0-9_@]*)", QRegularExpression::MultilineOption);
    QRegularExpressionMatchIterator dmIt = defMacroRe.globalMatch(fullDoc);
    while (dmIt.hasNext()) {
      fileDeclaredSymbols.insert(dmIt.next().captured(1));
    }
    // Collect enum entries
    static const QRegularExpression enumBlkRe("\\benum\\b[^{;]*\\{([^}]*)\\}");
    QRegularExpressionMatchIterator ebIt = enumBlkRe.globalMatch(fullDoc);
    while (ebIt.hasNext()) {
      QString body = ebIt.next().captured(1);
      static const QRegularExpression enumEntryRe("(?:^|[,\\n])\\s*(?:[A-Za-z_@][A-Za-z0-9_@]*\\s*:\\s*)?([A-Za-z_@][A-Za-z0-9_@]*)");
      QRegularExpressionMatchIterator eeIt = enumEntryRe.globalMatch(body);
      while (eeIt.hasNext()) {
        fileDeclaredSymbols.insert(eeIt.next().captured(1));
      }
    }
  }

  static const QSet<QString> builtinKeywordsAndLang = {
    "if", "else", "for", "foreach", "while", "do", "switch", "case", "default",
    "return", "break", "continue", "goto", "new", "static", "const", "stock",
    "public", "forward", "native", "enum", "sizeof", "tagof", "defined", "assert",
    "state", "sleep", "exit", "operator", "char", "true", "false", "null",
    "class", "interface", "extends", "implements", "virtual", "override",
    "async", "await", "Task",
    "constructor", "destructor", "private", "this", "super",
    "delete", "namespace", "using", "__inline", "__emit", "__addressof", "__nameof",
    "int", "float", "bool", "string", "json", "any", "void", "Float",
    "owned", "borrowed", "mut", "move", "clone", "make", "append", "len", "cap", "copy",
    "json_push", "json_parse", "json_stringify", "json_type",
    "readFile", "writeFile", "readFileAsync", "writeFileAsync",
    "delay", "task_new", "task_resolved", "task_resolve",
    "task_reject", "task_is_done", "task_is_ok", "task_error",
    "hook", "CMD", "COMMAND", "YCMD", "task", "ptask", "timer", "defer", "repeat", "stop",
    "inline", "foreign", "global", "remote", "yield", "final", "decl", "sprintf",
    "numargs", "getarg", "setarg", "funcidx", "callremote", "isnull", "EOS",
    "INVALID_PLAYER_ID", "INVALID_VEHICLE_ID", "INVALID_ITERATOR_SLOT", "MAX_PLAYERS",
    "MAX_VEHICLES", "MAX_PLAYER_NAME", "SYNC_NONE", "Player"
  };

  auto isKnownSymbol = [&](const QString &sym) -> bool {
    if (sym.isEmpty() || sym.length() == 1) return true;
    if (builtinKeywordsAndLang.contains(sym)) return true;
    if (fileDeclaredSymbols.contains(sym)) return true;
    if (knownSymbols_.contains(sym)) return true;
    if (sym.startsWith("Iter_") || sym.startsWith("YSI_") || sym.startsWith("DIALOG_") ||
        sym.startsWith("KEY_") || sym.startsWith("WEAPON_") || sym.startsWith("PLAYER_STATE_") ||
        sym.startsWith("VEH_") || sym.startsWith("BULLET_") || sym.startsWith("EDIT_") ||
        sym.startsWith("SELECT_") || sym.startsWith("CLICK_") || sym.startsWith("DOWNLOAD_") ||
        sym.startsWith("STREAMER_")) {
      return true;
    }
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].declaredVars.contains(sym) || scopes[i].varTypes.contains(sym)) return true;
    }
    return false;
  };

  // Pending block metadata when '{' opens on this line or next line.
  bool pendingLoop = false;
  bool pendingSwitch = false;
  bool pendingClass = false;
  bool pendingClassExtends = false;
  bool pendingFunction = false;
  QString pendingReturnType;
  int pendingBraceAge = 0;
  bool prevLineWasBracelessCtrl = false;
  bool reportedUnreachableInScope = false;

  auto pushDiag = [&](int line, int colStart, int colEnd, bool isWarning, const QString &msg) {
    if (realtimeDiagnostics_.size() >= 80) return; // cap to keep UI crisp
    Diagnostic d;
    d.line = line;
    d.colStart = colStart;
    d.colEnd = colEnd;
    d.isWarning = isWarning;
    d.message = msg;
    realtimeDiagnostics_.append(d);
  };

  auto inLoopScope = [&]() -> bool {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].isLoop) return true;
      if (scopes[i].isFunction) return false;
    }
    return false;
  };
  auto inSwitchScope = [&]() -> bool {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].isSwitch) return true;
      if (scopes[i].isFunction) return false;
    }
    return false;
  };
  auto inClassScope = [&](bool &hasExtends) -> bool {
    hasExtends = false;
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].isClass) {
        hasExtends = scopes[i].classHasExtends;
        return true;
      }
    }
    return false;
  };
  auto currentReturnType = [&]() -> QString {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].isFunction) return scopes[i].funcReturnType;
    }
    return QString();
  };
  auto lookupVarType = [&](const QString &name) -> QString {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].varTypes.contains(name)) return scopes[i].varTypes.value(name);
    }
    return QString();
  };
  auto isMoved = [&](const QString &name) -> bool {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].movedVars.contains(name)) return true;
      if (scopes[i].isFunction) break;
    }
    return false;
  };
  auto isDeleted = [&](const QString &name) -> bool {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].deletedVars.contains(name)) return true;
      if (scopes[i].isFunction) break;
    }
    return false;
  };
  auto isConstBorrowed = [&](const QString &name) -> bool {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      if (scopes[i].constBorrowedVars.contains(name)) return true;
      if (scopes[i].isFunction) break;
    }
    return false;
  };
  auto clearMovedOrDeleted = [&](const QString &name) {
    for (int i = scopes.size() - 1; i >= 0; --i) {
      scopes[i].movedVars.remove(name);
      scopes[i].deletedVars.remove(name);
      if (scopes[i].isFunction) break;
    }
  };

  auto inferLiteralType = [](const QString &rhsRaw) -> QString {
    QString rhs = rhsRaw.trimmed();
    if (rhs.endsWith(';')) rhs.chop(1);
    rhs = rhs.trimmed();
    if (rhs.isEmpty()) return QString();
    if (rhs.startsWith('"') && rhs.endsWith('"') && rhs.length() >= 2) return "string";
    if (rhs == "true" || rhs == "false") return "bool";
    if (rhs == "null") return "null";
    static const QRegularExpression intLitRe("^[+-]?(?:0[xX][0-9a-fA-F]+|\\d+)$");
    if (intLitRe.match(rhs).hasMatch()) return "int";
    static const QRegularExpression floatLitRe("^[+-]?\\d+\\.\\d+$");
    if (floatLitRe.match(rhs).hasMatch()) return "float";
    return QString();
  };

  // Precompiled regexes (static for zero re-compilation cost).
  static const QRegularExpression ctrlMissingParenRe("^\\s*(if|while|for|switch)\\s+([^(\\s][^;{\\r\\n]*)");
  static const QRegularExpression globalBorrowedRe("^\\s*(?:new|static)\\s+([A-Za-z_@][A-Za-z0-9_@]*)\\s*:\\s*[A-Za-z_@][A-Za-z0-9_@]*\\s*<\\s*borrowed\\b");
  static const QRegularExpression returnBorrowedRe("\\)\\s*:\\s*[A-Za-z_@][A-Za-z0-9_@]*\\s*<\\s*borrowed\\b");
  static const QRegularExpression classDeclRe("^\\s*class\\s+([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s+extends\\s+([A-Za-z_@][A-Za-z0-9_@]*))?(?:\\s+implements\\s+[A-Za-z_@][A-Za-z0-9_@,\\s]*)?");
  static const QRegularExpression funcDeclRe("^\\s*(?:(?:stock|public|static|private|virtual|override|async|__inline)\\s+)*(?:[A-Za-z_@][A-Za-z0-9_@]*\\s*:\\s*)?([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\([^)]*\\)(?:\\s*:\\s*([A-Za-z_@][A-Za-z0-9_@]*))?");
  static const QRegularExpression loopStartRe("^\\s*(?:for|foreach|while|do)\\b");
  static const QRegularExpression switchStartRe("^\\s*switch\\b");
  static const QRegularExpression emptyCtrlSemiRe("^\\s*(?:if|while|for)\\s*\\([^)]*\\)\\s*;\\s*$");
  static const QRegularExpression assignInIfRe("^\\s*(?:else\\s+)?(?:if|while)\\s*\\(([^)]*)\\)");
  static const QRegularExpression singleEqRe("(^|[^=!<>+\\-*/%&|^])=([^=])");
  static const QRegularExpression jsOpRe("(===|!==|&&&|\\|\\|\\|)");
  static const QRegularExpression typedVarDeclRe("^\\s*(?:(?:new|static|stock|const)\\s+)+([A-Za-z_@][A-Za-z0-9_@]*)\\s*:\\s*([A-Za-z_@][A-Za-z0-9_@]*)(?:\\s*<([^>]*)>)?(?:\\s*=\\s*([^;]+))?");
  static const QRegularExpression simpleVarDeclRe("^\\s*(?:(?:new|static|stock|const)\\s+)+(?:[A-Za-z_@][A-Za-z0-9_@]*\\s*:\\s*)?([A-Za-z_@][A-Za-z0-9_@]*)\\b");
  static const QRegularExpression classFieldOwnRe("^\\s*(?:public\\s+|private\\s+|const\\s+)?[A-Za-z_@][A-Za-z0-9_@]*\\s*:\\s*[A-Za-z_@][A-Za-z0-9_@]*\\s*<\\s*(owned|borrowed)\\b");
  static const QRegularExpression moveCallRe("\\bmove\\s*\\(\\s*([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\)");
  static const QRegularExpression deleteStmtRe("^\\s*delete\\s+([A-Za-z_@][A-Za-z0-9_@]*)\\s*;");
  static const QRegularExpression mutBorrowRe("&\\s*mut\\s+([A-Za-z_@][A-Za-z0-9_@]*)");
  static const QRegularExpression cloneCallRe("\\bclone\\s*\\(\\s*([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\)");
  static const QRegularExpression assignTargetRe("^\\s*([A-Za-z_@][A-Za-z0-9_@]*)(?:\\.[A-Za-z_@][A-Za-z0-9_@]*)?\\s*(?:[+\\-*/%&|^]?=)(?!=)");
  static const QRegularExpression returnStmtRe("^\\s*return(?:\\s+([^;]+))?\\s*;?");
  static const QRegularExpression missingSemiStmtRe("^\\s*(?:new\\s+|return\\b|break\\b|continue\\b|delete\\s+|[A-Za-z_@][A-Za-z0-9_@]*(?:\\.[A-Za-z_@][A-Za-z0-9_@]*)*\\s*(?:\\([^)]*\\)|[+\\-*/]?=[^=]))");
  static const QRegularExpression jsonEqRe("^\\s*[A-Za-z_][A-Za-z0-9_]*\\s*=\\s*[^=]");

  QTextBlock block = document()->begin();
  while (block.isValid()) {
    int lineNum = block.blockNumber() + 1;
    QString line = block.text();
    int len = line.length();
    bool lineHasDiag = false;
    bool isPreproc = line.trimmed().startsWith('#');

    // Strip strings/chars/comments for semantic analysis while also checking delimiters & literals.
    QString codeOnly;
    codeOnly.reserve(len);
    bool inStr = false;
    bool inChar = false;
    bool escaped = false;
    int strStartCol = -1;
    int charStartCol = -1;
    int charBodyLen = 0;
    bool startedInBlockComment = inBlockComment;
    int lineOpenDelims = 0;
    int lineCloseDelims = 0;
    bool lineHasBraceOpen = false;
    bool lineHasBraceClose = false;

    for (int i = 0; i < len; ++i) {
      QChar c = line[i];

      if (inBlockComment) {
        if (c == '*' && i + 1 < len && line[i + 1] == '/') {
          inBlockComment = false;
          ++i;
        }
        continue;
      }

      if (inStr) {
        if (escaped) {
          codeOnly.append(' ');
          escaped = false;
        } else if (c == '\\') {
          codeOnly.append(' ');
          escaped = true;
        } else if (c == '"') {
          codeOnly.append(c);
          inStr = false;
        } else {
          codeOnly.append(' ');
        }
        continue;
      }

      if (inChar) {
        if (escaped) {
          codeOnly.append(' ');
          escaped = false;
          ++charBodyLen;
        } else if (c == '\\') {
          codeOnly.append(' ');
          escaped = true;
        } else if (c == '\'') {
          codeOnly.append(c);
          if (charBodyLen == 0 && !lineHasDiag && !isPreproc) {
            pushDiag(lineNum, charStartCol, i + 1, false, tr("Empty character literal."));
            lineHasDiag = true;
          }
          inChar = false;
        } else {
          codeOnly.append(' ');
          ++charBodyLen;
        }
        continue;
      }

      if (c == '/' && i + 1 < len) {
        if (line[i + 1] == '/') {
          break; // line comment
        } else if (line[i + 1] == '*') {
          inBlockComment = true;
          blockCommentStartLine = lineNum;
          blockCommentStartCol = i;
          ++i;
          continue;
        }
      }

      if (c == '"') {
        inStr = true;
        strStartCol = i;
        escaped = false;
        codeOnly.append(c);
        continue;
      }

      if (c == '\'') {
        inChar = true;
        charStartCol = i;
        charBodyLen = 0;
        escaped = false;
        codeOnly.append(c);
        continue;
      }

      codeOnly.append(c);

      if (isPreproc) {
        continue;
      }

      if (c == '(' || c == '[' || c == '{') {
        delimStack.push({ c, lineNum, i });
        ++lineOpenDelims;
        if (c == '{') lineHasBraceOpen = true;
      } else if (c == ')' || c == ']' || c == '}') {
        ++lineCloseDelims;
        if (c == '}') lineHasBraceClose = true;
        QChar expectedOpen = (c == ')') ? '(' : (c == ']' ? '[' : '{');
        if (delimStack.isEmpty()) {
          if (!lineHasDiag) {
            pushDiag(lineNum, i, i + 1, false, tr("Unexpected '%1'.").arg(c));
            lineHasDiag = true;
          }
        } else if (delimStack.top().ch != expectedOpen) {
          OpenDelim top = delimStack.top();
          QChar expectedClose = (top.ch == '(') ? ')' : (top.ch == '[' ? ']' : '}');
          if (!lineHasDiag) {
            pushDiag(top.line, top.col, top.col + 1, false, tr("'%1' expected.").arg(expectedClose));
            if (top.line == lineNum) lineHasDiag = true;
          }
          int matchIdx = -1;
          for (int k = delimStack.size() - 1; k >= 0; --k) {
            if (delimStack[k].ch == expectedOpen) {
              matchIdx = k;
              break;
            }
          }
          if (matchIdx >= 0) {
            while (delimStack.size() > matchIdx) {
              delimStack.pop();
            }
          }
        } else {
          delimStack.pop();
        }
      }
    }

    // Unterminated string/char literal on this line.
    if (!lineHasDiag && !isPreproc) {
      bool lineContinues = line.trimmed().endsWith('\\');
      if (inStr && !lineContinues) {
        pushDiag(lineNum, strStartCol, len, false, tr("Unterminated string literal."));
        lineHasDiag = true;
      } else if (inChar && !lineContinues) {
        pushDiag(lineNum, charStartCol, len, false, tr("Unterminated character literal."));
        lineHasDiag = true;
      }
    }

    QString trimmedCode = codeOnly.trimmed();

    // Handle closing brace scope pop BEFORE checking statements if line starts with '}'.
    if (!startedInBlockComment && !isPreproc && trimmedCode.startsWith('}')) {
      if (scopes.size() > 1) {
        scopes.removeLast();
        reportedUnreachableInScope = false;
      }
      prevLineWasBracelessCtrl = false;
    }

    bool currentLineIsBracelessCtrl = false;

    if (!startedInBlockComment && !isPreproc && !trimmedCode.isEmpty()) {
      // Detect braceless control statement (e.g. `if (cond)` / `else` / `for (...)` without `{` or `;`).
      static const QRegularExpression bracelessCtrlRe("^\\s*(?:(?:else\\s+)?if\\s*\\(.*\\)|else|for\\s*\\(.*\\)|foreach\\s*\\(.*\\)|while\\s*\\(.*\\))\\s*$");
      if (bracelessCtrlRe.match(codeOnly).hasMatch()) {
        currentLineIsBracelessCtrl = true;
      }

      // Detect upcoming block kind (class, loop, switch, function).
      QRegularExpressionMatch clsM = classDeclRe.match(codeOnly);
      if (clsM.hasMatch()) {
        pendingClass = true;
        pendingClassExtends = !clsM.captured(2).isEmpty();
        pendingBraceAge = 0;
      } else if (loopStartRe.match(codeOnly).hasMatch()) {
        pendingLoop = true;
        pendingBraceAge = 0;
      } else if (switchStartRe.match(codeOnly).hasMatch()) {
        pendingSwitch = true;
        pendingBraceAge = 0;
      } else if (scopes.size() <= 2 && !trimmedCode.endsWith(';')) {
        QRegularExpressionMatch fnM = funcDeclRe.match(codeOnly);
        if (fnM.hasMatch()) {
          QString fnName = fnM.captured(1);
          if (fnName != "if" && fnName != "for" && fnName != "foreach" &&
              fnName != "while" && fnName != "switch" && fnName != "return" && fnName != "else") {
            pendingFunction = true;
            pendingReturnType = fnM.captured(2);
            pendingBraceAge = 0;
          }
        }
      }

      // 1. Unreachable code warning (statement after unconditional return/break/continue in same block).
      if (!lineHasDiag && scopes.last().afterTerminator && !reportedUnreachableInScope &&
          !trimmedCode.startsWith('}') && !trimmedCode.startsWith("case ") &&
          !trimmedCode.startsWith("default") && !trimmedCode.startsWith("else")) {
        pushDiag(lineNum, 0, len, true, tr("warning 225: unreachable code."));
        reportedUnreachableInScope = true;
        lineHasDiag = true;
      }

      // Reset afterTerminator on case/default/else labels.
      if (trimmedCode.startsWith("case ") || trimmedCode.startsWith("default") || trimmedCode.startsWith("else")) {
        scopes.last().afterTerminator = false;
        reportedUnreachableInScope = false;
      }

      // 2. Control-flow missing '(' (e.g. `if abc`).
      if (!lineHasDiag) {
        QRegularExpressionMatch cm = ctrlMissingParenRe.match(codeOnly);
        if (cm.hasMatch()) {
          pushDiag(lineNum, cm.capturedStart(2), cm.capturedEnd(2), false, tr("'(' expected."));
          lineHasDiag = true;
        }
      }

      // 3. Invalid JS-style operators (===, !==, &&&, |||).
      if (!lineHasDiag) {
        QRegularExpressionMatch opM = jsOpRe.match(codeOnly);
        if (opM.hasMatch()) {
          QString badOp = opM.captured(1);
          QString hint = (badOp == "===") ? "==" : (badOp == "!==" ? "!=" : "");
          QString msg = hint.isEmpty()
            ? tr("Invalid operator '%1'.").arg(badOp)
            : tr("Invalid operator '%1' (use '%2' in Pawn).").arg(badOp, hint);
          pushDiag(lineNum, opM.capturedStart(1), opM.capturedEnd(1), false, msg);
          lineHasDiag = true;
        }
      }

      // 4. Empty statement right after control condition: `if (x);`
      if (!lineHasDiag && emptyCtrlSemiRe.match(codeOnly).hasMatch()) {
        int semiCol = codeOnly.lastIndexOf(';');
        pushDiag(lineNum, semiCol, semiCol + 1, true, tr("warning: empty statement ';' after condition."));
        lineHasDiag = true;
      }

      // 5. Possibly unintended assignment in `if (a = b)`.
      if (!lineHasDiag) {
        QRegularExpressionMatch ifM = assignInIfRe.match(codeOnly);
        if (ifM.hasMatch()) {
          QString cond = ifM.captured(1);
          QRegularExpressionMatch eqM = singleEqRe.match(cond);
          if (eqM.hasMatch()) {
            int col = ifM.capturedStart(1) + eqM.capturedStart(0);
            pushDiag(lineNum, col, col + 3, true, tr("warning 211: possibly unintended assignment ('=' instead of '==')."));
            lineHasDiag = true;
          }
        }
      }

      // 6. `break;` / `continue;` outside loop or switch.
      if (!lineHasDiag) {
        if (QRegularExpression("^\\s*break\\s*;").match(codeOnly).hasMatch()) {
          if (!inLoopScope() && !inSwitchScope()) {
            pushDiag(lineNum, codeOnly.indexOf("break"), codeOnly.indexOf("break") + 5, false,
                     tr("error 024: 'break' statement outside of loop or switch."));
            lineHasDiag = true;
          } else if (!prevLineWasBracelessCtrl) {
            scopes.last().afterTerminator = true;
          }
        } else if (QRegularExpression("^\\s*continue\\s*;").match(codeOnly).hasMatch()) {
          if (!inLoopScope()) {
            pushDiag(lineNum, codeOnly.indexOf("continue"), codeOnly.indexOf("continue") + 8, false,
                     tr("error 024: 'continue' statement outside of loop."));
            lineHasDiag = true;
          } else if (!prevLineWasBracelessCtrl) {
            scopes.last().afterTerminator = true;
          }
        }
      }

      // 7. Ownership: global or static <borrowed> (error 313).
      if (!lineHasDiag && (scopes.size() == 1 || trimmedCode.startsWith("static "))) {
        QRegularExpressionMatch gbM = globalBorrowedRe.match(codeOnly);
        if (gbM.hasMatch()) {
          int lt = line.indexOf('<');
          int gt = line.indexOf('>', lt);
          pushDiag(lineNum, lt, gt >= 0 ? gt + 1 : len, false,
                   tr("error 313: <borrowed> variable cannot be global or static."));
          lineHasDiag = true;
        }
      }

      // 8. Ownership: returning <borrowed> from function (error 320).
      if (!lineHasDiag) {
        QRegularExpressionMatch rbM = returnBorrowedRe.match(codeOnly);
        if (rbM.hasMatch()) {
          pushDiag(lineNum, rbM.capturedStart(), rbM.capturedEnd(), false,
                   tr("error 320: cannot return a <borrowed> reference from a function."));
          lineHasDiag = true;
        }
      }

      // 9. Ownership: <owned>/<borrowed> on class field (not supported).
      if (!lineHasDiag && scopes.last().isClass) {
        QRegularExpressionMatch cfM = classFieldOwnRe.match(codeOnly);
        if (cfM.hasMatch()) {
          pushDiag(lineNum, cfM.capturedStart(1), cfM.capturedEnd(1), false,
                   tr("Ownership annotation on class field is not supported."));
          lineHasDiag = true;
        }
      }

      // 10. OOP: `this.` outside class / `super(` outside subclass.
      if (!lineHasDiag) {
        bool hasExtends = false;
        bool insideClass = inClassScope(hasExtends);
        int thisIdx = codeOnly.indexOf(QRegularExpression("\\bthis\\."));
        if (thisIdx >= 0 && !insideClass) {
          pushDiag(lineNum, thisIdx, thisIdx + 4, false, tr("'this' can only be used inside a class."));
          lineHasDiag = true;
        }
        int superIdx = codeOnly.indexOf(QRegularExpression("\\bsuper\\s*\\("));
        if (!lineHasDiag && superIdx >= 0 && (!insideClass || !hasExtends)) {
          pushDiag(lineNum, superIdx, superIdx + 5, false, tr("'super' can only be used inside a subclass (extends)."));
          lineHasDiag = true;
        }
      }

      // 11. Typed variable declaration: strict type mismatch + duplicate local + ownership tracking.
      QRegularExpressionMatch tvM = typedVarDeclRe.match(codeOnly);
      if (tvM.hasMatch()) {
        QString varName = tvM.captured(1);
        QString declaredType = tvM.captured(2);
        QString ownSpec = tvM.captured(3).trimmed();
        QString rhs = tvM.captured(4).trimmed();

        if (!builtinKeywordsAndLang.contains(varName)) {
          if (scopes.size() > 1 && scopes.last().declaredVars.contains(varName) && !lineHasDiag) {
            pushDiag(lineNum, tvM.capturedStart(1), tvM.capturedEnd(1), false,
                     tr("error 021: symbol already defined: '%1'.").arg(varName));
            lineHasDiag = true;
          }
          scopes.last().declaredVars.insert(varName);
          scopes.last().varTypes.insert(varName, declaredType);
          clearMovedOrDeleted(varName);
        }

        if (ownSpec.contains("borrowed") && ownSpec.contains("const")) {
          scopes.last().constBorrowedVars.insert(varName);
        }

        // Strict literal type check on initialization.
        if (!lineHasDiag && !rhs.isEmpty()) {
          QString litType = inferLiteralType(rhs);
          if (!litType.isEmpty() && declaredType != "any") {
            bool mismatch = false;
            if (declaredType == "int" && litType != "int") mismatch = true;
            else if (declaredType == "string" && litType != "string") mismatch = true;
            else if (declaredType == "bool" && litType != "bool") mismatch = true;
            else if (declaredType == "float" && litType != "float" && litType != "int") mismatch = true;
            if (mismatch) {
              pushDiag(lineNum, tvM.capturedStart(4), tvM.capturedEnd(4), false,
                       tr("type mismatch: expected '%1', found '%2'.").arg(declaredType, litType));
              lineHasDiag = true;
            }
          }
        }
      } else if (scopes.size() > 1 && !trimmedCode.startsWith("new []")) {
        // Track untyped `new var` for duplicate detection in same block.
        QRegularExpressionMatch svM = simpleVarDeclRe.match(codeOnly);
        if (svM.hasMatch() && !trimmedCode.contains(',') && !trimmedCode.startsWith("new ")) {
          // skip
        } else if (svM.hasMatch() && !trimmedCode.contains(',') && !trimmedCode.contains('[')) {
          QString varName = svM.captured(1);
          if (!builtinKeywordsAndLang.contains(varName)) {
            if (scopes.last().declaredVars.contains(varName) && !lineHasDiag) {
              pushDiag(lineNum, svM.capturedStart(1), svM.capturedEnd(1), false,
                       tr("error 021: symbol already defined: '%1'.").arg(varName));
              lineHasDiag = true;
            }
            scopes.last().declaredVars.insert(varName);
          }
        }
      }

      // 12. Check mutating `<borrowed, const>` variable (error 308) & reassignment clearing moved/deleted.
      QRegularExpressionMatch asM = assignTargetRe.match(codeOnly);
      if (asM.hasMatch() && !tvM.hasMatch()) {
        QString target = asM.captured(1);
        if (isConstBorrowed(target) && !lineHasDiag) {
          pushDiag(lineNum, asM.capturedStart(1), asM.capturedEnd(1), false,
                   tr("error 308: cannot mutate '<borrowed, const>' variable '%1'.").arg(target));
          lineHasDiag = true;
        } else if (!trimmedCode.contains(target + ".")) {
          // Plain reassignment restores ownership of a moved/deleted variable.
          clearMovedOrDeleted(target);
        }
      }

      // 13. Check use-after-move (error 300) and use-after-delete (error 305).
      if (!lineHasDiag && scopes.size() > 1) {
        static const QRegularExpression identRe("\\b([A-Za-z_@][A-Za-z0-9_@]*)\\b");
        QRegularExpressionMatchIterator idIt = identRe.globalMatch(codeOnly);
        while (idIt.hasNext()) {
          QRegularExpressionMatch im = idIt.next();
          QString id = im.captured(1);
          if (isMoved(id)) {
            pushDiag(lineNum, im.capturedStart(1), im.capturedEnd(1), false,
                     tr("error 300: use of moved value '%1'.").arg(id));
            lineHasDiag = true;
            break;
          }
          if (isDeleted(id)) {
            pushDiag(lineNum, im.capturedStart(1), im.capturedEnd(1), false,
                     tr("error 305: use of deleted resource '%1'.").arg(id));
            lineHasDiag = true;
            break;
          }
        }
      }

      // 14. Track `move(var)` and `delete var;` AFTER checking current line uses.
      QRegularExpressionMatchIterator mvIt = moveCallRe.globalMatch(codeOnly);
      while (mvIt.hasNext()) {
        scopes.last().movedVars.insert(mvIt.next().captured(1));
      }
      QRegularExpressionMatch delM = deleteStmtRe.match(codeOnly);
      if (delM.hasMatch()) {
        scopes.last().deletedVars.insert(delM.captured(1));
      }

      // 15. Track conflicting `&mut var` borrows in same scope (error 304).
      QRegularExpressionMatch mbM = mutBorrowRe.match(codeOnly);
      if (mbM.hasMatch()) {
        QString target = mbM.captured(1);
        if (scopes.last().mutBorrowedTargets.contains(target) && !lineHasDiag) {
          pushDiag(lineNum, mbM.capturedStart(1), mbM.capturedEnd(1), false,
                   tr("error 304: cannot borrow '%1' as mutable more than once in the same scope.").arg(target));
          lineHasDiag = true;
        }
        scopes.last().mutBorrowedTargets.insert(target);
      }

      // 16. Check `clone(var)` on primitive types.
      if (!lineHasDiag) {
        QRegularExpressionMatch clM = cloneCallRe.match(codeOnly);
        if (clM.hasMatch()) {
          QString varName = clM.captured(1);
          QString vt = lookupVarType(varName);
          if (vt == "int" || vt == "float" || vt == "bool") {
            pushDiag(lineNum, clM.capturedStart(1), clM.capturedEnd(1), false,
                     tr("clone() is only supported for 'json' and 'string' (not '%1').").arg(vt));
            lineHasDiag = true;
          }
        }
      }

      // 17. Return type mismatch check.
      if (!lineHasDiag && trimmedCode.startsWith("return")) {
        QRegularExpressionMatch retM = returnStmtRe.match(codeOnly);
        if (retM.hasMatch()) {
          QString retExpr = retM.captured(1).trimmed();
          QString expectedRet = currentReturnType();
          if (!expectedRet.isEmpty()) {
            if (expectedRet == "void" && !retExpr.isEmpty()) {
              pushDiag(lineNum, retM.capturedStart(1), retM.capturedEnd(1), false,
                       tr("void function should not return a value."));
              lineHasDiag = true;
            } else if (!retExpr.isEmpty()) {
              QString litType = inferLiteralType(retExpr);
              if (!litType.isEmpty() && expectedRet != "any") {
                bool mismatch = (expectedRet == "int" && litType != "int") ||
                                (expectedRet == "string" && litType != "string") ||
                                (expectedRet == "bool" && litType != "bool") ||
                                (expectedRet == "float" && litType != "float" && litType != "int");
                if (mismatch) {
                  pushDiag(lineNum, retM.capturedStart(1), retM.capturedEnd(1), false,
                           tr("type mismatch: expected return type '%1', found '%2'.").arg(expectedRet, litType));
                  lineHasDiag = true;
                }
              }
            }
          }
          if (trimmedCode.endsWith(';') && scopes.size() > 1 && !prevLineWasBracelessCtrl) {
            scopes.last().afterTerminator = true;
          }
        }
      }

      // 17b. Realtime Undefined Symbol check (error 017) inside function bodies once knownSymbols_ is ready.
      if (!lineHasDiag && !knownSymbols_.isEmpty() && scopes.size() > 1 && !scopes.last().isClass &&
          !trimmedCode.startsWith("case ") && !trimmedCode.startsWith("default") &&
          !trimmedCode.startsWith("stock ") && !trimmedCode.startsWith("public") &&
          !trimmedCode.startsWith("forward ") && !trimmedCode.startsWith("native ") &&
          !trimmedCode.startsWith("CMD:") && !trimmedCode.startsWith("hook ") &&
          !trimmedCode.startsWith("__inline")) {
        // Strip string/char contents so words inside quotes are never flagged.
        QString noStrings;
        noStrings.reserve(codeOnly.length());
        bool sIn = false, cIn = false, sEsc = false;
        for (int k = 0; k < codeOnly.length(); ++k) {
          QChar ch = codeOnly[k];
          if (sIn) {
            noStrings.append(' ');
            if (sEsc) sEsc = false;
            else if (ch == '\\') sEsc = true;
            else if (ch == '"') sIn = false;
          } else if (cIn) {
            noStrings.append(' ');
            if (sEsc) sEsc = false;
            else if (ch == '\\') sEsc = true;
            else if (ch == '\'') cIn = false;
          } else if (ch == '"') {
            sIn = true;
            noStrings.append(' ');
          } else if (ch == '\'') {
            cIn = true;
            noStrings.append(' ');
          } else {
            noStrings.append(ch);
          }
        }

        // a) Check undefined function calls: `FuncName(` (not preceded by `.`, `::`, or `new `).
        static const QRegularExpression callRe("(?<![.:])\\b([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\(");
        QRegularExpressionMatchIterator cIt = callRe.globalMatch(noStrings);
        while (cIt.hasNext()) {
          QRegularExpressionMatch cm = cIt.next();
          QString fn = cm.captured(1);
          int pos = cm.capturedStart(1);
          // Skip `new ClassName(`
          if (pos >= 4 && noStrings.mid(pos - 4, 4) == "new ") continue;
          if (!isKnownSymbol(fn)) {
            pushDiag(lineNum, pos, cm.capturedEnd(1), false,
                     tr("error 017: undefined symbol '%1'.").arg(fn));
            lineHasDiag = true;
            break;
          }
        }

        // b) Check undefined assignment target: `unknownVar = ...`
        if (!lineHasDiag && asM.hasMatch() && !tvM.hasMatch()) {
          QString target = asM.captured(1);
          if (!isKnownSymbol(target)) {
            pushDiag(lineNum, asM.capturedStart(1), asM.capturedEnd(1), false,
                     tr("error 017: undefined symbol '%1'.").arg(target));
            lineHasDiag = true;
          }
        }

        // c) Check undefined dot-operator receiver: `unknownObj.member`
        if (!lineHasDiag) {
          static const QRegularExpression dotRecvRe("(?<![.:])\\b([A-Za-z_@][A-Za-z0-9_@]*)\\s*\\.\\s*[A-Za-z_@]");
          QRegularExpressionMatch drM = dotRecvRe.match(noStrings);
          if (drM.hasMatch()) {
            QString recv = drM.captured(1);
            if (!isKnownSymbol(recv)) {
              pushDiag(lineNum, drM.capturedStart(1), drM.capturedEnd(1), false,
                       tr("error 017: undefined symbol '%1'.").arg(recv));
              lineHasDiag = true;
            }
          }
        }
      }

      // 18. Missing semicolon ';' heuristic on complete single-line statements.
      if (!lineHasDiag && lineOpenDelims == lineCloseDelims &&
          !trimmedCode.endsWith(';') && !trimmedCode.endsWith('{') && !trimmedCode.endsWith('}') &&
          !trimmedCode.endsWith(',') && !trimmedCode.endsWith(':') && !trimmedCode.endsWith('\\') &&
          !trimmedCode.endsWith('(') && !trimmedCode.endsWith('[') &&
          !trimmedCode.endsWith('+') && !trimmedCode.endsWith('-') && !trimmedCode.endsWith('*') &&
          !trimmedCode.endsWith('/') && !trimmedCode.endsWith('=') && !trimmedCode.endsWith('?') &&
          !trimmedCode.endsWith('&') && !trimmedCode.endsWith('|') && !trimmedCode.endsWith('.') &&
          !trimmedCode.startsWith("if") && !trimmedCode.startsWith("else") &&
          !trimmedCode.startsWith("for") && !trimmedCode.startsWith("foreach") &&
          !trimmedCode.startsWith("while") && !trimmedCode.startsWith("switch") &&
          !trimmedCode.startsWith("do") && !trimmedCode.startsWith("case ") &&
          !trimmedCode.startsWith("default") && !trimmedCode.startsWith("class ") &&
          !trimmedCode.startsWith("namespace ") && !trimmedCode.startsWith("enum") &&
          !trimmedCode.startsWith("public") && !trimmedCode.startsWith("stock ") &&
          !trimmedCode.startsWith("forward ") && !trimmedCode.startsWith("native ") &&
          !trimmedCode.startsWith("CMD:") && !trimmedCode.startsWith("hook ") &&
          !trimmedCode.startsWith("__inline") &&
          (delimStack.isEmpty() || delimStack.top().ch == '{')) {
        if (missingSemiStmtRe.match(codeOnly).hasMatch()) {
          // Peek at next non-empty line to avoid false positives on multiline expressions.
          QTextBlock nextB = block.next();
          QString nextTrimmed;
          while (nextB.isValid()) {
            nextTrimmed = nextB.text().trimmed();
            if (!nextTrimmed.isEmpty() && !nextTrimmed.startsWith("//")) break;
            nextB = nextB.next();
          }
          bool nextContinues = nextTrimmed.startsWith('{') || nextTrimmed.startsWith('.') ||
                               nextTrimmed.startsWith('?') || nextTrimmed.startsWith(':') ||
                               nextTrimmed.startsWith("&&") || nextTrimmed.startsWith("||") ||
                               nextTrimmed.startsWith('+') || nextTrimmed.startsWith('-') ||
                               nextTrimmed.startsWith(')') || nextTrimmed.startsWith(']') ||
                               nextTrimmed.startsWith(',');
          if (!nextContinues) {
            pushDiag(lineNum, qMax(0, len - 1), len, false, tr("';' expected."));
            lineHasDiag = true;
          }
        }
      }

      // 19. JSON literal '=' instead of ':' (when inside a json = { ... } block).
      if (!lineHasDiag && !delimStack.isEmpty() && delimStack.top().ch == '{' &&
          scopes.size() > 1 && scopes.last().varTypes.values().contains("json") &&
          trimmedCode.endsWith(',') && jsonEqRe.match(codeOnly).hasMatch()) {
        int eqCol = codeOnly.indexOf('=');
        pushDiag(lineNum, eqCol, eqCol + 1, false, tr("JSON property expects ':' instead of '='."));
        lineHasDiag = true;
      }
    }

    // Push new scope when '{' opened on this line.
    if (!startedInBlockComment && !isPreproc && lineHasBraceOpen && !trimmedCode.endsWith('}')) {
      BlockScope child;
      child.id = nextScopeId++;
      child.isLoop = pendingLoop;
      child.isSwitch = pendingSwitch;
      child.isClass = pendingClass;
      child.classHasExtends = pendingClassExtends;
      child.isFunction = pendingFunction;
      child.funcReturnType = pendingReturnType;
      scopes.append(child);
      reportedUnreachableInScope = false;
      pendingLoop = pendingSwitch = pendingClass = pendingClassExtends = pendingFunction = false;
      pendingReturnType.clear();
    } else if (!trimmedCode.isEmpty()) {
      ++pendingBraceAge;
      if (pendingBraceAge > 2) {
        pendingLoop = pendingSwitch = pendingClass = pendingClassExtends = pendingFunction = false;
        pendingReturnType.clear();
      }
    }

    // Handle closing brace at end of line (if not already popped at start of line).
    if (!startedInBlockComment && !isPreproc && lineHasBraceClose && !trimmedCode.startsWith('}') && !lineHasBraceOpen) {
      if (scopes.size() > 1) {
        scopes.removeLast();
        reportedUnreachableInScope = false;
      }
    }

    if (!startedInBlockComment && !isPreproc && !trimmedCode.isEmpty()) {
      prevLineWasBracelessCtrl = currentLineIsBracelessCtrl;
    }

    block = block.next();
  }

  // Report unterminated block comment '/*' at EOF.
  if (inBlockComment && blockCommentStartLine > 0) {
    pushDiag(blockCommentStartLine, blockCommentStartCol, blockCommentStartCol + 2, false,
             tr("Unterminated block comment '/*'."));
  }

  // Report any remaining unclosed '(' / '[' / '{' (up to 5).
  int reported = 0;
  while (!delimStack.isEmpty() && reported < 5) {
    OpenDelim unclosed = delimStack.pop();
    QChar expectedClose = (unclosed.ch == '(') ? ')' : (unclosed.ch == '[' ? ']' : '}');
    pushDiag(unclosed.line, unclosed.col, unclosed.col + 1, false,
             tr("'%1' expected.").arg(expectedClose));
    ++reported;
  }

  rebuildDiagnostics();
}

void EditorWidget::resizeEvent(QResizeEvent *event) {
  Q_UNUSED(event);
  // FIXME: This should be done somwhere inside EditorLineNumberWidget.
  lineNumberArea_.updateGeometry();
}

void EditorWidget::keyPressEvent(QKeyEvent *event) {
  QTextCursor cursor = textCursor();
  bool removePrevChar = false;
  QString keyText = event->text();

  // Auto-closing pairs: (), {}, [], "", ''
  auto isOpeningPair = [](QChar ch, QChar &closing) -> bool {
    switch (ch.unicode()) {
      case '(': closing = ')'; return true;
      case '{': closing = '}'; return true;
      case '[': closing = ']'; return true;
      case '"': closing = '"'; return true;
      case '\'': closing = '\''; return true;
      default: return false;
    }
  };
  auto isClosingBracket = [](QChar ch) -> bool {
    return ch == ')' || ch == '}' || ch == ']' || ch == '"' || ch == '\'';
  };

  if (keyText.length() == 1 && !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier))) {
    QChar typed = keyText[0];
    QChar nextChar = document()->characterAt(cursor.position());
    QChar prevChar = cursor.position() > 0 ? document()->characterAt(cursor.position() - 1) : QChar();

    // 1. Skip-over if typing a closing char that is already right after the cursor.
    if (!cursor.hasSelection() && isClosingBracket(typed) && nextChar == typed) {
      // For quotes, only skip over if not escaped.
      if ((typed != '"' && typed != '\'') || prevChar != '\\') {
        cursor.movePosition(QTextCursor::Right);
        setTextCursor(cursor);
        event->accept();
        return;
      }
    }

    // 2. Auto-close opening brackets/quotes (or wrap selected text).
    QChar closing;
    if (isOpeningPair(typed, closing)) {
      if (cursor.hasSelection()) {
        int selStart = cursor.selectionStart();
        int selEnd = cursor.selectionEnd();
        QString selected = cursor.selectedText();
        cursor.beginEditBlock();
        cursor.insertText(QString(typed) + selected + QString(closing));
        cursor.setPosition(selStart + 1, QTextCursor::MoveAnchor);
        cursor.setPosition(selEnd + 1, QTextCursor::KeepAnchor);
        cursor.endEditBlock();
        setTextCursor(cursor);
        event->accept();
        return;
      }

      // Avoid auto-closing quotes right after an identifier char or escape backslash.
      bool skipQuoteClose = (typed == '"' || typed == '\'') &&
                            (prevChar.isLetterOrNumber() || prevChar == '_' || prevChar == '\\');
      if (!skipQuoteClose) {
        cursor.beginEditBlock();
        cursor.insertText(QString(typed) + QString(closing));
        cursor.movePosition(QTextCursor::Left);
        cursor.endEditBlock();
        setTextCursor(cursor);
        event->accept();
        return;
      }
    }
  }

  switch (event->key()) {
    case Qt::Key_Backspace: {
      if (!cursor.hasSelection() && cursor.position() > 0) {
        QChar prevChar = document()->characterAt(cursor.position() - 1);
        QChar nextChar = document()->characterAt(cursor.position());
        QChar expectedClose;
        if (isOpeningPair(prevChar, expectedClose) && nextChar == expectedClose) {
          cursor.beginEditBlock();
          cursor.deletePreviousChar();
          cursor.deleteChar();
          cursor.endEditBlock();
          setTextCursor(cursor);
          event->accept();
          return;
        }
      }
      break;
    }
    case Qt::Key_Tab:
      if (cursor.hasSelection()) {
        indentSelectedText(cursor);
      } else {
        indentBlock(cursor);
      }
      event->accept();
      return;
    case Qt::Key_Backtab:
      //if (cursor.hasSelection()) {
        unindentSelectedText(cursor);
      //}
      event->accept();
      return;
    case Qt::Key_Enter:
    case Qt::Key_Return: {
      // Smart Enter between `{|}`: expand into indented block with closing brace on next line.
      if (!cursor.hasSelection() && cursor.position() > 0 &&
          document()->characterAt(cursor.position() - 1) == '{' &&
          document()->characterAt(cursor.position()) == '}') {
        int baseIndents = countIndents(cursor.block().text());
        QString innerIndent(baseIndents + 1, '\t');
        QString outerIndent(baseIndents, '\t');
        cursor.beginEditBlock();
        cursor.insertText("\n" + innerIndent + "\n" + outerIndent);
        cursor.movePosition(QTextCursor::Up);
        cursor.movePosition(QTextCursor::EndOfLine);
        cursor.endEditBlock();
        setTextCursor(cursor);
        event->accept();
        return;
      }
      autoIndentOnNewLineInsertion(cursor);
      removePrevChar = true;
      event->accept();
      break;
    }
    case Qt::Key_BraceRight: {
      autoUnindentOnClosingBraceInsertion(cursor);
      event->accept();
      return;
    }
  }

  QPlainTextEdit::keyPressEvent(event);
  if (removePrevChar) {
    textCursor().deletePreviousChar();
  }
}

void EditorWidget::highlightCurrentLine() {
  if (isReadOnly()) {
    return;
  }

  QList<QTextEdit::ExtraSelection> extraSelections;

  // 1. Current line highlight.
  QTextEdit::ExtraSelection currentLineSel;
  if (theme_ == AppTheme::QawnoModern) {
    currentLineSel.format.setBackground(QColor(0x20232B));
  } else if (usingDarkMode) {
    currentLineSel.format.setBackground(QColor(0x2D333D));
  } else {
    currentLineSel.format.setBackground(QColor(Qt::lightGray).lighter(120));
  }
  currentLineSel.format.setProperty(QTextFormat::FullWidthSelection, true);
  currentLineSel.cursor = textCursor();
  currentLineSel.cursor.clearSelection();
  extraSelections.append(currentLineSel);
  if (theme_ == AppTheme::QawnoModern) {
    lineNumberArea_.QWidget::update();
  }

  // 2. Error Lens line tint + wavy squiggle underline for all diagnostics.
  for (const Diagnostic &d : allDiagnostics_) {
    QTextBlock block = document()->findBlockByNumber(d.line - 1);
    if (!block.isValid()) {
      continue;
    }

    // Subtle full-width row background tint.
    QTextEdit::ExtraSelection rowTint;
    QColor tintColor;
    if (theme_ == AppTheme::QawnoModern) {
      tintColor = d.isWarning ? QColor(0xE6, 0xB5, 0x66, 22) : QColor(0xE4, 0x77, 0x77, 26);
    } else {
      tintColor = d.isWarning
        ? (usingDarkMode ? QColor(0xCC, 0xA7, 0x00, 28) : QColor(0xFF, 0xF3, 0xCD))
        : (usingDarkMode ? QColor(0xF1, 0x4C, 0x4C, 34) : QColor(0xFD, 0xE7, 0xE9));
    }
    rowTint.format.setBackground(tintColor);
    rowTint.format.setProperty(QTextFormat::FullWidthSelection, true);
    rowTint.cursor = QTextCursor(block);
    extraSelections.append(rowTint);

    // Wavy underline on the offending token or trimmed line text.
    QString lineText = block.text();
    int startCol = d.colStart;
    int endCol = d.colEnd;
    if (startCol < 0 || startCol >= lineText.length()) {
      startCol = 0;
      while (startCol < lineText.length() && lineText[startCol].isSpace()) {
        ++startCol;
      }
      // Underline the first token (or up to 16 chars) so it looks crisp like VSCode.
      endCol = startCol;
      while (endCol < lineText.length() && !lineText[endCol].isSpace()) {
        ++endCol;
      }
      if (endCol <= startCol) {
        endCol = lineText.length();
      }
    } else if (endCol <= startCol || endCol > lineText.length()) {
      endCol = qMin(lineText.length(), startCol + 1);
    }

    if (startCol < endCol) {
      QTextEdit::ExtraSelection squiggle;
      squiggle.format.setUnderlineStyle(QTextCharFormat::WaveUnderline);
      QColor squiggleColor = (theme_ == AppTheme::QawnoModern)
        ? (d.isWarning ? QColor(0xE6B566) : QColor(0xE47777))
        : (d.isWarning ? QColor(0xCCA700) : QColor(0xF14C4C));
      squiggle.format.setUnderlineColor(squiggleColor);
      QTextCursor sqCur(block);
      sqCur.setPosition(block.position() + startCol);
      sqCur.setPosition(block.position() + endCol, QTextCursor::KeepAnchor);
      squiggle.cursor = sqCur;
      extraSelections.append(squiggle);
    }
  }

  setExtraSelections(extraSelections);
}

void EditorWidget::editSelectedText(QTextCursor cursor,
                             std::function<void(QTextCursor cursor)> callback) {
  int start = cursor.selectionStart();
  int end = cursor.selectionEnd();

  cursor.setPosition(start);
  int startBlock = cursor.blockNumber();

  cursor.setPosition(end);
  int endBlock = cursor.blockNumber();

  cursor.setPosition(start);
  cursor.beginEditBlock();

  for (int i = 0; i <= endBlock - startBlock; i++) {
    cursor.movePosition(QTextCursor::StartOfBlock);
    callback(cursor);
    cursor.movePosition(QTextCursor::NextBlock);
  }

  cursor.endEditBlock();
}

void EditorWidget::moveSelection(int distance) {
  QTextCursor cursor = textCursor();
  int start = cursor.selectionStart();
  int end = cursor.selectionEnd();
  cursor.setPosition(start, QTextCursor::MoveAnchor);
  cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
  int offset = cursor.selectionStart();
  cursor.setPosition(end, QTextCursor::KeepAnchor);
  cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
  cursor.beginEditBlock();
  QString text = cursor.selectedText();
  cursor.insertText("");
  while (distance < 0) {
    cursor.movePosition(QTextCursor::PreviousBlock, QTextCursor::MoveAnchor);
    ++distance;
  }
  while (distance > 0) {
    cursor.movePosition(QTextCursor::NextBlock, QTextCursor::MoveAnchor);
    --distance;
  }
  cursor.insertText(text);
  offset = cursor.position() - text.length() - offset;
  cursor.setPosition(offset + start, QTextCursor::MoveAnchor);
  cursor.setPosition(offset + end, QTextCursor::KeepAnchor);
  cursor.endEditBlock();
  setTextCursor(cursor);
}

void EditorWidget::duplicateSelection(bool lines) {
  // Duplicate the line.
  QTextCursor cursor = textCursor();
  int start = cursor.selectionStart();
  int end = cursor.selectionEnd();
  cursor.beginEditBlock();
  if (lines || !cursor.hasSelection())
  {
    cursor.setPosition(start, QTextCursor::MoveAnchor);
    cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
  }
  QString text = cursor.selectedText();
  cursor.setPosition(end);
  cursor.insertText(text);
  cursor.setPosition(start, QTextCursor::MoveAnchor);
  cursor.setPosition(end, QTextCursor::KeepAnchor);
  cursor.endEditBlock();
  setTextCursor(cursor);
}

void EditorWidget::deleteSelection() {
  // Extend the selection to cover the whole of the lines.
  QTextCursor cursor = textCursor();
  int start = cursor.selectionStart();
  int end = cursor.selectionEnd();
  cursor.setPosition(start, QTextCursor::MoveAnchor);
  cursor.movePosition(QTextCursor::StartOfBlock, QTextCursor::MoveAnchor);
  cursor.setPosition(end, QTextCursor::KeepAnchor);
  cursor.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
  cursor.insertText("");
}

void EditorWidget::indentBlock(QTextCursor cursor) {
  cursor.insertText("\t");
}

void EditorWidget::indentSelectedText(QTextCursor cursor) {
  editSelectedText(cursor, [this](QTextCursor cursor) {
    indentBlock(cursor);
  });
}

void EditorWidget::unindentSelectedText(QTextCursor cursor) {
  editSelectedText(cursor, [this](QTextCursor cursor) {
    int removedChars = 0;
    int blockStart = cursor.position();
    do {
      cursor.setPosition(blockStart + 1, QTextCursor::KeepAnchor);
      QString text = cursor.selectedText();
      if (text == "\t") {
        cursor.removeSelectedText();
        removedChars += tabWidth_;
      } else {
        break;
      }
    } while (removedChars < indentWidth_);
  });
}

void EditorWidget::autoIndentOnNewLineInsertion(QTextCursor cursor) {
  int currPos = cursor.position();
  cursor.setPosition(currPos - 1, QTextCursor::KeepAnchor);
  QString charBefore = cursor.selectedText();
  cursor.setPosition(currPos - cursor.positionInBlock() - 1, QTextCursor::KeepAnchor);
  QString line = cursor.selectedText();
  int indents = 0;
  if (charBefore == "{") {
    indents++;
  }
  indents += countIndents(line);
  cursor.setPosition(currPos);
  cursor.insertText("\r\n");
  while (indents) {
    indentBlock(cursor);
    indents--;
  }
}

void EditorWidget::autoUnindentOnClosingBraceInsertion(QTextCursor cursor) {
  int currPos = cursor.position();
  cursor.setPosition(currPos - cursor.positionInBlock(), QTextCursor::KeepAnchor);
  QString line = cursor.selectedText();
  bool allTabs = isLineAllTabs(line);
  if (allTabs) {
    int indents = 0;
    indents += countIndents(line);
    if (indents != 0) {
      indents--;
    }
    while (indents) {
      indentBlock(cursor);
      indents--;
    }
  }
  else {
    cursor.setPosition(currPos);
  }
  cursor.insertText("}");
}

int EditorWidget::countIndents(QString line) {
  int indents = 0;
  for (int i = 0; i < line.length(); i++) {
    if (line[i].toLatin1() == '\t') {
      indents++;
    } else {
      break;
    }
  }
  return indents;
}

bool EditorWidget::isLineAllTabs(QString line) {
  bool allTabs = true;
  for (int i = 0; i < line.length(); i++) {
    if (line[i].toLatin1() != '\t') {
      allTabs = false;
      break;
    }
  }
  return allTabs;
}
