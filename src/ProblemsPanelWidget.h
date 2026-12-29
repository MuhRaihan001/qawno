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

#ifndef PROBLEMSPANELWIDGET_H
#define PROBLEMSPANELWIDGET_H

#include <QLabel>
#include <QToolButton>
#include <QTreeWidget>
#include <QWidget>

#include "PawnIntelligence.h"
#include "Theme.h"

class ProblemsPanelWidget : public QWidget {
  Q_OBJECT

 public:
  explicit ProblemsPanelWidget(QWidget *parent = 0);
  ~ProblemsPanelWidget() override;

  void setProblems(const QVector<PawnProblem> &problems);
  void clearProblems();
  int errorCount() const { return errorCount_; }
  int warningCount() const { return warningCount_; }
  void setTheme(AppTheme theme);

 signals:
  void problemActivated(const QString &filePath, int lineNumber);

 private slots:
  void onFilterClicked();
  void onItemActivated(QTreeWidgetItem *item, int column);

 private:
  void rebuildTree();

  QToolButton *allButton_;
  QToolButton *errorsButton_;
  QToolButton *warningsButton_;
  QLabel *summaryLabel_;
  QTreeWidget *tree_;

  QVector<PawnProblem> problems_;
  int errorCount_ = 0;
  int warningCount_ = 0;
  int filterMode_ = 0; // 0 = All, 1 = Errors, 2 = Warnings
  AppTheme theme_ = AppTheme::NativeLight;
};

#endif // PROBLEMSPANELWIDGET_H
