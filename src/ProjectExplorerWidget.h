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

#ifndef PROJECTEXPLORERWIDGET_H
#define PROJECTEXPLORERWIDGET_H

#include <QFileSystemModel>
#include <QLabel>
#include <QPushButton>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeView>
#include <QWidget>

#include "Theme.h"

class ProjectExplorerWidget : public QWidget {
  Q_OBJECT

 public:
  explicit ProjectExplorerWidget(QWidget *parent = 0);
  ~ProjectExplorerWidget() override;

  void setRootPath(const QString &path);
  void clearRootPath();
  QString rootPath() const;
  bool hasOpenFolder() const;

  void selectFile(const QString &filePath);
  void setTheme(AppTheme theme);
  void toggleDarkMode(bool darkMode);

 public slots:
  void refresh();
  void collapseAll();

 signals:
  void fileOpened(const QString &filePath);
  void openFolderRequested();
  void fileRenamed(const QString &oldPath, const QString &newPath);
  void fileDeleted(const QString &filePath);
  void statusMessageRequested(const QString &message);

 private slots:
  void onItemClicked(const QModelIndex &index);
  void onItemActivated(const QModelIndex &index);
  void onCustomContextMenuRequested(const QPoint &pos);
  void createNewFile();
  void createNewFolder();

 private:
  QString targetDirectoryForIndex(const QModelIndex &index) const;
  void createNewFileIn(const QString &dirPath);
  void createNewFolderIn(const QString &dirPath);
  void renameItem(const QModelIndex &index);
  void deleteItem(const QModelIndex &index);
  void revealInFileManager(const QString &path);
  void openFileIndex(const QModelIndex &index);
  bool isBinaryFile(const QString &filePath) const;
  void updateHeaderButtons();

 private:
  QWidget *headerWidget_;
  QLabel *titleLabel_;
  QToolButton *newFileButton_;
  QToolButton *newFolderButton_;
  QToolButton *collapseAllButton_;
  QToolButton *refreshButton_;

  QStackedWidget *stack_;
  QWidget *emptyPage_;
  QLabel *emptyLabel_;
  QPushButton *openFolderButton_;

  QTreeView *treeView_;
  QFileSystemModel *model_;

  QString rootPath_;
  AppTheme theme_ = AppTheme::NativeLight;
  bool darkMode_ = false;
};

#endif // PROJECTEXPLORERWIDGET_H
