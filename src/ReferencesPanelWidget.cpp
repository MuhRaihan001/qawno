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

#include "ReferencesPanelWidget.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QVBoxLayout>

ReferencesPanelWidget::ReferencesPanelWidget(QWidget *parent)
  : QWidget(parent)
{
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);

  QWidget *bar = new QWidget(this);
  QHBoxLayout *barLayout = new QHBoxLayout(bar);
  barLayout->setContentsMargins(8, 4, 8, 4);
  summaryLabel_ = new QLabel(tr("Press Shift+F12 on a symbol to find references."), bar);
  barLayout->addWidget(summaryLabel_);
  barLayout->addStretch();

  tree_ = new QTreeWidget(this);
  tree_->setColumnCount(3);
  tree_->setHeaderLabels(QStringList() << tr("Kind") << tr("Location") << tr("Preview"));
  tree_->setRootIsDecorated(false);
  tree_->setUniformRowHeights(true);
  tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  tree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
  tree_->header()->setSectionResizeMode(2, QHeaderView::Stretch);

  mainLayout->addWidget(bar);
  mainLayout->addWidget(tree_, 1);

  connect(tree_, &QTreeWidget::itemClicked, this, &ReferencesPanelWidget::onItemActivated);
  connect(tree_, &QTreeWidget::itemActivated, this, &ReferencesPanelWidget::onItemActivated);

  setTheme(AppTheme::NativeLight);
}

ReferencesPanelWidget::~ReferencesPanelWidget() = default;

void ReferencesPanelWidget::setTheme(AppTheme theme) {
  theme_ = theme;
  setStyleSheet(Theme::searchPanelStyleSheet(theme));
  rebuildTree();
}

void ReferencesPanelWidget::setReferences(const QString &symbolName, const QVector<PawnReference> &refs) {
  symbolName_ = symbolName;
  refs_ = refs;
  summaryLabel_->setText(tr("References to '%1': %2 match(es)").arg(symbolName_).arg(refs_.size()));
  rebuildTree();
}

void ReferencesPanelWidget::clearReferences() {
  symbolName_.clear();
  refs_.clear();
  summaryLabel_->setText(tr("Press Shift+F12 on a symbol to find references."));
  tree_->clear();
}

void ReferencesPanelWidget::rebuildTree() {
  tree_->clear();
  bool isModern = (theme_ == AppTheme::QawnoModern);
  bool isDark = Theme::isDark(theme_);
  QColor declColor = isModern ? QColor(ModernPaletteTokens::Accent) : (isDark ? QColor(0x4FC1FF) : QColor(0x005FB8));
  QColor refColor = isModern ? QColor(ModernPaletteTokens::TextSecondary) : (isDark ? QColor(0x9DA5B4) : QColor(0x555555));

  for (const PawnReference &r : refs_) {
    QTreeWidgetItem *item = new QTreeWidgetItem(tree_);
    item->setText(0, r.isDeclaration ? tr("Decl") : tr("Ref"));
    item->setForeground(0, QBrush(r.isDeclaration ? declColor : refColor));
    item->setText(1, QString("%1:%2").arg(QFileInfo(r.filePath).fileName()).arg(r.line));
    item->setText(2, r.preview);
    item->setData(0, Qt::UserRole, r.filePath);
    item->setData(0, Qt::UserRole + 1, r.line);
    item->setToolTip(1, r.filePath);
    item->setToolTip(2, r.preview);
  }
}

void ReferencesPanelWidget::onItemActivated(QTreeWidgetItem *item, int) {
  if (!item) return;
  QString path = item->data(0, Qt::UserRole).toString();
  int line = item->data(0, Qt::UserRole + 1).toInt();
  if (!path.isEmpty() && line > 0) {
    emit referenceActivated(path, line);
  }
}
