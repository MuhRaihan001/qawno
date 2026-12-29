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

#ifndef QUICKOPENDIALOG_H
#define QUICKOPENDIALOG_H

#include <QDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QStringList>
#include <QVector>

#include "Theme.h"

class QuickOpenDialog : public QDialog {
  Q_OBJECT

 public:
  explicit QuickOpenDialog(QWidget *parent = 0);
  ~QuickOpenDialog() override;

  void openForProject(const QString &rootPath,
                      const QStringList &recentFiles,
                      AppTheme theme);

 signals:
  void fileSelected(const QString &filePath, int lineNumber);

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

 private slots:
  void onQueryChanged(const QString &text);
  void onItemClicked(QListWidgetItem *item);
  void acceptCurrent();

 private:
  struct FileEntry {
    QString fullPath;
    QString fileName;
    QString relDir;
    QString relPath;
    bool isRecent = false;
  };

  void applyTheme(AppTheme theme);
  void collectFiles(const QString &rootPath, const QStringList &recentFiles);
  void updateList(const QString &rawQuery);
  static int fuzzyScore(const QString &query, const FileEntry &entry);
  static QIcon iconForFile(const QString &fileName);

 private:
  QLineEdit *searchEdit_;
  QListWidget *resultsList_;
  QVector<FileEntry> entries_;
  AppTheme theme_ = AppTheme::NativeLight;
  bool darkMode_ = false;
  int pendingLine_ = -1;
};

#endif // QUICKOPENDIALOG_H
