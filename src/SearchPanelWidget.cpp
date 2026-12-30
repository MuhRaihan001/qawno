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

#include <cstring>
#include <thread>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMetaObject>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <QStyle>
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
  resultsTree_->setAnimated(false);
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
  debounceTimer_->setInterval(260);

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
  cancelActiveSearch();
}

void SearchPanelWidget::cancelActiveSearch() {
  ++searchGeneration_;
  if (cancelFlag_) {
    cancelFlag_->store(true, std::memory_order_relaxed);
    cancelFlag_.reset();
  }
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

void SearchPanelWidget::setTheme(AppTheme theme) {
  theme_ = theme;
  darkMode_ = Theme::isDark(theme);
  setStyleSheet(Theme::searchPanelStyleSheet(theme));
}

void SearchPanelWidget::toggleDarkMode(bool darkMode) {
  setTheme(darkMode ? AppTheme::NativeDark : AppTheme::NativeLight);
}

void SearchPanelWidget::clearSearch() {
  cancelActiveSearch();
  searchInput_->clear();
  resultsTree_->clear();
  summaryLabel_->setText(rootPath_.isEmpty()
    ? tr("Open a folder to search across files.")
    : tr("Type to search in %1").arg(QFileInfo(rootPath_).fileName()));
}

void SearchPanelWidget::onSearchTextChanged() {
  debounceTimer_->start();
}

bool SearchPanelWidget::isSearchableFile(const QString &filePath, qint64 fileSize) {
  if (fileSize <= 0 || fileSize > 2 * 1024 * 1024) {
    return false;
  }
  static const QSet<QString> skipExts = {
    "amx", "exe", "dll", "so", "dylib", "pdb", "obj", "o", "lib", "a",
    "png", "jpg", "jpeg", "gif", "ico", "bmp", "webp", "tga",
    "zip", "rar", "7z", "tar", "gz", "bz2", "xz", "pch", "pcache",
    "pdf", "mp3", "wav", "ogg", "mp4", "avi", "mkv",
    "ttf", "otf", "woff", "woff2", "db", "sqlite", "sqlite3",
    "txd", "dff", "col", "img", "log"
  };
  int dot = filePath.lastIndexOf('.');
  if (dot >= 0) {
    QString ext = filePath.mid(dot + 1).toLower();
    if (skipExts.contains(ext)) {
      return false;
    }
  }
  return true;
}

void SearchPanelWidget::runSearch() {
  cancelActiveSearch();

  QString query = searchInput_->text();
  if (rootPath_.isEmpty()) {
    resultsTree_->clear();
    summaryLabel_->setText(tr("Open a folder first to search."));
    return;
  }
  if (query.isEmpty()) {
    resultsTree_->clear();
    summaryLabel_->setText(tr("Type to search in %1").arg(QFileInfo(rootPath_).fileName()));
    return;
  }

  bool matchCase = caseButton_->isChecked();
  bool wholeWord = wordButton_->isChecked();
  bool useRegex = regexButton_->isChecked();
  bool needRegex = useRegex || wholeWord;

  QRegularExpression re;
  if (needRegex) {
    QString pattern = useRegex ? query : QRegularExpression::escape(query);
    if (wholeWord) {
      pattern = "\\b" + pattern + "\\b";
    }
    QRegularExpression::PatternOptions opts = matchCase
      ? QRegularExpression::NoPatternOption
      : QRegularExpression::CaseInsensitiveOption;
    re = QRegularExpression(pattern, opts);
    if (!re.isValid()) {
      resultsTree_->clear();
      summaryLabel_->setText(tr("Invalid regex: %1").arg(re.errorString()));
      return;
    }
    re.optimize();
  }

  summaryLabel_->setText(tr("Searching..."));

  int gen = searchGeneration_;
  auto cancel = std::make_shared<std::atomic<bool>>(false);
  cancelFlag_ = cancel;

  QString rootCopy = rootPath_;
  QPointer<SearchPanelWidget> self(this);

  // Run file traversal and content matching off the UI thread so typing stays 100% responsive.
  std::thread([self, gen, cancel, rootCopy, query, matchCase, needRegex, re]() {
    static const QSet<QString> skipDirs = {
      ".git", ".pawn-cache", "build", "node_modules", ".vs", ".vscode",
      "logs", "models", "components", "plugins"
    };

    const int maxMatches = 1000;
    const Qt::CaseSensitivity cs = matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
    const QByteArray queryUtf8 = query.toUtf8();
    const QByteArray queryLower = queryUtf8.toLower();

    QDir rootDir(rootCopy);
    QVector<FileResult> results;
    int totalMatches = 0;

    QStringList dirQueue;
    dirQueue.append(rootCopy);

    while (!dirQueue.isEmpty() && totalMatches < maxMatches) {
      if (cancel->load(std::memory_order_relaxed)) {
        return;
      }

      QString currentDirPath = dirQueue.takeFirst();
      QDir dir(currentDirPath);
      QFileInfoList entries = dir.entryInfoList(
        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);

      for (const QFileInfo &fi : entries) {
        if (cancel->load(std::memory_order_relaxed) || totalMatches >= maxMatches) {
          break;
        }

        if (fi.isDir()) {
          if (!skipDirs.contains(fi.fileName().toLower())) {
            dirQueue.append(fi.absoluteFilePath());
          }
          continue;
        }

        QString absPath = fi.absoluteFilePath();
        if (!isSearchableFile(absPath, fi.size())) {
          continue;
        }

        QFile file(absPath);
        if (!file.open(QIODevice::ReadOnly)) {
          continue;
        }

        QByteArray raw = file.readAll();
        file.close();
        if (raw.isEmpty()) {
          continue;
        }

        // Quick binary check on first 512 bytes.
        int checkLen = qMin(raw.size(), 512);
        if (memchr(raw.constData(), '\0', static_cast<size_t>(checkLen)) != nullptr) {
          continue;
        }

        // Fast whole-file pre-filter before splitting lines (skips non-matching files in microseconds!).
        if (!needRegex) {
          if (matchCase) {
            if (raw.indexOf(queryUtf8) == -1) continue;
          } else {
            if (raw.toLower().indexOf(queryLower) == -1) continue;
          }
        }

        QString content = QString::fromLocal8Bit(raw);
        if (needRegex && !re.match(content).hasMatch()) {
          continue;
        }

        FileResult fileRes;
        fileRes.filePath = absPath;
        fileRes.relPath = rootDir.relativeFilePath(absPath);
        fileRes.fileName = fi.fileName();

        int lineNum = 0;
        int lineStart = 0;
        const int contentLen = content.length();

        while (lineStart <= contentLen && totalMatches < maxMatches) {
          int nl = content.indexOf('\n', lineStart);
          int lineEnd = (nl == -1) ? contentLen : nl;
          int trimmedEnd = (lineEnd > lineStart && content[lineEnd - 1] == '\r') ? (lineEnd - 1) : lineEnd;
          ++lineNum;

          QString line = content.mid(lineStart, trimmedEnd - lineStart);
          bool matched = needRegex ? re.match(line).hasMatch() : line.contains(query, cs);
          if (matched) {
            QString trimmed = line.trimmed();
            QString snippet = (trimmed.length() > 120) ? (trimmed.left(120) + "...") : trimmed;
            fileRes.matches.append({ lineNum, snippet, trimmed });
            ++totalMatches;
          }

          if (nl == -1) break;
          lineStart = nl + 1;
        }

        if (!fileRes.matches.isEmpty()) {
          results.append(std::move(fileRes));
        }
      }
    }

    if (cancel->load(std::memory_order_relaxed)) {
      return;
    }

    bool limitReached = (totalMatches >= maxMatches);
    QMetaObject::invokeMethod(qApp, [self, gen, results, totalMatches, limitReached]() {
      if (self) {
        self->applySearchResults(gen, results, totalMatches, limitReached);
      }
    }, Qt::QueuedConnection);
  }).detach();
}

void SearchPanelWidget::applySearchResults(int generation,
                                           const QVector<FileResult> &results,
                                           int totalMatches,
                                           bool limitReached) {
  if (generation != searchGeneration_) {
    return;
  }

  resultsTree_->setUpdatesEnabled(false);
  resultsTree_->clear();

  int totalFiles = results.size();
  for (int i = 0; i < totalFiles; ++i) {
    const FileResult &fr = results[i];
    QTreeWidgetItem *fileItem = new QTreeWidgetItem(resultsTree_);
    fileItem->setText(0, QString("%1 (%2)").arg(fr.relPath).arg(fr.matches.size()));
    fileItem->setData(0, Qt::UserRole, fr.filePath);
    fileItem->setData(0, Qt::UserRole + 1, 0);
    fileItem->setToolTip(0, fr.relPath);
    QFont f = fileItem->font(0);
    f.setBold(true);
    fileItem->setFont(0, f);

    for (const MatchItem &m : fr.matches) {
      QTreeWidgetItem *matchItem = new QTreeWidgetItem(fileItem);
      matchItem->setText(0, QString("%1: %2").arg(m.lineNumber).arg(m.snippet));
      matchItem->setData(0, Qt::UserRole, fr.filePath);
      matchItem->setData(0, Qt::UserRole + 1, m.lineNumber);
      matchItem->setToolTip(0, QString("%1:%2\n%3").arg(fr.fileName).arg(m.lineNumber).arg(m.fullLine));
    }

    fileItem->setExpanded(i < 12);
  }

  resultsTree_->setUpdatesEnabled(true);

  if (limitReached) {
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
