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

#include <algorithm>

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QSet>
#include <QVBoxLayout>

#include "QuickOpenDialog.h"

QuickOpenDialog::QuickOpenDialog(QWidget *parent)
  : QDialog(parent, Qt::Popup | Qt::FramelessWindowHint),
    searchEdit_(new QLineEdit(this)),
    resultsList_(new QListWidget(this))
{
  setObjectName(QString::fromUtf8("quickOpenDialog"));
  setFixedWidth(560);

  QVBoxLayout *layout = new QVBoxLayout(this);
  layout->setContentsMargins(6, 6, 6, 6);
  layout->setSpacing(4);

  searchEdit_->setObjectName(QString::fromUtf8("quickOpenInput"));
  searchEdit_->setPlaceholderText(tr("Search files by name (append :line to go to line)"));
  searchEdit_->installEventFilter(this);

  resultsList_->setObjectName(QString::fromUtf8("quickOpenList"));
  resultsList_->setFrameShape(QFrame::NoFrame);
  resultsList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  resultsList_->setIconSize(QSize(16, 16));
  resultsList_->setMaximumHeight(320);

  layout->addWidget(searchEdit_);
  layout->addWidget(resultsList_);

  connect(searchEdit_, &QLineEdit::textChanged, this, &QuickOpenDialog::onQueryChanged);
  connect(resultsList_, &QListWidget::itemClicked, this, &QuickOpenDialog::onItemClicked);
}

QuickOpenDialog::~QuickOpenDialog() {
}

void QuickOpenDialog::applyTheme(AppTheme theme) {
  theme_ = theme;
  darkMode_ = Theme::isDark(theme);
  setStyleSheet(Theme::quickOpenStyleSheet(theme));
}

