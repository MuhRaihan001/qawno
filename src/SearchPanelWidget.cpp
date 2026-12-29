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

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QRegularExpression>
#include <QSet>
#include <QStyle>
#include <QTextStream>
#include <QVBoxLayout>

#include "SearchPanelWidget.h"

SearchPanelWidget::SearchPanelWidget(QWidget *parent)
  : QWidget(parent),
    headerWidget_(new QWidget(this)),
    titleLabel_(new QLabel(tr("SEARCH"), headerWidget_)),
    refreshButton_(new QToolButton(headerWidget_)),
    collapseButton_(new QToolButton(headerWidget_)),
    clearButton_(new QToolButton(headerWidget_)),
    searchInput_(new QLineEdit(this)),
    caseButton_(new QToolButton(this)),
    wordButton_(new QToolButton(this)),
    regexButton_(new QToolButton(this)),
    summaryLabel_(new QLabel(this)),
    resultsTree_(new QTreeWidget(this)),
    debounceTimer_(new QTimer(this))
{
  setMinimumWidth(180);

  headerWidget_->setObjectName(QString::fromUtf8("searchHeader"));
  QHBoxLayout *headerLayout = new QHBoxLayout(headerWidget_);
  headerLayout->setContentsMargins(8, 4, 4, 4);
  headerLayout->setSpacing(2);

  QFont titleFont = titleLabel_->font();
  titleFont.setBold(true);
  titleFont.setPointSize(titleFont.pointSize() > 1 ? titleFont.pointSize() - 1 : titleFont.pointSize());
  titleLabel_->setFont(titleFont);

  refreshButton_->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
  refreshButton_->setToolTip(tr("Refresh Search"));
  refreshButton_->setAutoRaise(true);
  refreshButton_->setIconSize(QSize(14, 14));

  collapseButton_->setIcon(style()->standardIcon(QStyle::SP_TitleBarShadeButton));
  collapseButton_->setToolTip(tr("Collapse All Results"));
  collapseButton_->setAutoRaise(true);
  collapseButton_->setIconSize(QSize(14, 14));

  clearButton_->setIcon(style()->standardIcon(QStyle::SP_TitleBarCloseButton));
  clearButton_->setToolTip(tr("Clear Search"));
  clearButton_->setAutoRaise(true);
  clearButton_->setIconSize(QSize(14, 14));

  headerLayout->addWidget(titleLabel_, 1);
  headerLayout->addWidget(refreshButton_);
  headerLayout->addWidget(collapseButton_);
  headerLayout->addWidget(clearButton_);

  // Search input + option buttons (Aa, ab, .*)
  QWidget *inputRow = new QWidget(this);
  QHBoxLayout *inputLayout = new QHBoxLayout(inputRow);
  inputLayout->setContentsMargins(6, 6, 6, 4);
  inputLayout->setSpacing(2);

  searchInput_->setPlaceholderText(tr("Search in project..."));
  searchInput_->setClearButtonEnabled(true);

  caseButton_->setText("Aa");
  caseButton_->setToolTip(tr("Match Case"));
  caseButton_->setCheckable(true);
  caseButton_->setAutoRaise(true);

  wordButton_->setText("ab");
  wordButton_->setToolTip(tr("Match Whole Word"));
  wordButton_->setCheckable(true);
  wordButton_->setAutoRaise(true);

  regexButton_->setText(".*");
  regexButton_->setToolTip(tr("Use Regular Expression"));
  regexButton_->setCheckable(true);
  regexButton_->setAutoRaise(true);

  inputLayout->addWidget(searchInput_, 1);
  inputLayout->addWidget(caseButton_);
  inputLayout->addWidget(wordButton_);
  inputLayout->addWidget(regexButton_);

  summaryLabel_->setContentsMargins(8, 2, 8, 4);
  summaryLabel_->setText(tr("Open a folder and type to search."));

  resultsTree_->setHeaderHidden(true);
  resultsTree_->setIndentation(14);
  resultsTree_->setAnimated(true);
  resultsTree_->setFrameShape(QFrame::NoFrame);
  resultsTree_->setUniformRowHeights(true);

  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);
  mainLayout->addWidget(headerWidget_);
  mainLayout->addWidget(inputRow);
  mainLayout->addWidget(summaryLabel_);
  mainLayout->addWidget(resultsTree_, 1);

  debounceTimer_->setSingleShot(true);
  debounceTimer_->setInterval(220);

  connect(debounceTimer_, &QTimer::timeout, this, &SearchPanelWidget::runSearch);
  connect(searchInput_, &QLineEdit::textChanged, this, &SearchPanelWidget::onSearchTextChanged);
  connect(searchInput_, &QLineEdit::returnPressed, this, &SearchPanelWidget::runSearch);
  connect(caseButton_, &QToolButton::toggled, this, &SearchPanelWidget::runSearch);
  connect(wordButton_, &QToolButton::toggled, this, &SearchPanelWidget::runSearch);
  connect(regexButton_, &QToolButton::toggled, this, &SearchPanelWidget::runSearch);
  connect(refreshButton_, &QToolButton::clicked, this, &SearchPanelWidget::runSearch);
  connect(collapseButton_, &QToolButton::clicked, resultsTree_, &QTreeWidget::collapseAll);
  connect(clearButton_, &QToolButton::clicked, this, &SearchPanelWidget::clearSearch);
  connect(resultsTree_, &QTreeWidget::itemClicked, this, &SearchPanelWidget::onItemClicked);
  connect(resultsTree_, &QTreeWidget::itemDoubleClicked, this, &SearchPanelWidget::onItemDoubleClicked);

  toggleDarkMode(false);
}

