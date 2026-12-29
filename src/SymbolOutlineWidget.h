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

#ifndef SYMBOLOUTLINEWIDGET_H
#define SYMBOLOUTLINEWIDGET_H

#include <QLabel>
#include <QLineEdit>
#include <QTreeWidget>
#include <QWidget>

#include "PawnIntelligence.h"
#include "Theme.h"

class SymbolOutlineWidget : public QWidget {
  Q_OBJECT

 public:
  explicit SymbolOutlineWidget(QWidget *parent = 0);
  ~SymbolOutlineWidget() override;

  void setSymbols(const QString &filePath, const QVector<PawnSymbol> &symbols);
  void clearSymbols();
  void focusFilter();
  void setTheme(AppTheme theme);

 signals:
  void symbolActivated(const QString &filePath, int lineNumber);

 private slots:
  void onFilterChanged(const QString &text);
  void onItemActivated(QTreeWidgetItem *item, int column);

 private:
  void rebuildTree();

  QWidget *headerWidget_;
  QLabel *titleLabel_;
  QLineEdit *filterEdit_;
  QTreeWidget *tree_;

  QString filePath_;
  QVector<PawnSymbol> symbols_;
  AppTheme theme_ = AppTheme::NativeLight;
};

#endif // SYMBOLOUTLINEWIDGET_H
