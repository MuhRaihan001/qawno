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

#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QProcess>
#include <QStyle>
#include <QVBoxLayout>

#include "GitPanelWidget.h"

GitPanelWidget::GitPanelWidget(QWidget *parent)
  : QWidget(parent),
    headerWidget_(new QWidget(this)),
    titleLabel_(new QLabel(tr("SOURCE CONTROL"), headerWidget_)),
    branchButton_(new QToolButton(headerWidget_)),
    stageAllButton_(new QToolButton(headerWidget_)),
    pullButton_(new QToolButton(headerWidget_)),
    pushButton_(new QToolButton(headerWidget_)),
    refreshButton_(new QToolButton(headerWidget_)),
    stack_(new QStackedWidget(this)),
    noRepoPage_(new QWidget(stack_)),
    noRepoLabel_(new QLabel(tr("The folder currently open doesn't have a Git repository."), noRepoPage_)),
    initRepoButton_(new QPushButton(tr("Initialize Repository"), noRepoPage_)),
    repoPage_(new QWidget(stack_)),
    commitMessageEdit_(new QPlainTextEdit(repoPage_)),
    commitButton_(new QPushButton(tr("Commit"), repoPage_)),
    splitter_(new QSplitter(Qt::Vertical, repoPage_)),
    changesTree_(new QTreeWidget(splitter_)),
    stagedGroup_(nullptr),
    unstagedGroup_(nullptr),
    graphContainer_(new QWidget(splitter_)),
    graphHeaderLabel_(new QLabel(tr("GRAPH"), graphContainer_)),
    graphTree_(new QTreeWidget(graphContainer_))
{
  setMinimumWidth(210);

  // Header
  headerWidget_->setObjectName(QString::fromUtf8("gitHeader"));
  QHBoxLayout *headerLayout = new QHBoxLayout(headerWidget_);
  headerLayout->setContentsMargins(8, 4, 4, 4);
  headerLayout->setSpacing(3);

  QFont titleFont = titleLabel_->font();
  titleFont.setBold(true);
  titleFont.setPointSize(titleFont.pointSize() > 1 ? titleFont.pointSize() - 1 : titleFont.pointSize());
  titleLabel_->setFont(titleFont);

  branchButton_->setObjectName(QString::fromUtf8("branchButton"));
  branchButton_->setToolTip(tr("Switch, create, merge, or delete branches"));
  branchButton_->setVisible(false);

  stageAllButton_->setText("+");
  stageAllButton_->setToolTip(tr("Stage All Changes"));
  stageAllButton_->setAutoRaise(true);

  pullButton_->setText(QString::fromUtf8("\xE2\x86\x93")); // ↓
  pullButton_->setToolTip(tr("Git Pull"));
  pullButton_->setAutoRaise(true);

  pushButton_->setText(QString::fromUtf8("\xE2\x86\x91")); // ↑
  pushButton_->setToolTip(tr("Git Push"));
  pushButton_->setAutoRaise(true);

  refreshButton_->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
  refreshButton_->setToolTip(tr("Refresh Source Control"));
  refreshButton_->setAutoRaise(true);
  refreshButton_->setIconSize(QSize(14, 14));

  headerLayout->addWidget(titleLabel_, 1);
  headerLayout->addWidget(branchButton_);
  headerLayout->addWidget(stageAllButton_);
  headerLayout->addWidget(pullButton_);
  headerLayout->addWidget(pushButton_);
  headerLayout->addWidget(refreshButton_);

  // No-repo page
  QVBoxLayout *noRepoLayout = new QVBoxLayout(noRepoPage_);
  noRepoLayout->setContentsMargins(16, 20, 16, 16);
  noRepoLayout->setSpacing(10);
  noRepoLabel_->setWordWrap(true);
  noRepoLayout->addWidget(noRepoLabel_);
  noRepoLayout->addWidget(initRepoButton_);
  noRepoLayout->addStretch(1);

  // Repo page: Commit box + Changes tree + Commit Graph
  QVBoxLayout *repoLayout = new QVBoxLayout(repoPage_);
  repoLayout->setContentsMargins(6, 6, 6, 4);
  repoLayout->setSpacing(6);

  commitMessageEdit_->setFixedHeight(56);
  commitMessageEdit_->setPlaceholderText(tr("Message (Ctrl+Enter to commit)"));
  commitMessageEdit_->installEventFilter(this);

  commitButton_->setObjectName(QString::fromUtf8("commitButton"));

  changesTree_->setHeaderHidden(true);
  changesTree_->setIndentation(14);
  changesTree_->setAnimated(true);
  changesTree_->setFrameShape(QFrame::NoFrame);
  changesTree_->setContextMenuPolicy(Qt::CustomContextMenu);

  // Graph section
  QVBoxLayout *graphLayout = new QVBoxLayout(graphContainer_);
  graphLayout->setContentsMargins(0, 4, 0, 0);
  graphLayout->setSpacing(2);

  graphHeaderLabel_->setFont(titleFont);
  graphHeaderLabel_->setContentsMargins(2, 2, 2, 2);

  graphTree_->setHeaderHidden(true);
  graphTree_->setIndentation(8);
  graphTree_->setRootIsDecorated(false);
  graphTree_->setFrameShape(QFrame::NoFrame);
  graphTree_->setUniformRowHeights(true);

  graphLayout->addWidget(graphHeaderLabel_);
  graphLayout->addWidget(graphTree_, 1);

  splitter_->addWidget(changesTree_);
  splitter_->addWidget(graphContainer_);
  splitter_->setStretchFactor(0, 3);
  splitter_->setStretchFactor(1, 2);

  repoLayout->addWidget(commitMessageEdit_);
  repoLayout->addWidget(commitButton_);
  repoLayout->addWidget(splitter_, 1);

  stack_->addWidget(noRepoPage_);
  stack_->addWidget(repoPage_);
  stack_->setCurrentWidget(noRepoPage_);

  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);
  mainLayout->addWidget(headerWidget_);
  mainLayout->addWidget(stack_, 1);

  connect(branchButton_, &QToolButton::clicked, this, &GitPanelWidget::onBranchButtonClicked);
  connect(commitButton_, &QPushButton::clicked, this, &GitPanelWidget::onCommitClicked);
  connect(stageAllButton_, &QToolButton::clicked, this, &GitPanelWidget::onStageAllClicked);
  connect(pullButton_, &QToolButton::clicked, this, &GitPanelWidget::onPullClicked);
  connect(pushButton_, &QToolButton::clicked, this, &GitPanelWidget::onPushClicked);
  connect(refreshButton_, &QToolButton::clicked, this, &GitPanelWidget::refresh);
  connect(initRepoButton_, &QPushButton::clicked, this, &GitPanelWidget::onInitRepoClicked);
  connect(changesTree_, &QTreeWidget::itemDoubleClicked, this, &GitPanelWidget::onChangeItemDoubleClicked);
  connect(changesTree_, &QTreeWidget::customContextMenuRequested, this, &GitPanelWidget::onChangesContextMenu);
  connect(graphTree_, &QTreeWidget::itemClicked, this, &GitPanelWidget::onCommitItemClicked);

  toggleDarkMode(false);
}

