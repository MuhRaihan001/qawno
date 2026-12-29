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

#include "IncludeGraphWidget.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QSplitter>
#include <QVBoxLayout>

IncludeGraphWidget::IncludeGraphWidget(QWidget *parent)
  : QWidget(parent)
{
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);

  headerWidget_ = new QWidget(this);
  headerWidget_->setObjectName("searchHeader");
  QHBoxLayout *headerLayout = new QHBoxLayout(headerWidget_);
  headerLayout->setContentsMargins(8, 4, 6, 4);
  headerLayout->setSpacing(4);

  titleLabel_ = new QLabel(tr("INCLUDES"), headerWidget_);
  QFont f = titleLabel_->font();
  f.setBold(true);
  f.setPointSize(qMax(8, f.pointSize() - 1));
  titleLabel_->setFont(f);

  refreshButton_ = new QToolButton(headerWidget_);
  refreshButton_->setText(tr("Refresh"));
  refreshButton_->setAutoRaise(true);

  headerLayout->addWidget(titleLabel_);
  headerLayout->addStretch();
  headerLayout->addWidget(refreshButton_);

  QSplitter *splitter = new QSplitter(Qt::Vertical, this);

  graphTree_ = new QTreeWidget(splitter);
  graphTree_->setHeaderLabel(tr("Dependency Graph"));
  graphTree_->setIndentation(14);
  graphTree_->setUniformRowHeights(true);

  managerTree_ = new QTreeWidget(splitter);
  managerTree_->setHeaderLabel(tr("Include Manager"));
  managerTree_->setIndentation(14);
  managerTree_->setUniformRowHeights(true);

  splitter->addWidget(graphTree_);
  splitter->addWidget(managerTree_);
  splitter->setStretchFactor(0, 3);
  splitter->setStretchFactor(1, 2);

  mainLayout->addWidget(headerWidget_);
  mainLayout->addWidget(splitter, 1);

  connect(refreshButton_, &QToolButton::clicked, this, &IncludeGraphWidget::refreshRequested);
  connect(graphTree_, &QTreeWidget::itemClicked, this, &IncludeGraphWidget::onItemActivated);
  connect(graphTree_, &QTreeWidget::itemActivated, this, &IncludeGraphWidget::onItemActivated);
  connect(managerTree_, &QTreeWidget::itemClicked, this, &IncludeGraphWidget::onItemActivated);

  setTheme(AppTheme::NativeLight);
}

IncludeGraphWidget::~IncludeGraphWidget() = default;

void IncludeGraphWidget::setTheme(AppTheme theme) {
  theme_ = theme;
  setStyleSheet(Theme::searchPanelStyleSheet(theme));
}

void IncludeGraphWidget::updateView(const PawnIncludeNode &rootNode,
                                    const QStringList &includeDirs,
                                    const QStringList &possiblyUnused) {
  graphTree_->clear();
  managerTree_->clear();

  QTreeWidgetItem *rootItem = new QTreeWidgetItem(graphTree_);
  rootItem->setText(0, rootNode.displayName);
  rootItem->setData(0, Qt::UserRole, rootNode.resolvedPath);
  rootItem->setData(0, Qt::UserRole + 1, 1);
  QFont rf = rootItem->font(0);
  rf.setBold(true);
  rootItem->setFont(0, rf);

  QStringList missingList;
  QStringList ambiguousList;

  std::function<void(const PawnIncludeNode&)> collectIssues = [&](const PawnIncludeNode &node) {
    for (const PawnIncludeNode &c : node.children) {
      if (!c.exists) {
        QString entry = QString("%1 (line %2)").arg(c.displayName).arg(c.line);
        if (!missingList.contains(entry)) missingList.append(entry);
      }
      if (c.ambiguousPaths.size() > 1) {
        QString entry = QString("%1 (%2 matches)").arg(c.displayName).arg(c.ambiguousPaths.size());
        if (!ambiguousList.contains(entry)) ambiguousList.append(entry);
      }
      if (!c.isCircular) {
        collectIssues(c);
      }
    }
  };
  collectIssues(rootNode);

  for (const PawnIncludeNode &child : rootNode.children) {
    addNodeRecursive(rootItem, child, 1);
  }
  rootItem->setExpanded(true);

  bool isModern = (theme_ == AppTheme::QawnoModern);
  bool isDark = Theme::isDark(theme_);
  QColor errColor = isModern ? QColor(ModernPaletteTokens::Error) : (isDark ? QColor(0xF14C4C) : QColor(0xC62828));
  QColor warnColor = isModern ? QColor(ModernPaletteTokens::Warning) : (isDark ? QColor(0xCCA700) : QColor(0x9A6700));
  QColor mutedColor = isModern ? QColor(ModernPaletteTokens::TextSecondary) : (isDark ? QColor(0x9DA5B4) : QColor(0x555555));

  // Include Manager: Configured Directories
  QTreeWidgetItem *dirsGroup = new QTreeWidgetItem(managerTree_);
  dirsGroup->setText(0, tr("Include Directories (%1)").arg(includeDirs.size()));
  QFont gf = dirsGroup->font(0);
  gf.setBold(true);
  dirsGroup->setFont(0, gf);
  for (const QString &d : includeDirs) {
    QTreeWidgetItem *di = new QTreeWidgetItem(dirsGroup);
    di->setText(0, d);
    di->setToolTip(0, d);
    di->setForeground(0, QBrush(mutedColor));
  }
  dirsGroup->setExpanded(true);

  // Unresolved Includes
  if (!missingList.isEmpty()) {
    QTreeWidgetItem *missGroup = new QTreeWidgetItem(managerTree_);
    missGroup->setText(0, tr("Unresolved Includes (%1)").arg(missingList.size()));
    missGroup->setFont(0, gf);
    missGroup->setForeground(0, QBrush(errColor));
    for (const QString &m : missingList) {
      QTreeWidgetItem *mi = new QTreeWidgetItem(missGroup);
      mi->setText(0, m);
      mi->setForeground(0, QBrush(errColor));
    }
    missGroup->setExpanded(true);
  }

  // Ambiguous Includes
  if (!ambiguousList.isEmpty()) {
    QTreeWidgetItem *ambGroup = new QTreeWidgetItem(managerTree_);
    ambGroup->setText(0, tr("Ambiguous Resolution (%1)").arg(ambiguousList.size()));
    ambGroup->setFont(0, gf);
    ambGroup->setForeground(0, QBrush(warnColor));
    for (const QString &a : ambiguousList) {
      QTreeWidgetItem *ai = new QTreeWidgetItem(ambGroup);
      ai->setText(0, a);
      ai->setForeground(0, QBrush(warnColor));
    }
    ambGroup->setExpanded(true);
  }

  // Possibly Unused Direct Includes (conservative)
  if (!possiblyUnused.isEmpty()) {
    QTreeWidgetItem *unGroup = new QTreeWidgetItem(managerTree_);
    unGroup->setText(0, tr("Possibly Unused (%1)").arg(possiblyUnused.size()));
    unGroup->setFont(0, gf);
    unGroup->setForeground(0, QBrush(warnColor));
    for (const QString &u : possiblyUnused) {
      QTreeWidgetItem *ui = new QTreeWidgetItem(unGroup);
      ui->setText(0, u);
      ui->setToolTip(0, tr("No directly declared symbols from this include were found in the current file (verify before removing)."));
      ui->setForeground(0, QBrush(warnColor));
    }
    unGroup->setExpanded(true);
  }
}

