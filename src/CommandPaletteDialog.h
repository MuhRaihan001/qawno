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

#ifndef COMMANDPALETTEDIALOG_H
#define COMMANDPALETTEDIALOG_H

#include <functional>

#include <QAction>
#include <QDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QVector>

#include "Theme.h"

class CommandPaletteDialog : public QDialog {
  Q_OBJECT

 public:
  struct CommandEntry {
    QString title;
    QString category;
    QString shortcut;
    QAction *action = nullptr;
    std::function<void()> callback;
  };

  explicit CommandPaletteDialog(QWidget *parent = 0);
  ~CommandPaletteDialog() override;

  void openWithCommands(const QVector<CommandEntry> &commands, AppTheme theme);

 protected:
  bool eventFilter(QObject *watched, QEvent *event) override;

 private slots:
  void onQueryChanged(const QString &text);
  void onItemClicked(QListWidgetItem *item);
  void executeCurrent();

 private:
  void updateList(const QString &query);
  static int fuzzyScore(const QString &query, const CommandEntry &entry);

  QLineEdit *searchEdit_;
  QListWidget *resultsList_;
  QVector<CommandEntry> commands_;
};

#endif // COMMANDPALETTEDIALOG_H