GitPanelWidget::~GitPanelWidget() {
}

void GitPanelWidget::setRootPath(const QString &path) {
  rootPath_ = path;
  if (isVisible()) {
    refresh();
  }
}

void GitPanelWidget::toggleDarkMode(bool darkMode) {
  darkMode_ = darkMode;
  if (darkMode) {
    setStyleSheet(
      "GitPanelWidget { background-color: #21252B; color: #CCCCCC; }"
      "#gitHeader { background-color: #21252B; border-bottom: 1px solid #181A1F; }"
      "#gitHeader QLabel { color: #BBBBBB; }"
      "#branchButton { background-color: #2C5282; color: #FFFFFF; border: none; padding: 2px 7px; border-radius: 3px; font-size: 11px; }"
      "#branchButton:hover { background-color: #35639E; }"
      "QLabel { color: #BBBBBB; }"
      "QPlainTextEdit { background-color: #1D1F23; color: #E0E0E0; border: 1px solid #3A3F4B; border-radius: 2px; padding: 3px; }"
      "QPlainTextEdit:focus { border: 1px solid #007ACC; }"
      "QPushButton { background-color: #0E639C; color: #FFFFFF; border: none; padding: 5px 10px; border-radius: 2px; font-weight: bold; }"
      "QPushButton:hover { background-color: #1177BB; }"
      "QPushButton:disabled { background-color: #3A3F4B; color: #888888; }"
      "QToolButton { color: #CCCCCC; background: transparent; border: none; padding: 2px 5px; border-radius: 3px; }"
      "QToolButton:hover { background-color: #2C313A; }"
      "QTreeWidget { background-color: #21252B; color: #CCCCCC; border: none; outline: 0; }"
      "QTreeWidget::item { padding: 2px 0px; }"
      "QTreeWidget::item:hover { background-color: #2C313A; }"
      "QTreeWidget::item:selected { background-color: #324054; color: #FFFFFF; }"
    );
  } else {
    setStyleSheet(
      "GitPanelWidget { background-color: #F3F3F3; color: #333333; }"
      "#gitHeader { background-color: #F3F3F3; border-bottom: 1px solid #E0E0E0; }"
      "#gitHeader QLabel { color: #444444; }"
      "#branchButton { background-color: #007ACC; color: #FFFFFF; border: none; padding: 2px 7px; border-radius: 3px; font-size: 11px; }"
      "#branchButton:hover { background-color: #0062A3; }"
      "QLabel { color: #444444; }"
      "QPlainTextEdit { background-color: #FFFFFF; color: #222222; border: 1px solid #CCCCCC; border-radius: 2px; padding: 3px; }"
      "QPlainTextEdit:focus { border: 1px solid #007ACC; }"
      "QPushButton { background-color: #007ACC; color: #FFFFFF; border: none; padding: 5px 10px; border-radius: 2px; font-weight: bold; }"
      "QPushButton:hover { background-color: #0062A3; }"
      "QPushButton:disabled { background-color: #CCCCCC; color: #777777; }"
      "QToolButton { color: #333333; background: transparent; border: none; padding: 2px 5px; border-radius: 3px; }"
      "QToolButton:hover { background-color: #E0E0E0; }"
      "QTreeWidget { background-color: #F3F3F3; color: #333333; border: none; outline: 0; }"
      "QTreeWidget::item { padding: 2px 0px; }"
      "QTreeWidget::item:hover { background-color: #E8E8E8; }"
      "QTreeWidget::item:selected { background-color: #CCE8FF; color: #000000; }"
    );
  }
}