void IncludeGraphWidget::addNodeRecursive(QTreeWidgetItem *parent, const PawnIncludeNode &node, int depth) {
  bool isModern = (theme_ == AppTheme::QawnoModern);
  bool isDark = Theme::isDark(theme_);
  QColor errColor = isModern ? QColor(ModernPaletteTokens::Error) : (isDark ? QColor(0xF14C4C) : QColor(0xC62828));
  QColor warnColor = isModern ? QColor(ModernPaletteTokens::Warning) : (isDark ? QColor(0xCCA700) : QColor(0x9A6700));
  QColor indirectColor = isModern ? QColor(ModernPaletteTokens::TextSecondary) : (isDark ? QColor(0x9DA5B4) : QColor(0x666666));

  QString label = node.displayName;
  if (!node.exists) {
    label += tr("  [missing]");
  } else if (node.isCircular) {
    label += tr("  [circular]");
  } else if (node.isAlreadyExpanded) {
    label += tr("  [shared]");
  } else if (node.ambiguousPaths.size() > 1) {
    label += tr("  [ambiguous]");
  } else if (!node.isDirect) {
    label += tr("  (indirect)");
  }

  QTreeWidgetItem *item = new QTreeWidgetItem(parent);
  item->setText(0, label);
  item->setData(0, Qt::UserRole, node.resolvedPath);
  item->setData(0, Qt::UserRole + 1, 1);

  if (!node.exists) {
    item->setForeground(0, QBrush(errColor));
    item->setToolTip(0, tr("Could not resolve include '%1' (line %2)").arg(node.displayName).arg(node.line));
  } else if (node.isCircular || node.ambiguousPaths.size() > 1) {
    item->setForeground(0, QBrush(warnColor));
    item->setToolTip(0, node.ambiguousPaths.size() > 1
      ? tr("Multiple matches:\n%1").arg(node.ambiguousPaths.join("\n"))
      : tr("Circular dependency: %1").arg(node.resolvedPath));
  } else {
    if (!node.isDirect) {
      item->setForeground(0, QBrush(indirectColor));
    }
    item->setToolTip(0, node.resolvedPath);
  }

  for (const PawnIncludeNode &child : node.children) {
    addNodeRecursive(item, child, depth + 1);
  }
  if (depth <= 1) {
    item->setExpanded(true);
  }
}

void IncludeGraphWidget::onItemActivated(QTreeWidgetItem *item, int) {
  if (!item) return;
  QString path = item->data(0, Qt::UserRole).toString();
  int line = item->data(0, Qt::UserRole + 1).toInt();
  if (!path.isEmpty() && QFileInfo::exists(path)) {
    emit fileOpenRequested(path, line > 0 ? line : 1);
  }
}