SearchPanelWidget::~SearchPanelWidget() {
}

void SearchPanelWidget::setRootPath(const QString &path) {
  rootPath_ = path;
  if (!searchInput_->text().isEmpty()) {
    runSearch();
  } else if (rootPath_.isEmpty()) {
    summaryLabel_->setText(tr("Open a folder to search across files."));
  } else {
    summaryLabel_->setText(tr("Type to search in %1").arg(QFileInfo(rootPath_).fileName()));
  }
}

void SearchPanelWidget::focusSearchInput(const QString &initialQuery) {
  if (!initialQuery.isEmpty()) {
    searchInput_->setText(initialQuery);
  }
  searchInput_->setFocus(Qt::OtherFocusReason);
  searchInput_->selectAll();
}

void SearchPanelWidget::toggleDarkMode(bool darkMode) {
  darkMode_ = darkMode;
  if (darkMode) {
    setStyleSheet(
      "SearchPanelWidget { background-color: #21252B; color: #CCCCCC; }"
      "#searchHeader { background-color: #21252B; border-bottom: 1px solid #181A1F; }"
      "#searchHeader QLabel { color: #BBBBBB; }"
      "QLabel { color: #9DA5B4; }"
      "QLineEdit { background-color: #1D1F23; color: #E0E0E0; border: 1px solid #3A3F4B; padding: 3px 6px; border-radius: 2px; }"
      "QLineEdit:focus { border: 1px solid #007ACC; }"
      "QToolButton { color: #CCCCCC; background: transparent; border: 1px solid transparent; padding: 2px 4px; border-radius: 3px; }"
      "QToolButton:hover { background-color: #2C313A; }"
      "QToolButton:checked { background-color: #2C5282; color: #FFFFFF; border: 1px solid #3B82F6; }"
      "QTreeWidget { background-color: #21252B; color: #CCCCCC; border: none; outline: 0; }"
      "QTreeWidget::item { padding: 2px 0px; }"
      "QTreeWidget::item:hover { background-color: #2C313A; }"
      "QTreeWidget::item:selected { background-color: #324054; color: #FFFFFF; }"
    );
  } else {
    setStyleSheet(
      "SearchPanelWidget { background-color: #F3F3F3; color: #333333; }"
      "#searchHeader { background-color: #F3F3F3; border-bottom: 1px solid #E0E0E0; }"
      "#searchHeader QLabel { color: #444444; }"
      "QLabel { color: #555555; }"
      "QLineEdit { background-color: #FFFFFF; color: #222222; border: 1px solid #CCCCCC; padding: 3px 6px; border-radius: 2px; }"
      "QLineEdit:focus { border: 1px solid #007ACC; }"
      "QToolButton { color: #333333; background: transparent; border: 1px solid transparent; padding: 2px 4px; border-radius: 3px; }"
      "QToolButton:hover { background-color: #E0E0E0; }"
      "QToolButton:checked { background-color: #CCE8FF; color: #000000; border: 1px solid #007ACC; }"
      "QTreeWidget { background-color: #F3F3F3; color: #333333; border: none; outline: 0; }"
      "QTreeWidget::item { padding: 2px 0px; }"
      "QTreeWidget::item:hover { background-color: #E8E8E8; }"
      "QTreeWidget::item:selected { background-color: #CCE8FF; color: #000000; }"
    );
  }
}

void SearchPanelWidget::clearSearch() {
  searchInput_->clear();
  resultsTree_->clear();
  summaryLabel_->setText(rootPath_.isEmpty()
    ? tr("Open a folder to search across files.")
    : tr("Type to search in %1").arg(QFileInfo(rootPath_).fileName()));
}

void SearchPanelWidget::onSearchTextChanged() {
  debounceTimer_->start();
}

bool SearchPanelWidget::isSearchableFile(const QString &filePath) const {
  static const QSet<QString> skipExts = {
    "amx", "exe", "dll", "so", "dylib", "pdb", "obj", "o", "lib", "a",
    "png", "jpg", "jpeg", "gif", "ico", "bmp", "webp", "tga",
    "zip", "rar", "7z", "tar", "gz", "bz2", "xz", "pch",
    "pdf", "mp3", "wav", "ogg", "mp4", "avi", "mkv",
    "ttf", "otf", "woff", "woff2", "db", "sqlite", "sqlite3",
    "txd", "dff", "col", "img"
  };
  QFileInfo fi(filePath);
  if (fi.size() > 2 * 1024 * 1024) {
    return false;
  }
  return !skipExts.contains(fi.suffix().toLower());
}