bool GitPanelWidget::eventFilter(QObject *watched, QEvent *event) {
  if (watched == commitMessageEdit_ && event->type() == QEvent::KeyPress) {
    QKeyEvent *ke = static_cast<QKeyEvent *>(event);
    if ((ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) &&
        (ke->modifiers() & Qt::ControlModifier)) {
      onCommitClicked();
      return true;
    }
  }
  return QWidget::eventFilter(watched, event);
}

void GitPanelWidget::setBusy(bool busy) {
  actionInFlight_ = busy;
  commitButton_->setEnabled(!busy);
  stageAllButton_->setEnabled(!busy);
  pullButton_->setEnabled(!busy);
  pushButton_->setEnabled(!busy);
  branchButton_->setEnabled(!busy);
}

void GitPanelWidget::runGitAsync(
    const QStringList &args,
    std::function<void(bool ok, const QString &stdOut, const QString &stdErr)> callback) {
  if (rootPath_.isEmpty()) {
    if (callback) callback(false, QString(), tr("No folder opened."));
    return;
  }

  QProcess *proc = new QProcess(this);
  proc->setWorkingDirectory(rootPath_);

  connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
          this, [proc, callback](int exitCode, QProcess::ExitStatus status) {
    QString out = QString::fromUtf8(proc->readAllStandardOutput());
    QString err = QString::fromUtf8(proc->readAllStandardError());
    bool ok = (status == QProcess::NormalExit && exitCode == 0);
    proc->deleteLater();
    if (callback) {
      callback(ok, out, err);
    }
  });

  connect(proc, &QProcess::errorOccurred,
          this, [proc, callback](QProcess::ProcessError error) {
    if (error == QProcess::FailedToStart) {
      QString err = tr("Git is not installed or not in PATH.");
      proc->deleteLater();
      if (callback) {
        callback(false, QString(), err);
      }
    }
  });

  proc->start("git", args, QIODevice::ReadOnly);
}

