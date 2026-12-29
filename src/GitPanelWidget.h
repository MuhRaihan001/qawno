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

#ifndef GITPANELWIDGET_H
#define GITPANELWIDGET_H

#include <functional>

#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QWidget>

#include "Theme.h"

class GitPanelWidget : public QWidget {
  Q_OBJECT

 public:
  explicit GitPanelWidget(QWidget *parent = 0);
  ~GitPanelWidget() override;

  void setRootPath(const QString &path);
  void setTheme(AppTheme theme);
  void toggleDarkMode(bool darkMode);

 public slots:
  void refresh();

 signals:
  void fileOpened(const QString &filePath);
  void statusMessageRequested(const QString &message);

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

 private slots:
  void onCommitClicked();
  void onStageAllClicked();
  void onPullClicked();
  void onPushClicked();
  void onInitRepoClicked();
  void onBranchButtonClicked();
  void onChangeItemDoubleClicked(QTreeWidgetItem *item, int column);
  void onChangesContextMenu(const QPoint &pos);
  void onCommitItemClicked(QTreeWidgetItem *item, int column);

 private:
  void runGitAsync(const QStringList &args,
                   std::function<void(bool ok, const QString &stdOut, const QString &stdErr)> callback);
  void setBusy(bool busy);
  void loadChangesAsync();
  void loadGraphAsync();
  void showDiffAsync(const QString &relPath, bool staged);
  void createNewBranch();
  void checkoutBranch(const QString &branchName);
  void mergeBranch(const QString &branchName);
  void deleteBranch(const QString &branchName);

 private:
  QWidget *headerWidget_;
  QLabel *titleLabel_;
  QToolButton *branchButton_;
  QToolButton *stageAllButton_;
  QToolButton *pullButton_;
  QToolButton *pushButton_;
  QToolButton *refreshButton_;

  QStackedWidget *stack_;
  QWidget *noRepoPage_;
  QLabel *noRepoLabel_;
  QPushButton *initRepoButton_;

  QWidget *repoPage_;
  QPlainTextEdit *commitMessageEdit_;
  QPushButton *commitButton_;
  QSplitter *splitter_;
  QTreeWidget *changesTree_;
  QTreeWidgetItem *stagedGroup_;
  QTreeWidgetItem *unstagedGroup_;

  QWidget *graphContainer_;
  QLabel *graphHeaderLabel_;
  QTreeWidget *graphTree_;

  QString rootPath_;
  QString currentBranch_;
  AppTheme theme_ = AppTheme::NativeLight;
  bool darkMode_ = false;
  bool refreshInFlight_ = false;
  bool actionInFlight_ = false;
};

#endif // GITPANELWIDGET_H