QIcon QuickOpenDialog::iconForFile(const QString &fileName) {
  static QHash<QString, QIcon> cache;
  QString lower = fileName.toLower();
  QString ext = QFileInfo(lower).suffix();
  QString key = (lower == "readme.md" || lower.startsWith(".git") ||
                 lower == ".env" || lower.startsWith(".env.") ||
                 lower.endsWith("ignore") || lower.startsWith('.')) ? lower : ext;
  auto it = cache.constFind(key);
  if (it != cache.constEnd()) {
    return it.value();
  }

  QPixmap pix(32, 32);
  pix.setDevicePixelRatio(2.0);
  pix.fill(Qt::transparent);
  QPainter p(&pix);
  p.setRenderHint(QPainter::Antialiasing, true);

  if (ext == "pwn" || ext == "p" || ext == "pawn") {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xEF6C00));
    p.drawEllipse(QPointF(8.0, 4.0), 2.3, 2.3);
    p.drawRoundedRect(QRectF(5.2, 6.1, 5.6, 1.3), 0.6, 0.6);
    QPainterPath body;
    body.moveTo(6.3, 7.3);
    body.lineTo(9.7, 7.3);
    body.lineTo(11.3, 12.2);
    body.lineTo(4.7, 12.2);
    body.closeSubpath();
    p.drawPath(body);
    p.drawRoundedRect(QRectF(3.3, 13.3, 9.4, 1.5), 0.7, 0.7);
  } else if (ext == "inc") {
    QColor incColor(0xE05A33);
    p.setPen(QPen(incColor, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(4.2, 2.5), QPointF(2.2, 2.5));
    p.drawLine(QPointF(2.2, 2.5), QPointF(2.2, 13.5));
    p.drawLine(QPointF(2.2, 13.5), QPointF(4.2, 13.5));
    p.drawLine(QPointF(11.8, 2.5), QPointF(13.8, 2.5));
    p.drawLine(QPointF(13.8, 2.5), QPointF(13.8, 13.5));
    p.drawLine(QPointF(13.8, 13.5), QPointF(11.8, 13.5));
    p.setFont(QFont("Consolas", 5, QFont::Bold));
    p.drawText(QRectF(3.2, 2.2, 9.6, 6.0), Qt::AlignCenter, "10");
    p.drawText(QRectF(3.2, 7.6, 9.6, 6.0), Qt::AlignCenter, "01");
  } else if (lower.startsWith(".git")) {
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(0xF05032));
    QPolygonF diamond;
    diamond << QPointF(8.0, 1.5) << QPointF(14.5, 8.0) << QPointF(8.0, 14.5) << QPointF(1.5, 8.0);
    p.drawPolygon(diamond);
    p.setPen(QPen(QColor(0x21252B), 1.3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(6.0, 4.0), QPointF(8.5, 6.5));
    p.drawLine(QPointF(8.5, 6.5), QPointF(8.5, 11.2));
    p.drawLine(QPointF(8.5, 6.5), QPointF(11.0, 9.0));
  } else if (lower == ".env" || lower.startsWith(".env.") || ext == "env") {
    QColor envColor(0xFBC02D);
    p.setPen(QPen(envColor, 1.35, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(2.2, 4.2), QPointF(13.8, 4.2));
    p.drawLine(QPointF(2.2, 8.0), QPointF(13.8, 8.0));
    p.drawLine(QPointF(2.2, 11.8), QPointF(13.8, 11.8));
    p.setBrush(envColor);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QPointF(5.5, 4.2), 1.6, 1.6);
    p.drawEllipse(QPointF(10.8, 8.0), 1.6, 1.6);
    p.drawEllipse(QPointF(6.8, 11.8), 1.6, 1.6);
  } else if (lower == ".pawnignore" || lower.endsWith("ignore")) {
    QColor ignColor = (lower == ".pawnignore") ? QColor(0xEF6C00) : QColor(0x90A4AE);
    p.setPen(QPen(ignColor, 1.5, Qt::SolidLine, Qt::RoundCap));
    p.drawEllipse(QPointF(8.0, 8.0), 5.4, 5.4);
    p.drawLine(QPointF(4.3, 4.3), QPointF(11.7, 11.7));
  } else if (lower.startsWith('.')) {
    p.setPen(QPen(QColor(0x90A4AE), 1.5, Qt::SolidLine, Qt::RoundCap));
    p.drawEllipse(QPointF(8.0, 8.0), 3.2, 3.2);
    p.drawLine(QPointF(8.0, 2.2), QPointF(8.0, 4.0));
    p.drawLine(QPointF(8.0, 12.0), QPointF(8.0, 13.8));
    p.drawLine(QPointF(2.2, 8.0), QPointF(4.0, 8.0));
    p.drawLine(QPointF(12.0, 8.0), QPointF(13.8, 8.0));
  } else if (ext == "json") {
    p.setFont(QFont("Consolas", 9, QFont::Bold));
    p.setPen(QColor(0xFBC02D));
    p.drawText(QRectF(0, 0, 16, 16), Qt::AlignCenter, "{}");
  } else if (ext == "md") {
    p.setPen(QPen(QColor(0x42A5F5), 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(2.2, 11.5), QPointF(2.2, 4.8));
    p.drawLine(QPointF(2.2, 4.8), QPointF(5.0, 8.2));
    p.drawLine(QPointF(5.0, 8.2), QPointF(7.8, 4.8));
    p.drawLine(QPointF(7.8, 4.8), QPointF(7.8, 11.5));
    p.drawLine(QPointF(12.0, 4.8), QPointF(12.0, 11.5));
    p.drawLine(QPointF(10.0, 9.5), QPointF(12.0, 11.6));
    p.drawLine(QPointF(14.0, 9.5), QPointF(12.0, 11.6));
  } else if (ext == "c" || ext == "cpp" || ext == "h" || ext == "hpp") {
    p.setFont(QFont("Segoe UI", 10, QFont::Bold));
    p.setPen(ext.startsWith('h') ? QColor(0xAB47BC) : QColor(0x42A5F5));
    p.drawText(QRectF(0, 0, 16, 16), Qt::AlignCenter, ext.startsWith('h') ? "H" : "C");
  } else {
    p.setPen(QPen(QColor(0x90A4AE), 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath doc;
    doc.moveTo(3.2, 2.0);
    doc.lineTo(9.8, 2.0);
    doc.lineTo(12.8, 5.0);
    doc.lineTo(12.8, 14.0);
    doc.lineTo(3.2, 14.0);
    doc.closeSubpath();
    p.drawPath(doc);
    p.drawLine(QPointF(5.2, 7.2), QPointF(10.8, 7.2));
    p.drawLine(QPointF(5.2, 10.0), QPointF(9.5, 10.0));
  }

  QIcon ic(pix);
  cache.insert(key, ic);
  return ic;
}

void QuickOpenDialog::collectFiles(const QString &rootPath, const QStringList &recentFiles) {
  entries_.clear();
  QSet<QString> seen;
  QDir rootDir(rootPath);

  // 1. Add currently open / recently opened files first.
  for (const QString &rf : recentFiles) {
    if (rf.isEmpty()) continue;
    QFileInfo fi(rf);
    if (!fi.exists() || !fi.isFile()) continue;
    QString canonical = QDir::cleanPath(fi.absoluteFilePath());
    QString key = canonical.toLower();
    if (seen.contains(key)) continue;
    seen.insert(key);

    FileEntry e;
    e.fullPath = canonical;
    e.fileName = fi.fileName();
    e.relPath = rootPath.isEmpty() ? fi.fileName() : rootDir.relativeFilePath(canonical);
    e.relDir = QFileInfo(e.relPath).path();
    if (e.relDir == ".") e.relDir.clear();
    e.isRecent = true;
    entries_.append(e);
  }

  if (rootPath.isEmpty() || !rootDir.exists()) {
    return;
  }

  static const QSet<QString> skipDirs = {
    ".git", ".pawn-cache", "build", "node_modules", ".vs", ".vscode"
  };
  static const QSet<QString> skipExts = {
    "amx", "exe", "dll", "so", "dylib", "pdb", "obj", "o", "lib", "a",
    "png", "jpg", "jpeg", "gif", "ico", "bmp", "webp", "zip", "rar", "7z", "pch"
  };

  QStringList dirQueue;
  dirQueue.append(rootPath);
  const int maxFiles = 2000;

  while (!dirQueue.isEmpty() && entries_.size() < maxFiles) {
    QString curDirPath = dirQueue.takeFirst();
    QDir dir(curDirPath);
    QFileInfoList list = dir.entryInfoList(
      QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::Readable,
      QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);

    for (const QFileInfo &fi : list) {
      if (entries_.size() >= maxFiles) break;
      if (fi.isDir()) {
        if (!skipDirs.contains(fi.fileName().toLower())) {
          dirQueue.append(fi.absoluteFilePath());
        }
        continue;
      }
      if (skipExts.contains(fi.suffix().toLower())) {
        continue;
      }
      QString canonical = QDir::cleanPath(fi.absoluteFilePath());
      QString key = canonical.toLower();
      if (seen.contains(key)) continue;
      seen.insert(key);

      FileEntry e;
      e.fullPath = canonical;
      e.fileName = fi.fileName();
      e.relPath = rootDir.relativeFilePath(canonical);
      e.relDir = QFileInfo(e.relPath).path();
      if (e.relDir == ".") e.relDir.clear();
      e.isRecent = false;
      entries_.append(e);
    }
  }
}

int QuickOpenDialog::fuzzyScore(const QString &query, const FileEntry &entry) {
  if (query.isEmpty()) {
    return entry.isRecent ? 1000 : 100;
  }

  QString q = query.toLower();
  QString name = entry.fileName.toLower();
  QString path = entry.relPath.toLower();

  if (name == q) return 10000;
  if (name.startsWith(q)) return 8000 - name.length();
  int idx = name.indexOf(q);
  if (idx >= 0) return 6000 - idx * 10 - name.length();
  int pidx = path.indexOf(q);
  if (pidx >= 0) return 4000 - pidx * 5 - path.length();

  // Subsequence fuzzy match on relative path
  int qi = 0;
  int score = 2000;
  for (int i = 0; i < path.length() && qi < q.length(); ++i) {
    if (path[i] == q[qi]) {
      ++qi;
      score += 10;
    } else {
      score -= 1;
    }
  }
  if (qi == q.length()) {
    return qMax(1, score);
  }
  return -1;
}

void QuickOpenDialog::updateList(const QString &rawQuery) {
  resultsList_->clear();
  pendingLine_ = -1;

  QString fileQuery = rawQuery.trimmed();
  int colonIdx = fileQuery.lastIndexOf(':');
  if (colonIdx >= 0) {
    bool ok = false;
    int lineNum = fileQuery.mid(colonIdx + 1).toInt(&ok);
    if (ok && lineNum > 0) {
      pendingLine_ = lineNum;
      fileQuery = fileQuery.left(colonIdx).trimmed();
    }
  }

  // If user typed only `:123`, offer jumping directly to that line in the current file.
  if (fileQuery.isEmpty() && pendingLine_ > 0) {
    QListWidgetItem *item = new QListWidgetItem(
      tr("Go to line %1 in current file").arg(pendingLine_), resultsList_);
    item->setData(Qt::UserRole, QString());
    resultsList_->setCurrentRow(0);
    resultsList_->setFixedHeight(36);
    adjustSize();
    return;
  }

  struct Scored {
    int index;
    int score;
  };
  QVector<Scored> matches;
  matches.reserve(entries_.size());

  for (int i = 0; i < entries_.size(); ++i) {
    int sc = fuzzyScore(fileQuery, entries_[i]);
    if (sc >= 0) {
      if (entries_[i].isRecent) sc += 250;
      matches.append({ i, sc });
    }
  }

  std::sort(matches.begin(), matches.end(), [&](const Scored &a, const Scored &b) {
    if (a.score != b.score) return a.score > b.score;
    return entries_[a.index].fileName.compare(entries_[b.index].fileName, Qt::CaseInsensitive) < 0;
  });

  int limit = qMin(matches.size(), 40);
  for (int i = 0; i < limit; ++i) {
    const FileEntry &e = entries_[matches[i].index];
    QString label = e.fileName;
    if (!e.relDir.isEmpty()) {
      label += "   " + e.relDir;
    }
    if (e.isRecent && fileQuery.isEmpty()) {
      label += "   (recently opened)";
    }
    QListWidgetItem *item = new QListWidgetItem(iconForFile(e.fileName), label, resultsList_);
    item->setData(Qt::UserRole, e.fullPath);
    item->setToolTip(e.fullPath);
  }

  if (resultsList_->count() > 0) {
    resultsList_->setCurrentRow(0);
    int rowH = qMax(26, resultsList_->sizeHintForRow(0));
    resultsList_->setFixedHeight(qMin(300, resultsList_->count() * rowH + 6));
  } else {
    QListWidgetItem *empty = new QListWidgetItem(tr("No matching files found"), resultsList_);
    empty->setFlags(Qt::NoItemFlags);
    resultsList_->setFixedHeight(34);
  }
  adjustSize();
}

void QuickOpenDialog::openForProject(const QString &rootPath,
                                     const QStringList &recentFiles,
                                     AppTheme theme) {
  applyTheme(theme);
  collectFiles(rootPath, recentFiles);
  searchEdit_->clear();
  updateList(QString());

  if (QWidget *p = parentWidget()) {
    QPoint topCenter = p->mapToGlobal(QPoint((p->width() - width()) / 2, 34));
    move(topCenter);
  }

  show();
  raise();
  activateWindow();
  searchEdit_->setFocus(Qt::OtherFocusReason);
}

void QuickOpenDialog::onQueryChanged(const QString &text) {
  updateList(text);
}

void QuickOpenDialog::onItemClicked(QListWidgetItem *item) {
  if (!item || !(item->flags() & Qt::ItemIsEnabled)) return;
  resultsList_->setCurrentItem(item);
  acceptCurrent();
}

void QuickOpenDialog::acceptCurrent() {
  QListWidgetItem *item = resultsList_->currentItem();
  if (!item || !(item->flags() & Qt::ItemIsEnabled)) {
    return;
  }
  QString path = item->data(Qt::UserRole).toString();
  int line = pendingLine_;
  hide();
  emit fileSelected(path, line);
}

bool QuickOpenDialog::eventFilter(QObject *watched, QEvent *event) {
  if (watched == searchEdit_ && event->type() == QEvent::KeyPress) {
    QKeyEvent *ke = static_cast<QKeyEvent *>(event);
    switch (ke->key()) {
      case Qt::Key_Down:
        if (resultsList_->count() > 0) {
          int next = qMin(resultsList_->currentRow() + 1, resultsList_->count() - 1);
          resultsList_->setCurrentRow(next);
        }
        return true;
      case Qt::Key_Up:
        if (resultsList_->count() > 0) {
          int prev = qMax(resultsList_->currentRow() - 1, 0);
          resultsList_->setCurrentRow(prev);
        }
        return true;
      case Qt::Key_Return:
      case Qt::Key_Enter:
        acceptCurrent();
        return true;
      case Qt::Key_Escape:
        hide();
        return true;
      default:
        break;
    }
  }
  return QDialog::eventFilter(watched, event);
}