void GitPanelWidget::refresh() {
  if (rootPath_.isEmpty()) {
    noRepoLabel_->setText(tr("Open a project folder to use Source Control."));
    initRepoButton_->setVisible(false);
    branchButton_->setVisible(false);
    stageAllButton_->setVisible(false);
    pullButton_->setVisible(false);
    pushButton_->setVisible(false);
    stack_->setCurrentWidget(noRepoPage_);
    return;
  }

  if (refreshInFlight_) {
    return;
  }
  refreshInFlight_ = true;

  runGitAsync(QStringList() << "rev-parse" << "--is-inside-work-tree",
              [this](bool ok, const QString &out, const QString &) {
    if (!ok || out.trimmed() != "true") {
      refreshInFlight_ = false;
      noRepoLabel_->setText(tr("The folder currently open doesn't have a Git repository."));
      initRepoButton_->setVisible(true);
      branchButton_->setVisible(false);
      stageAllButton_->setVisible(false);
      pullButton_->setVisible(false);
      pushButton_->setVisible(false);
      stack_->setCurrentWidget(noRepoPage_);
      return;
    }

    runGitAsync(QStringList() << "rev-parse" << "--abbrev-ref" << "HEAD",
                [this](bool bOk, const QString &bOut, const QString &) {
      currentBranch_ = bOk ? bOut.trimmed() : QString("main");
      branchButton_->setText(currentBranch_ + QString::fromUtf8(" \xE2\x96\xBE")); // ▾
      branchButton_->setVisible(true);
      stageAllButton_->setVisible(true);
      pullButton_->setVisible(true);
      pushButton_->setVisible(true);
      commitMessageEdit_->setPlaceholderText(
        tr("Message (Ctrl+Enter to commit on \"%1\")").arg(currentBranch_));

      stack_->setCurrentWidget(repoPage_);
      loadChangesAsync();
      loadGraphAsync();
      refreshInFlight_ = false;
    });
  });
}

