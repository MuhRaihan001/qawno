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

#include "CommandPaletteDialog.h"

#include <QKeyEvent>
#include <QVBoxLayout>

#include <algorithm>

CommandPaletteDialog::CommandPaletteDialog(QWidget *parent)
  : QDialog(parent)
{
  setWindowFlags(Qt::Popup | Qt::FramelessWindowHint);
  setAttribute(Qt::WA_DeleteOnClose, false);
  setObjectName("quickOpenDialog");
  setFixedWidth(560);

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(8, 8, 8, 8);
  layout->setSpacing(6);

  searchEdit_ = new QLineEdit(this);
  searchEdit_->setObjectName("quickOpenInput");
  searchEdit_->setPlaceholderText(tr("Type a command to run..."));
  searchEdit_->installEventFilter(this);

  resultsList_ = new QListWidget(this);
  resultsList_->setObjectName("quickOpenList");
  resultsList_->setFrameShape(QFrame::NoFrame);
  resultsList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  resultsList_->setMaximumHeight(360);
  resultsList_->setMinimumHeight(180);

  layout->addWidget(searchEdit_);
  layout->addWidget(resultsList_);

  connect(searchEdit_, &QLineEdit::textChanged, this, &CommandPaletteDialog::onQueryChanged);
  connect(resultsList_, &QListWidget::itemClicked, this, &CommandPaletteDialog::onItemClicked);
}

CommandPaletteDialog::~CommandPaletteDialog() = default;

void CommandPaletteDialog::openWithCommands(const QVector<CommandEntry> &commands, AppTheme theme) {
  commands_ = commands;
  setStyleSheet(Theme::quickOpenStyleSheet(theme));

  searchEdit_->clear();
  updateList(QString());

  if (parentWidget()) {
    QPoint parentTopLeft = parentWidget()->mapToGlobal(QPoint(0, 0));
    int x = parentTopLeft.x() + (parentWidget()->width() - width()) / 2;
    int y = parentTopLeft.y() + 48;
    move(x, y);
  }

  show();
  raise();
  activateWindow();
  searchEdit_->setFocus(Qt::PopupFocusReason);
}

bool CommandPaletteDialog::eventFilter(QObject *watched, QEvent *event) {
  if (watched == searchEdit_ && event->type() == QEvent::KeyPress) {
    QKeyEvent *ke = static_cast<QKeyEvent *>(event);
    if (ke->key() == Qt::Key_Escape) {
      hide();
      return true;
    }
    if (ke->key() == Qt::Key_Down) {
      int row = resultsList_->currentRow();
      if (row + 1 < resultsList_->count()) {
        resultsList_->setCurrentRow(row + 1);
      }
      return true;
    }
    if (ke->key() == Qt::Key_Up) {
      int row = resultsList_->currentRow();
      if (row > 0) {
        resultsList_->setCurrentRow(row - 1);
      }
      return true;
    }
    if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
      executeCurrent();
      return true;
    }
  }
  return QDialog::eventFilter(watched, event);
}

int CommandPaletteDialog::fuzzyScore(const QString &query, const CommandEntry &entry) {
  if (query.isEmpty()) return 100;
  QString full = entry.category.isEmpty()
    ? entry.title
    : QString("%1: %2").arg(entry.category, entry.title);
  QString lowerFull = full.toLower();
  QString lowerQuery = query.toLower();

  if (lowerFull.startsWith(lowerQuery)) return 500 - lowerFull.length();
  int idx = lowerFull.indexOf(lowerQuery);
  if (idx != -1) return 350 - idx;

  // Subsequence fuzzy match
  int qi = 0;
  int score = 0;
  int consecutive = 0;
  for (int i = 0; i < lowerFull.length() && qi < lowerQuery.length(); ++i) {
    if (lowerFull[i] == lowerQuery[qi]) {
      ++qi;
      ++consecutive;
      score += 10 + consecutive * 4;
    } else {
      consecutive = 0;
    }
  }
  return (qi == lowerQuery.length()) ? score : -1;
}

void CommandPaletteDialog::onQueryChanged(const QString &text) {
  updateList(text);
}

void CommandPaletteDialog::updateList(const QString &query) {
  resultsList_->clear();

  struct Scored {
    int index;
    int score;
  };
  QVector<Scored> matches;
  QString q = query.trimmed();

  for (int i = 0; i < commands_.size(); ++i) {
    const CommandEntry &cmd = commands_[i];
    if (cmd.action && !cmd.action->isEnabled()) continue;
    int sc = fuzzyScore(q, cmd);
    if (sc >= 0) {
      matches.append({i, sc});
    }
  }

  std::sort(matches.begin(), matches.end(), [&](const Scored &a, const Scored &b) {
    if (a.score != b.score) return a.score > b.score;
    return commands_[a.index].title.compare(commands_[b.index].title, Qt::CaseInsensitive) < 0;
  });

  int limit = qMin(matches.size(), 60);
  for (int i = 0; i < limit; ++i) {
    const CommandEntry &cmd = commands_[matches[i].index];
    QString label = cmd.category.isEmpty()
      ? cmd.title
      : QString("%1: %2").arg(cmd.category, cmd.title);
    if (!cmd.shortcut.isEmpty()) {
      label += QString("    [%1]").arg(cmd.shortcut);
    }
    QListWidgetItem *item = new QListWidgetItem(label, resultsList_);
    item->setData(Qt::UserRole, matches[i].index);
  }

  if (resultsList_->count() > 0) {
    resultsList_->setCurrentRow(0);
  }
}

void CommandPaletteDialog::onItemClicked(QListWidgetItem *item) {
  if (!item) return;
  resultsList_->setCurrentItem(item);
  executeCurrent();
}

void CommandPaletteDialog::executeCurrent() {
  QListWidgetItem *item = resultsList_->currentItem();
  if (!item) {
    hide();
    return;
  }
  int idx = item->data(Qt::UserRole).toInt();
  hide();
  if (idx >= 0 && idx < commands_.size()) {
    const CommandEntry &cmd = commands_[idx];
    if (cmd.action) {
      cmd.action->trigger();
    } else if (cmd.callback) {
      cmd.callback();
    }
  }
}
