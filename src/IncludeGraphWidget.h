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

#ifndef INCLUDEGRAPHWIDGET_H
#define INCLUDEGRAPHWIDGET_H

#include <QLabel>
#include <QToolButton>
#include <QTreeWidget>
#include <QWidget>

#include "PawnIntelligence.h"
#include "Theme.h"

class IncludeGraphWidget : public QWidget {
  Q_OBJECT

 public:
  explicit IncludeGraphWidget(QWidget *parent = 0);
  ~IncludeGraphWidget() override;

  void updateView(const PawnIncludeNode &rootNode,
                  const QStringList &includeDirs,
                  const QStringList &possiblyUnused);
  void setTheme(AppTheme theme);

 signals:
  void fileOpenRequested(const QString &filePath, int lineNumber);
  void refreshRequested();

 private slots:
  void onItemActivated(QTreeWidgetItem *item, int column);

 private:
  void addNodeRecursive(QTreeWidgetItem *parent, const PawnIncludeNode &node, int depth);

  QWidget *headerWidget_;
  QLabel *titleLabel_;
  QToolButton *refreshButton_;
  QTreeWidget *graphTree_;
  QTreeWidget *managerTree_;
  AppTheme theme_ = AppTheme::NativeLight;
};

#endif // INCLUDEGRAPHWIDGET_H