void GitPanelWidget::loadChangesAsync() {
  runGitAsync(QStringList() << "status" << "--porcelain",
              [this](bool ok, const QString &out, const QString &) {
    changesTree_->clear();
    stagedGroup_ = new QTreeWidgetItem(changesTree_);
    unstagedGroup_ = new QTreeWidgetItem(changesTree_);

    QFont boldFont = stagedGroup_->font(0);
    boldFont.setBold(true);
    stagedGroup_->setFont(0, boldFont);
    unstagedGroup_->setFont(0, boldFont);

    int stagedCount = 0;
    int unstagedCount = 0;

    if (ok) {
      QStringList lines = out.split('\n', Qt::SkipEmptyParts);
      for (const QString &line : lines) {
        if (line.length() < 4) continue;
        QChar x = line[0];
        QChar y = line[1];
        QString relPath = line.mid(3).trimmed();
        if (relPath.startsWith('"') && relPath.endsWith('"')) {
          relPath = relPath.mid(1, relPath.length() - 2);
        }

        auto addChangeItem = [&](QTreeWidgetItem *parent, const QString &badge, bool isStaged) {
          QFileInfo fi(relPath);
          QString label = QString("[%1] %2").arg(badge, fi.fileName());
          if (!fi.path().isEmpty() && fi.path() != ".") {
            label += QString("  (%1)").arg(fi.path());
          }
          QTreeWidgetItem *item = new QTreeWidgetItem(parent);
          item->setText(0, label);
          item->setData(0, Qt::UserRole, relPath);
          item->setData(0, Qt::UserRole + 1, isStaged);
          item->setToolTip(0, relPath);

          if (badge == "M") {
            item->setForeground(0, QBrush(darkMode_ ? QColor(0xE2C08D) : QColor(0xB07D00)));
          } else if (badge == "A" || badge == "U") {
            item->setForeground(0, QBrush(darkMode_ ? QColor(0x73C991) : QColor(0x22863A)));
          } else if (badge == "D") {
            item->setForeground(0, QBrush(darkMode_ ? QColor(0xF14C4C) : QColor(0xCB2431)));
          }
        };

        if (x == '?' && y == '?') {
          addChangeItem(unstagedGroup_, "U", false);
          ++unstagedCount;
        } else {
          if (x != ' ' && x != '?') {
            addChangeItem(stagedGroup_, QString(x), true);
            ++stagedCount;
          }
          if (y != ' ' && y != '?') {
            addChangeItem(unstagedGroup_, QString(y), false);
            ++unstagedCount;
          }
        }
      }
    }

    stagedGroup_->setText(0, tr("Staged Changes (%1)").arg(stagedCount));
    unstagedGroup_->setText(0, tr("Changes (%1)").arg(unstagedCount));
    stagedGroup_->setHidden(stagedCount == 0);
    stagedGroup_->setExpanded(true);
    unstagedGroup_->setExpanded(true);
  });
}

void GitPanelWidget::loadGraphAsync() {
  runGitAsync(QStringList() << "log" << "--format=%h%x1f%d%x1f%s%x1f%an%x1f%ar" << "-n" << "30",
              [this](bool ok, const QString &out, const QString &) {
    graphTree_->clear();
    if (!ok) {
      return;
    }

    QStringList lines = out.split('\n', Qt::SkipEmptyParts);
    for (int i = 0; i < lines.size(); ++i) {
      QStringList cols = lines[i].split(QChar(0x1f));
      if (cols.size() < 5) continue;
      QString hash = cols[0];
      QString refs = cols[1].trimmed();
      QString subject = cols[2];
      QString author = cols[3];
      QString relTime = cols[4];

      QString dot = (i == 0) ? QString::fromUtf8("\xE2\x97\x89 ") : QString::fromUtf8("\xE2\x97\x8F ");
      QString text = dot + subject;
      if (!refs.isEmpty()) {
        text += " " + refs;
      }

      QTreeWidgetItem *item = new QTreeWidgetItem(graphTree_);
      item->setText(0, text);
      item->setData(0, Qt::UserRole, hash);
      item->setToolTip(0, QString("%1 %2\n%3 - %4").arg(hash, subject, author, relTime));
      if (i == 0) {
        QFont f = item->font(0);
        f.setBold(true);
        item->setFont(0, f);
        item->setForeground(0, QBrush(darkMode_ ? QColor(0x61AFEF) : QColor(0x005FB8)));
      }
    }
  });
}

