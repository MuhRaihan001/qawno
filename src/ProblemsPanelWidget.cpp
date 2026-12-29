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

#include "ProblemsPanelWidget.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QVBoxLayout>

ProblemsPanelWidget::ProblemsPanelWidget(QWidget *parent)
  : QWidget(parent)
{
  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);

  QWidget *bar = new QWidget(this);
  QHBoxLayout *barLayout = new QHBoxLayout(bar);
  barLayout->setContentsMargins(8, 3, 8, 3);
  barLayout->setSpacing(6);

  allButton_ = new QToolButton(bar);
  allButton_->setText(tr("All (0)"));
  allButton_->setCheckable(true);
  allButton_->setChecked(true);
  allButton_->setAutoRaise(true);

  errorsButton_ = new QToolButton(bar);
  errorsButton_->setText(tr("Errors (0)"));
  errorsButton_->setCheckable(true);
  errorsButton_->setAutoRaise(true);

  warningsButton_ = new QToolButton(bar);
  warningsButton_->setText(tr("Warnings (0)"));
  warningsButton_->setCheckable(true);
  warningsButton_->setAutoRaise(true);

  summaryLabel_ = new QLabel(tr("No problems detected."), bar);

  barLayout->addWidget(allButton_);
  barLayout->addWidget(errorsButton_);
  barLayout->addWidget(warningsButton_);
  barLayout->addStretch();
  barLayout->addWidget(summaryLabel_);

  tree_ = new QTreeWidget(this);
  tree_->setColumnCount(3);
  tree_->setHeaderLabels(QStringList() << tr("Severity") << tr("Message") << tr("Location"));
  tree_->setRootIsDecorated(false);
  tree_->setUniformRowHeights(true);
  tree_->header()->setStretchLastSection(false);
  tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
  tree_->header()->setSectionResizeMode(1, QHeaderView::Stretch);
  tree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);

  mainLayout->addWidget(bar);
  mainLayout->addWidget(tree_, 1);

  connect(allButton_, &QToolButton::clicked, this, &ProblemsPanelWidget::onFilterClicked);
  connect(errorsButton_, &QToolButton::clicked, this, &ProblemsPanelWidget::onFilterClicked);
  connect(warningsButton_, &QToolButton::clicked, this, &ProblemsPanelWidget::onFilterClicked);
  connect(tree_, &QTreeWidget::itemClicked, this, &ProblemsPanelWidget::onItemActivated);
  connect(tree_, &QTreeWidget::itemActivated, this, &ProblemsPanelWidget::onItemActivated);

  setTheme(AppTheme::NativeLight);
}

ProblemsPanelWidget::~ProblemsPanelWidget() = default;

void ProblemsPanelWidget::setTheme(AppTheme theme) {
  theme_ = theme;
  setStyleSheet(Theme::searchPanelStyleSheet(theme));
  rebuildTree();
}

void ProblemsPanelWidget::setProblems(const QVector<PawnProblem> &problems) {
  problems_ = problems;
  errorCount_ = 0;
  warningCount_ = 0;
  for (const PawnProblem &p : problems_) {
    if (p.isWarning) ++warningCount_;
    else ++errorCount_;
  }
  allButton_->setText(tr("All (%1)").arg(problems_.size()));
  errorsButton_->setText(tr("Errors (%1)").arg(errorCount_));
  warningsButton_->setText(tr("Warnings (%1)").arg(warningCount_));
  summaryLabel_->setText(problems_.isEmpty()
    ? tr("No problems detected.")
    : tr("%1 error(s), %2 warning(s)").arg(errorCount_).arg(warningCount_));
  rebuildTree();
}

void ProblemsPanelWidget::clearProblems() {
  setProblems({});
}

void ProblemsPanelWidget::onFilterClicked() {
  QObject *s = sender();
  if (s == errorsButton_) filterMode_ = 1;
  else if (s == warningsButton_) filterMode_ = 2;
  else filterMode_ = 0;

  allButton_->setChecked(filterMode_ == 0);
  errorsButton_->setChecked(filterMode_ == 1);
  warningsButton_->setChecked(filterMode_ == 2);
  rebuildTree();
}

void ProblemsPanelWidget::rebuildTree() {
  tree_->clear();
  bool isModern = (theme_ == AppTheme::QawnoModern);
  bool isDark = Theme::isDark(theme_);
  QColor errColor = isModern ? QColor(ModernPaletteTokens::Error) : (isDark ? QColor(0xF14C4C) : QColor(0xC62828));
  QColor warnColor = isModern ? QColor(ModernPaletteTokens::Warning) : (isDark ? QColor(0xCCA700) : QColor(0x9A6700));

  for (const PawnProblem &p : problems_) {
    if (filterMode_ == 1 && p.isWarning) continue;
    if (filterMode_ == 2 && !p.isWarning) continue;

    QString sev = p.isWarning ? tr("Warning") : tr("Error");
    if (!p.code.isEmpty()) sev += " " + p.code;
    QString loc = QString("%1:%2").arg(QFileInfo(p.filePath).fileName()).arg(p.line);

    QTreeWidgetItem *item = new QTreeWidgetItem(tree_);
    item->setText(0, sev);
    item->setText(1, p.message);
    item->setText(2, loc);
    item->setForeground(0, QBrush(p.isWarning ? warnColor : errColor));
    item->setData(0, Qt::UserRole, p.filePath);
    item->setData(0, Qt::UserRole + 1, p.line);
    item->setToolTip(1, p.message);
    item->setToolTip(2, QString("%1:%2").arg(p.filePath).arg(p.line));
  }
}

void ProblemsPanelWidget::onItemActivated(QTreeWidgetItem *item, int) {
  if (!item) return;
  QString path = item->data(0, Qt::UserRole).toString();
  int line = item->data(0, Qt::UserRole + 1).toInt();
  if (!path.isEmpty() && line > 0) {
    emit problemActivated(path, line);
  }
}
