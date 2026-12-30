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

#ifndef EDITORWIDGET_H
#define EDITORWIDGET_H

#include <functional>

#include <QPlainTextEdit>
#include <QSet>
#include <QTimer>
#include <QVector>

#include "SyntaxHighlighter.h"
#include "Theme.h"

class EditorWidget;

class EditorLineNumberWidget: public QWidget {
 Q_OBJECT

 public:
  EditorLineNumberWidget(EditorWidget *editor);
  ~EditorLineNumberWidget()  override;

  EditorWidget *editor() const;
  QSize sizeHint() const override;

 public slots:
  void update(const QRect &rect, int dy);
  void updateWidth(int blockCount = 0);
  void updateGeometry();

 protected:
  void paintEvent(QPaintEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;
};

class EditorWidget: public QPlainTextEdit {
 Q_OBJECT

 public:
  friend class EditorLineNumberWidget;

  struct Diagnostic {
    int line = 0;       // 1-based line number
    int colStart = -1;  // 0-based start column (-1 = auto)
    int colEnd = -1;    // 0-based end column (-1 = auto)
    bool isWarning = false;
    QString message;
  };

  explicit EditorWidget(QWidget *parent = 0);
  ~EditorWidget() override;

  int tabWidth() const;
  void setTabWidth(int width);

  int indentWidth() const;
  void setIndentWidth(int width);

  void setTheme(AppTheme theme, bool rehighlightNow = true);
  AppTheme theme() const { return theme_; }
  void toggleDarkMode(bool toggle, bool rehighlightNow = true);
  bool isDarkMode() const { return Theme::isDark(theme_); }
  void rehighlight();

  void moveSelection(int distance);
  void duplicateSelection(bool lines);
  void deleteSelection();

  void setGhostText(const QString &text);
  QString ghostText() const;
  bool hasGhostText() const;
  void clearGhostText();

  void setCompilerDiagnostics(const QVector<Diagnostic> &diagnostics);
  void clearCompilerDiagnostics();
  void setKnownSymbols(const QSet<QString> &symbols);
  void setHoverProvider(std::function<QString(const QString &symbol)> provider);
  QString symbolUnderCursor() const;
  QString symbolAtPosition(const QPoint &viewportPos) const;
  void runRealtimeSyntaxCheck();

 signals:
  void goToDefinitionRequested(const QString &symbol);
  void zoomRequested(int deltaPoints);

 public slots:
  void jumpToLine(long line);

 protected:
  void paintEvent(QPaintEvent *event) override;
  void resizeEvent(QResizeEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void mousePressEvent(QMouseEvent *event) override;
  void wheelEvent(QWheelEvent *event) override;
  bool viewportEvent(QEvent *event) override;

 private slots:
  void highlightCurrentLine();
  void onTextChangedForDiagnostics();

 private:
  void rebuildDiagnostics();
  void editSelectedText(QTextCursor cursor,
                        std::function<void(QTextCursor cursor)> callback);

  void indentBlock(QTextCursor cursor);
  void indentSelectedText(QTextCursor cursor);
  void unindentSelectedText(QTextCursor cursor);
  void autoIndentOnNewLineInsertion(QTextCursor cursor);
  void autoUnindentOnClosingBraceInsertion(QTextCursor cursor);
  int countIndents(QString line);
  bool isLineAllTabs(QString line);

 private:
  EditorLineNumberWidget lineNumberArea_;
  SyntaxHighlighter highlighter_;
  AppTheme theme_ = AppTheme::NativeLight;
  bool usingDarkMode = false;
  int tabWidth_ = 4;
  int indentWidth_ = 4;
  QString ghostText_;
  QTimer diagTimer_;
  QVector<Diagnostic> realtimeDiagnostics_;
  QVector<Diagnostic> compilerDiagnostics_;
  QVector<Diagnostic> allDiagnostics_;
  QSet<QString> knownSymbols_;
  std::function<QString(const QString &symbol)> hoverProvider_;
};

#endif // EDITORWIDGET_H