void GitPanelWidget::onBranchButtonClicked() {
  if (actionInFlight_) return;

  runGitAsync(QStringList() << "branch" << "--format=%(refname:short)",
              [this](bool ok, const QString &out, const QString &err) {
    if (!ok) {
      emit statusMessageRequested(err);
      return;
    }

    QStringList branches = out.split('\n', Qt::SkipEmptyParts);
    QMenu menu(this);

    QAction *createAct = menu.addAction(tr("+ Create New Branch..."));
    menu.addSeparator();

    QHash<QAction *, QString> switchActions;
    for (const QString &b : branches) {
      QString clean = b.trimmed();
      if (clean.isEmpty()) continue;
      QString label = (clean == currentBranch_)
        ? QString::fromUtf8("\xE2\x9C\x93 ") + clean
        : "   " + clean;
      QAction *act = menu.addAction(label);
      if (clean == currentBranch_) {
        act->setEnabled(false);
      } else {
        switchActions.insert(act, clean);
      }
    }

    QHash<QAction *, QString> mergeActions;
    QHash<QAction *, QString> deleteActions;
    if (branches.size() > 1) {
      menu.addSeparator();
      QMenu *mergeMenu = menu.addMenu(tr("Merge into \"%1\"").arg(currentBranch_));
      QMenu *deleteMenu = menu.addMenu(tr("Delete Branch"));
      for (const QString &b : branches) {
        QString clean = b.trimmed();
        if (clean.isEmpty() || clean == currentBranch_) continue;
        mergeActions.insert(mergeMenu->addAction(clean), clean);
        deleteActions.insert(deleteMenu->addAction(clean), clean);
      }
    }

    QAction *chosen = menu.exec(branchButton_->mapToGlobal(QPoint(0, branchButton_->height())));
    if (!chosen) return;

    if (chosen == createAct) {
      createNewBranch();
    } else if (switchActions.contains(chosen)) {
      checkoutBranch(switchActions.value(chosen));
    } else if (mergeActions.contains(chosen)) {
      mergeBranch(mergeActions.value(chosen));
    } else if (deleteActions.contains(chosen)) {
      deleteBranch(deleteActions.value(chosen));
    }
  });
}