void SearchPanelWidget::runSearch() {
  resultsTree_->clear();

  QString query = searchInput_->text();
  if (rootPath_.isEmpty()) {
    summaryLabel_->setText(tr("Open a folder first to search."));
    return;
  }
  if (query.isEmpty()) {
    summaryLabel_->setText(tr("Type to search in %1").arg(QFileInfo(rootPath_).fileName()));
    return;
  }

  QString pattern = regexButton_->isChecked() ? query : QRegularExpression::escape(query);
  if (wordButton_->isChecked()) {
    pattern = "\\b" + pattern + "\\b";
  }
  QRegularExpression::PatternOptions opts = caseButton_->isChecked()
    ? QRegularExpression::NoPatternOption
    : QRegularExpression::CaseInsensitiveOption;
  QRegularExpression re(pattern, opts);
  if (!re.isValid()) {
    summaryLabel_->setText(tr("Invalid regex: %1").arg(re.errorString()));
    return;
  }

  static const QSet<QString> skipDirs = {
    ".git", ".pawn-cache", "build", "node_modules", ".vs", ".vscode"
  };

  QDir rootDir(rootPath_);
  int totalMatches = 0;
  int totalFiles = 0;
  const int maxMatches = 1000;

  QStringList dirQueue;
  dirQueue.append(rootPath_);

  while (!dirQueue.isEmpty() && totalMatches < maxMatches) {
    QString currentDirPath = dirQueue.takeFirst();
    QDir dir(currentDirPath);
    QFileInfoList entries = dir.entryInfoList(
      QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
      QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo &fi : entries) {
      if (totalMatches >= maxMatches) break;

      if (fi.isDir()) {
        if (!skipDirs.contains(fi.fileName().toLower())) {
          dirQueue.append(fi.absoluteFilePath());
        }
        continue;
      }

      if (!isSearchableFile(fi.absoluteFilePath())) {
        continue;
      }

      QFile file(fi.absoluteFilePath());
      if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        continue;
      }

      QTreeWidgetItem *fileItem = nullptr;
      int fileMatches = 0;
      int lineNum = 0;
      QTextStream in(&file);

      while (!in.atEnd() && totalMatches < maxMatches) {
        QString line = in.readLine();
        ++lineNum;
        if (re.match(line).hasMatch()) {
          if (!fileItem) {
            fileItem = new QTreeWidgetItem(resultsTree_);
            fileItem->setData(0, Qt::UserRole, fi.absoluteFilePath());
            fileItem->setData(0, Qt::UserRole + 1, 0);
            fileItem->setToolTip(0, rootDir.relativeFilePath(fi.absoluteFilePath()));
            QFont f = fileItem->font(0);
            f.setBold(true);
            fileItem->setFont(0, f);
            ++totalFiles;
          }

          QString snippet = line.trimmed();
          if (snippet.length() > 120) {
            snippet = snippet.left(120) + "...";
          }
          QTreeWidgetItem *matchItem = new QTreeWidgetItem(fileItem);
          matchItem->setText(0, QString("%1: %2").arg(lineNum).arg(snippet));
          matchItem->setData(0, Qt::UserRole, fi.absoluteFilePath());
          matchItem->setData(0, Qt::UserRole + 1, lineNum);
          matchItem->setToolTip(0, QString("%1:%2\n%3").arg(fi.fileName()).arg(lineNum).arg(line.trimmed()));

          ++fileMatches;
          ++totalMatches;
        }
      }
      file.close();

      if (fileItem) {
        QString rel = rootDir.relativeFilePath(fi.absoluteFilePath());
        fileItem->setText(0, QString("%1 (%2)").arg(rel).arg(fileMatches));
        fileItem->setExpanded(totalFiles <= 12);
      }
    }
  }

  if (totalMatches >= maxMatches) {
    summaryLabel_->setText(tr("%1+ results in %2 files (limit reached)").arg(totalMatches).arg(totalFiles));
  } else {
    summaryLabel_->setText(tr("%1 results in %2 files").arg(totalMatches).arg(totalFiles));
  }
}

void SearchPanelWidget::onItemClicked(QTreeWidgetItem *item, int) {
  if (!item) return;
  int line = item->data(0, Qt::UserRole + 1).toInt();
  if (line > 0) {
    QString filePath = item->data(0, Qt::UserRole).toString();
    if (!filePath.isEmpty()) {
      emit resultActivated(filePath, line);
    }
  }
}

void SearchPanelWidget::onItemDoubleClicked(QTreeWidgetItem *item, int) {
  if (!item) return;
  QString filePath = item->data(0, Qt::UserRole).toString();
  int line = item->data(0, Qt::UserRole + 1).toInt();
  if (!filePath.isEmpty() && line > 0) {
    emit resultActivated(filePath, line);
  }
}
