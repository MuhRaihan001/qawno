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

#include "SymbolOutlineWidget.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QVBoxLayout>

SymbolOutlineWidget::SymbolOutlineWidget(QWidget *parent)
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

  titleLabel_ = new QLabel(tr("OUTLINE"), headerWidget_);
  QFont f = titleLabel_->font();
  f.setBold(true);
  f.setPointSize(qMax(8, f.pointSize() - 1));
  titleLabel_->setFont(f);
  headerLayout->addWidget(titleLabel_);
  headerLayout->addStretch();

  QWidget *filterBox = new QWidget(this);
  QVBoxLayout *filterLayout = new QVBoxLayout(filterBox);
  filterLayout->setContentsMargins(6, 6, 6, 4);
  filterLayout->setSpacing(0);

  filterEdit_ = new QLineEdit(filterBox);
  filterEdit_->setPlaceholderText(tr("Filter symbols..."));
  filterEdit_->setClearButtonEnabled(true);
  filterLayout->addWidget(filterEdit_);

  tree_ = new QTreeWidget(this);
  tree_->setHeaderHidden(true);
  tree_->setIndentation(14);
  tree_->setUniformRowHeights(true);
  tree_->setRootIsDecorated(true);
  tree_->setAnimated(false);

  mainLayout->addWidget(headerWidget_);
  mainLayout->addWidget(filterBox);
  mainLayout->addWidget(tree_, 1);

  connect(filterEdit_, &QLineEdit::textChanged, this, &SymbolOutlineWidget::onFilterChanged);
  connect(tree_, &QTreeWidget::itemClicked, this, &SymbolOutlineWidget::onItemActivated);
  connect(tree_, &QTreeWidget::itemActivated, this, &SymbolOutlineWidget::onItemActivated);

  setTheme(AppTheme::NativeLight);
}

SymbolOutlineWidget::~SymbolOutlineWidget() = default;

void SymbolOutlineWidget::setTheme(AppTheme theme) {
  theme_ = theme;
  setStyleSheet(Theme::searchPanelStyleSheet(theme));
}

void SymbolOutlineWidget::focusFilter() {
  filterEdit_->setFocus(Qt::OtherFocusReason);
  filterEdit_->selectAll();
}

void SymbolOutlineWidget::setSymbols(const QString &filePath, const QVector<PawnSymbol> &symbols) {
  filePath_ = filePath;
  symbols_ = symbols;
  QString fname = filePath.isEmpty() ? tr("OUTLINE") : QFileInfo(filePath).fileName().toUpper();
  titleLabel_->setText(tr("OUTLINE — %1").arg(fname));
  rebuildTree();
}

void SymbolOutlineWidget::clearSymbols() {
  filePath_.clear();
  symbols_.clear();
  titleLabel_->setText(tr("OUTLINE"));
  tree_->clear();
}

void SymbolOutlineWidget::onFilterChanged(const QString &) {
  rebuildTree();
}

void SymbolOutlineWidget::rebuildTree() {
  tree_->clear();
  QString filter = filterEdit_->text().trimmed().toLower();

  auto groupNameFor = [](PawnSymbolKind kind) -> QString {
    switch (kind) {
    case PawnSymbolKind::Callback:
    case PawnSymbolKind::Public:
      return QStringLiteral("Publics & Callbacks");
    case PawnSymbolKind::Function:
    case PawnSymbolKind::Stock:
    case PawnSymbolKind::Forward:
    case PawnSymbolKind::Native:
      return QStringLiteral("Functions");
    case PawnSymbolKind::Class:
    case PawnSymbolKind::Interface:
    case PawnSymbolKind::Method:
    case PawnSymbolKind::Field:
    case PawnSymbolKind::Namespace:
      return QStringLiteral("Classes & Namespaces");
    case PawnSymbolKind::Enum:
    case PawnSymbolKind::EnumValue:
      return QStringLiteral("Enumerations");
    case PawnSymbolKind::Macro:
    case PawnSymbolKind::Constant:
      return QStringLiteral("Macros & Constants");
    case PawnSymbolKind::Variable:
    case PawnSymbolKind::Tag:
    default:
      return QStringLiteral("Variables");
    }
  };

  QStringList groupOrder = {
    "Publics & Callbacks",
    "Functions",
    "Classes & Namespaces",
    "Enumerations",
    "Macros & Constants",
    "Variables"
  };

  QHash<QString, QTreeWidgetItem*> groups;
  QHash<QString, int> groupCounts;

  for (const PawnSymbol &sym : symbols_) {
    // Skip individual enum values unless user is actively filtering
    if (sym.kind == PawnSymbolKind::EnumValue && filter.isEmpty()) {
      continue;
    }
    if (!filter.isEmpty() && !sym.name.toLower().contains(filter) &&
        !sym.signature.toLower().contains(filter)) {
      continue;
    }

    QString gName = groupNameFor(sym.kind);
    if (!groups.contains(gName)) {
      QTreeWidgetItem *gItem = new QTreeWidgetItem();
      QFont gf = gItem->font(0);
      gf.setBold(true);
      gItem->setFont(0, gf);
      groups.insert(gName, gItem);
    }

    QString display = sym.name;
    if (!sym.scope.isEmpty()) {
      display = QString("%1::%2").arg(sym.scope, sym.name);
    }
    display += QString("  [%1] :%2").arg(PawnSymbol::kindShortTag(sym.kind)).arg(sym.line);

    QTreeWidgetItem *item = new QTreeWidgetItem(groups.value(gName));
    item->setText(0, display);
    item->setData(0, Qt::UserRole, sym.filePath);
    item->setData(0, Qt::UserRole + 1, sym.line);
    item->setToolTip(0, sym.signature.isEmpty() ? sym.name : sym.signature);
    groupCounts[gName] += 1;
  }

  for (const QString &gName : groupOrder) {
    if (groups.contains(gName)) {
      QTreeWidgetItem *gItem = groups.value(gName);
      gItem->setText(0, QString("%1 (%2)").arg(gName).arg(groupCounts.value(gName)));
      tree_->addTopLevelItem(gItem);
      gItem->setExpanded(true);
    }
  }
}

void SymbolOutlineWidget::onItemActivated(QTreeWidgetItem *item, int) {
  if (!item) return;
  int line = item->data(0, Qt::UserRole + 1).toInt();
  if (line > 0) {
    QString fp = item->data(0, Qt::UserRole).toString();
    emit symbolActivated(fp.isEmpty() ? filePath_ : fp, line);
  }
}