void GitPanelWidget::createNewBranch() {
  bool ok = false;
  QString name = QInputDialog::getText(
    this,
    tr("Create Branch"),
    tr("New branch name:"),
    QLineEdit::Normal,
    QString(),
    &ok).trimmed();

  if (!ok || name.isEmpty()) return;

  setBusy(true);
  emit statusMessageRequested(tr("Creating branch %1...").arg(name));
  runGitAsync(QStringList() << "checkout" << "-b" << name,
              [this, name](bool success, const QString &out, const QString &err) {
    setBusy(false);
    if (success) {
      emit statusMessageRequested(tr("Switched to new branch \"%1\".").arg(name));
      refresh();
    } else {
      QMessageBox::warning(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
    }
  });
}

void GitPanelWidget::checkoutBranch(const QString &branchName) {
  setBusy(true);
  emit statusMessageRequested(tr("Switching to branch %1...").arg(branchName));
  runGitAsync(QStringList() << "checkout" << branchName,
              [this, branchName](bool success, const QString &out, const QString &err) {
    setBusy(false);
    if (success) {
      emit statusMessageRequested(tr("Switched to branch \"%1\".").arg(branchName));
      refresh();
    } else {
      QMessageBox::warning(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
    }
  });
}

void GitPanelWidget::mergeBranch(const QString &branchName) {
  setBusy(true);
  emit statusMessageRequested(tr("Merging %1 into %2...").arg(branchName, currentBranch_));
  runGitAsync(QStringList() << "merge" << branchName,
              [this, branchName](bool success, const QString &out, const QString &err) {
    setBusy(false);
    if (success) {
      emit statusMessageRequested(tr("Merged \"%1\" into \"%2\".").arg(branchName, currentBranch_));
      refresh();
    } else {
      QMessageBox::warning(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
      refresh();
    }
  });
}

void GitPanelWidget::deleteBranch(const QString &branchName) {
  int res = QMessageBox::question(
    this,
    QCoreApplication::applicationName(),
    tr("Delete local branch \"%1\"?").arg(branchName),
    QMessageBox::Yes | QMessageBox::No,
    QMessageBox::No);
  if (res != QMessageBox::Yes) return;

  setBusy(true);
  runGitAsync(QStringList() << "branch" << "-d" << branchName,
              [this, branchName](bool success, const QString &out, const QString &err) {
    setBusy(false);
    if (success) {
      emit statusMessageRequested(tr("Deleted branch \"%1\".").arg(branchName));
      refresh();
    } else {
      QMessageBox::warning(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
    }
  });
}

void GitPanelWidget::onCommitClicked() {
  if (actionInFlight_) return;

  QString msg = commitMessageEdit_->toPlainText().trimmed();
  if (msg.isEmpty()) {
    emit statusMessageRequested(tr("Enter a commit message first."));
    commitMessageEdit_->setFocus();
    return;
  }

  auto doCommit = [this, msg]() {
    setBusy(true);
    emit statusMessageRequested(tr("Committing on %1...").arg(currentBranch_));
    runGitAsync(QStringList() << "commit" << "-m" << msg,
                [this](bool ok, const QString &out, const QString &err) {
      setBusy(false);
      if (ok) {
        commitMessageEdit_->clear();
        emit statusMessageRequested(tr("Committed successfully on %1.").arg(currentBranch_));
        refresh();
      } else {
        QMessageBox::critical(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
      }
    });
  };

  if (stagedGroup_ && stagedGroup_->childCount() == 0) {
    if (!unstagedGroup_ || unstagedGroup_->childCount() == 0) {
      emit statusMessageRequested(tr("There are no changes to commit."));
      return;
    }
    int res = QMessageBox::question(
      this,
      QCoreApplication::applicationName(),
      tr("There are no staged changes to commit.\nWould you like to stage all your changes and commit them directly?"),
      QMessageBox::Yes | QMessageBox::No,
      QMessageBox::Yes);
    if (res != QMessageBox::Yes) {
      return;
    }
    setBusy(true);
    emit statusMessageRequested(tr("Staging all changes..."));
    runGitAsync(QStringList() << "add" << "-A",
                [this, doCommit](bool ok, const QString &out, const QString &err) {
      if (!ok) {
        setBusy(false);
        QMessageBox::critical(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
        return;
      }
      doCommit();
    });
    return;
  }

  doCommit();
}

void GitPanelWidget::onStageAllClicked() {
  if (actionInFlight_) return;
  setBusy(true);
  emit statusMessageRequested(tr("Staging all changes..."));
  runGitAsync(QStringList() << "add" << "-A",
              [this](bool ok, const QString &, const QString &err) {
    setBusy(false);
    if (ok) {
      emit statusMessageRequested(tr("Staged all changes."));
      refresh();
    } else {
      emit statusMessageRequested(err);
    }
  });
}

void GitPanelWidget::onPullClicked() {
  if (actionInFlight_) return;
  setBusy(true);
  emit statusMessageRequested(tr("Pulling from remote..."));
  runGitAsync(QStringList() << "pull",
              [this](bool ok, const QString &out, const QString &err) {
    setBusy(false);
    if (ok) {
      emit statusMessageRequested(tr("Git pull completed."));
      refresh();
    } else {
      QMessageBox::warning(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
    }
  });
}

void GitPanelWidget::onPushClicked() {
  if (actionInFlight_) return;
  setBusy(true);
  emit statusMessageRequested(tr("Pushing to remote..."));
  runGitAsync(QStringList() << "push",
              [this](bool ok, const QString &out, const QString &err) {
    setBusy(false);
    if (ok) {
      emit statusMessageRequested(tr("Git push completed."));
      refresh();
    } else {
      QMessageBox::warning(this, QCoreApplication::applicationName(), err.isEmpty() ? out : err);
    }
  });
}

void GitPanelWidget::onInitRepoClicked() {
  if (actionInFlight_) return;
  setBusy(true);
  runGitAsync(QStringList() << "init",
              [this](bool ok, const QString &, const QString &err) {
    setBusy(false);
    if (ok) {
      emit statusMessageRequested(tr("Initialized Git repository."));
      refresh();
    } else {
      QMessageBox::critical(this, QCoreApplication::applicationName(), err);
    }
  });
}

void GitPanelWidget::onChangeItemDoubleClicked(QTreeWidgetItem *item, int) {
  if (!item || item == stagedGroup_ || item == unstagedGroup_) return;
  QString relPath = item->data(0, Qt::UserRole).toString();
  if (!relPath.isEmpty()) {
    QString fullPath = QDir(rootPath_).filePath(relPath);
    if (QFileInfo::exists(fullPath)) {
      emit fileOpened(fullPath);
    }
  }
}

void GitPanelWidget::onChangesContextMenu(const QPoint &pos) {
  if (actionInFlight_) return;
  QTreeWidgetItem *item = changesTree_->itemAt(pos);
  if (!item || item == stagedGroup_ || item == unstagedGroup_) {
    return;
  }
  QString relPath = item->data(0, Qt::UserRole).toString();
  bool isStaged = item->data(0, Qt::UserRole + 1).toBool();

  QMenu menu(this);
  QAction *openAct = menu.addAction(tr("Open File"));
  QAction *diffAct = menu.addAction(tr("View Diff"));
  menu.addSeparator();
  QAction *stageAct = isStaged ? nullptr : menu.addAction(tr("Stage Changes"));
  QAction *unstageAct = isStaged ? menu.addAction(tr("Unstage Changes")) : nullptr;
  QAction *discardAct = isStaged ? nullptr : menu.addAction(tr("Discard Changes"));

  QAction *chosen = menu.exec(changesTree_->viewport()->mapToGlobal(pos));
  if (!chosen) return;

  if (chosen == openAct) {
    QString fullPath = QDir(rootPath_).filePath(relPath);
    if (QFileInfo::exists(fullPath)) emit fileOpened(fullPath);
  } else if (chosen == diffAct) {
    showDiffAsync(relPath, isStaged);
  } else if (chosen == stageAct) {
    runGitAsync(QStringList() << "add" << "--" << relPath,
                [this](bool ok, const QString &, const QString &err) {
      if (ok) refresh();
      else emit statusMessageRequested(err);
    });
  } else if (chosen == unstageAct) {
    runGitAsync(QStringList() << "reset" << "HEAD" << "--" << relPath,
                [this](bool ok, const QString &, const QString &err) {
      if (ok) refresh();
      else emit statusMessageRequested(err);
    });
  } else if (chosen == discardAct) {
    int res = QMessageBox::question(
      this,
      QCoreApplication::applicationName(),
      tr("Discard all unstaged changes in \"%1\"?").arg(relPath),
      QMessageBox::Yes | QMessageBox::No,
      QMessageBox::No);
    if (res == QMessageBox::Yes) {
      runGitAsync(QStringList() << "checkout" << "--" << relPath,
                  [this](bool ok, const QString &, const QString &err) {
        if (ok) refresh();
        else emit statusMessageRequested(err);
      });
    }
  }
}

void GitPanelWidget::showDiffAsync(const QString &relPath, bool staged) {
  QStringList args;
  args << "diff";
  if (staged) args << "--cached";
  args << "--" << relPath;

  runGitAsync(args, [this, relPath](bool, const QString &out, const QString &) {
    QString diffText = out.isEmpty()
      ? tr("(No diff available — file may be untracked or binary)")
      : out;

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Git Diff - %1").arg(relPath));
    dlg.resize(720, 480);
    QVBoxLayout *layout = new QVBoxLayout(&dlg);
    QPlainTextEdit *viewer = new QPlainTextEdit(&dlg);
    viewer->setReadOnly(true);
    viewer->setPlainText(diffText);
    QFont mono("Courier New", 9);
    mono.setStyleHint(QFont::Monospace);
    viewer->setFont(mono);
    layout->addWidget(viewer);
    dlg.exec();
  });
}

void GitPanelWidget::onCommitItemClicked(QTreeWidgetItem *item, int) {
  if (!item) return;
  QString hash = item->data(0, Qt::UserRole).toString();
  if (!hash.isEmpty()) {
    emit statusMessageRequested(item->toolTip(0).replace('\n', " | "));
  }
}
