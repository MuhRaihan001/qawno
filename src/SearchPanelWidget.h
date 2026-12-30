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

#ifndef SEARCHPANELWIDGET_H
#define SEARCHPANELWIDGET_H

#include <atomic>
#include <memory>

#include <QLabel>
#include <QLineEdit>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVector>
#include <QWidget>

#include "Theme.h"

class SearchPanelWidget : public QWidget {
  Q_OBJECT

 public:
  struct MatchItem {
    int lineNumber = 0;
    QString snippet;
    QString fullLine;
  };

  struct FileResult {
    QString filePath;
    QString relPath;
    QString fileName;
    QVector<MatchItem> matches;
  };

  explicit SearchPanelWidget(QWidget *parent = 0);
  ~SearchPanelWidget() override;

  void setRootPath(const QString &path);
  void focusSearchInput(const QString &initialQuery = QString());
  void setTheme(AppTheme theme);
  void toggleDarkMode(bool darkMode);

 public slots:
  void runSearch();
  void clearSearch();

 signals:
  void resultActivated(const QString &filePath, int lineNumber);

 private slots:
  void onSearchTextChanged();
  void onItemClicked(QTreeWidgetItem *item, int column);
  void onItemDoubleClicked(QTreeWidgetItem *item, int column);

 private:
  void cancelActiveSearch();
  void applySearchResults(int generation,
                          const QVector<FileResult> &results,
                          int totalMatches,
                          bool limitReached);
  static bool isSearchableFile(const QString &filePath, qint64 fileSize);

 private:
  QWidget *headerWidget_;
  QLabel *titleLabel_;
  QToolButton *refreshButton_;
  QToolButton *collapseButton_;
  QToolButton *clearButton_;

  QLineEdit *searchInput_;
  QToolButton *caseButton_;
  QToolButton *wordButton_;
  QToolButton *regexButton_;

  QLabel *summaryLabel_;
  QTreeWidget *resultsTree_;
  QTimer *debounceTimer_;

  QString rootPath_;
  AppTheme theme_ = AppTheme::NativeLight;
  bool darkMode_ = false;

  int searchGeneration_ = 0;
  std::shared_ptr<std::atomic<bool>> cancelFlag_;
};

#endif // SEARCHPANELWIDGET_H
