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

#include <functional>

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QHash>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QSet>
#include <QStyle>
#include <QUrl>
#include <QVBoxLayout>

#include "ProjectExplorerWidget.h"

namespace {

class ExplorerTreeView : public QTreeView {
 public:
  std::function<void(const QString &src, const QString &destDir)> onMoveRequested;
  std::function<void()> onEmptySpaceClicked;
  std::function<QString()> rootPathProvider;

  explicit ExplorerTreeView(QWidget *parent = nullptr) : QTreeView(parent) {
    setDragEnabled(true);
    setAcceptDrops(true);
    setDropIndicatorShown(true);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
  }

 protected:
  void mousePressEvent(QMouseEvent *event) override {
    QModelIndex idx = indexAt(event->pos());
    if (!idx.isValid() && onEmptySpaceClicked) {
      onEmptySpaceClicked();
    }
    QTreeView::mousePressEvent(event);
  }

  void dragEnterEvent(QDragEnterEvent *event) override {
    if (event->mimeData()->hasUrls()) {
      event->acceptProposedAction();
      return;
    }
    QTreeView::dragEnterEvent(event);
  }

  void dragMoveEvent(QDragMoveEvent *event) override {
    if (event->mimeData()->hasUrls()) {
      event->acceptProposedAction();
      return;
    }
    QTreeView::dragMoveEvent(event);
  }

  void dropEvent(QDropEvent *event) override {
    if (!event->mimeData()->hasUrls() || !onMoveRequested || !model()) {
      QTreeView::dropEvent(event);
      return;
    }
    QFileSystemModel *fsModel = qobject_cast<QFileSystemModel *>(model());
    if (!fsModel) return;

    QModelIndex targetIdx = indexAt(event->pos());
    QString destDir;
    if (targetIdx.isValid()) {
      QString p = fsModel->filePath(targetIdx);
      destDir = fsModel->isDir(targetIdx) ? p : QFileInfo(p).absolutePath();
    } else if (rootPathProvider) {
      destDir = rootPathProvider();
    }

    if (destDir.isEmpty()) return;

    for (const QUrl &url : event->mimeData()->urls()) {
      if (url.isLocalFile()) {
        onMoveRequested(url.toLocalFile(), destDir);
      }
    }
    event->acceptProposedAction();
  }
};

class MaterialIconProvider : public QFileIconProvider {
 public:
  QIcon icon(const QFileInfo &info) const override {
    if (info.isDir()) {
      return folderIcon(info.fileName().toLower());
    }
    return fileIcon(info.fileName().toLower(), info.suffix().toLower());
  }

  QIcon icon(IconType type) const override {
    if (type == Folder) {
      return folderIcon(QString());
    }
    return fileIcon(QString(), QString());
  }

 private:
  static QPixmap createHiDpiCanvas() {
    QPixmap pix(32, 32);
    pix.setDevicePixelRatio(2.0);
    pix.fill(Qt::transparent);
    return pix;
  }

  QIcon folderIcon(const QString &name) const {
    QString key = "dir:" + name;
    auto it = cache_.constFind(key);
    if (it != cache_.constEnd()) {
      return it.value();
    }

    QColor color(0x90A4AE); // default clean slate-gray (like `xml` in Material Icon)
    int badgeKind = 0; // 0=none, 1=code(</>), 2=plus(+), 3=doc

    if (name == "src" || name == "source") {
      color = QColor(0x4CAF50);
      badgeKind = 1;
    } else if (name == "include" || name == "includes") {
      color = QColor(0x03A9F4);
      badgeKind = 2;
    } else if (name == "doc" || name == "docs" || name == "documentation") {
      color = QColor(0x2196F3);
      badgeKind = 3;
    } else if (name == "build" || name == "dist" || name == "out" || name == "release" || name == "debug") {
      color = QColor(0xE57373);
    } else if (name == "examples" || name == "assets" || name == "images" || name == "models") {
      color = QColor(0x26A69A);
    } else if (name == ".github" || name == ".vscode" || name == "config" || name == "cmake") {
      color = QColor(0x607D8B);
    } else if (name == "gamemodes" || name == "filterscripts" || name == "plugins" || name == "components") {
      color = QColor(0x29B6F6);
    } else if (name == "qawno" || name == "pawno") {
      color = QColor(0x7E57C2);
    }

    QPixmap pix = createHiDpiCanvas();
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);

    // Classic flat Material folder silhouette
    QPainterPath path;
    path.moveTo(1.5, 3.5);
    path.lineTo(6.5, 3.5);
    path.lineTo(8.0, 5.0);
    path.lineTo(14.5, 5.0);
    path.quadTo(15.2, 5.0, 15.2, 5.8);
    path.lineTo(15.2, 13.0);
    path.quadTo(15.2, 13.8, 14.4, 13.8);
    path.lineTo(1.8, 13.8);
    path.quadTo(1.0, 13.8, 1.0, 13.0);
    path.lineTo(1.0, 4.3);
    path.quadTo(1.0, 3.5, 1.5, 3.5);
    p.setBrush(color);
    p.drawPath(path);

    // Subtle bottom-right mini glyph (just like Material Icon Theme)
    if (badgeKind == 1) {
      // </> for src/source
      p.setPen(QPen(QColor(0xE8F5E9), 1.15, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawLine(QPointF(8.2, 9.8), QPointF(6.8, 11.2));
      p.drawLine(QPointF(6.8, 11.2), QPointF(8.2, 12.6));
      p.drawLine(QPointF(11.8, 9.8), QPointF(13.2, 11.2));
      p.drawLine(QPointF(13.2, 11.2), QPointF(11.8, 12.6));
      p.drawLine(QPointF(10.5, 9.5), QPointF(9.5, 12.9));
    } else if (badgeKind == 2) {
      // small + circle for include
      p.setBrush(QColor(0xE1F5FE));
      p.drawEllipse(QPointF(12.2, 11.6), 3.1, 3.1);
      p.setPen(QPen(color.darker(130), 1.2, Qt::SolidLine, Qt::RoundCap));
      p.drawLine(QPointF(12.2, 10.1), QPointF(12.2, 13.1));
      p.drawLine(QPointF(10.7, 11.6), QPointF(13.7, 11.6));
    } else if (badgeKind == 3) {
      // small doc glyph for doc
      p.setBrush(QColor(0xE3F2FD));
      p.drawRoundedRect(QRectF(9.5, 8.2, 4.8, 6.0), 0.7, 0.7);
      p.setPen(QPen(color, 0.9));
      p.drawLine(QPointF(10.5, 10.2), QPointF(13.3, 10.2));
      p.drawLine(QPointF(10.5, 12.0), QPointF(12.8, 12.0));
    }

    QIcon ic(pix);
    cache_.insert(key, ic);
    return ic;
  }

  QIcon fileIcon(const QString &fileName, const QString &ext) const {
    QString special;
    if (fileName == "readme.md" || fileName == "license.txt" || fileName == "license" ||
        fileName.startsWith(".git") || fileName == ".env" || fileName.startsWith(".env.") ||
        fileName.endsWith("ignore") || fileName.startsWith('.')) {
      special = fileName;
    }
    QString key = "file:" + ext + ":" + special;
    auto it = cache_.constFind(key);
    if (it != cache_.constEnd()) {
      return it.value();
    }

    QPixmap pix = createHiDpiCanvas();
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (ext == "pwn" || ext == "p" || ext == "pawn") {
      // Orange chess pawn silhouette with horizontal base bar (matching screenshot 2)
      QColor pawnColor(0xEF6C00);
      p.setPen(Qt::NoPen);
      p.setBrush(pawnColor);
      // Head
      p.drawEllipse(QPointF(8.0, 4.0), 2.3, 2.3);
      // Collar
      p.drawRoundedRect(QRectF(5.2, 6.1, 5.6, 1.3), 0.6, 0.6);
      // Tapered body
      QPainterPath body;
      body.moveTo(6.3, 7.3);
      body.lineTo(9.7, 7.3);
      body.lineTo(11.3, 12.2);
      body.lineTo(4.7, 12.2);
      body.closeSubpath();
      p.drawPath(body);
      // Horizontal base bar
      p.drawRoundedRect(QRectF(3.3, 13.3, 9.4, 1.5), 0.7, 0.7);
    } else if (ext == "inc") {
      // Orange-red [ 10 / 01 ] icon (matching screenshot 3)
      QColor incColor(0xE05A33);
      p.setPen(QPen(incColor, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.setBrush(Qt::NoBrush);
      // Left bracket '['
      p.drawLine(QPointF(4.2, 2.5), QPointF(2.2, 2.5));
      p.drawLine(QPointF(2.2, 2.5), QPointF(2.2, 13.5));
      p.drawLine(QPointF(2.2, 13.5), QPointF(4.2, 13.5));
      // Right bracket ']'
      p.drawLine(QPointF(11.8, 2.5), QPointF(13.8, 2.5));
      p.drawLine(QPointF(13.8, 2.5), QPointF(13.8, 13.5));
      p.drawLine(QPointF(13.8, 13.5), QPointF(11.8, 13.5));
      // Tiny '10' over '01'
      QFont bf("Consolas", 5, QFont::Bold);
      p.setFont(bf);
      p.setPen(incColor);
      p.drawText(QRectF(3.2, 2.2, 9.6, 6.0), Qt::AlignCenter, "10");
      p.drawText(QRectF(3.2, 7.6, 9.6, 6.0), Qt::AlignCenter, "01");
    } else if (fileName.startsWith(".git")) {
      // Orange Git diamond
      p.setPen(Qt::NoPen);
      p.setBrush(QColor(0xF05032));
      QPolygonF diamond;
      diamond << QPointF(8.0, 1.5) << QPointF(14.5, 8.0) << QPointF(8.0, 14.5) << QPointF(1.5, 8.0);
      p.drawPolygon(diamond);
      p.setPen(QPen(QColor(0x21252B), 1.3, Qt::SolidLine, Qt::RoundCap));
      p.drawLine(QPointF(6.0, 4.0), QPointF(8.5, 6.5));
      p.drawLine(QPointF(8.5, 6.5), QPointF(8.5, 11.2));
      p.drawLine(QPointF(8.5, 6.5), QPointF(11.0, 9.0));
    } else if (fileName == ".env" || fileName.startsWith(".env.") || ext == "env") {
      // Clean yellow tune/sliders icon (classic Material .env icon)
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
    } else if (fileName == ".pawnignore" || fileName.endsWith("ignore")) {
      // Clean ignore circle-slash icon (amber-orange accent for .pawnignore, slate for other *ignore)
      QColor ignColor = (fileName == ".pawnignore") ? QColor(0xEF6C00) : QColor(0x90A4AE);
      p.setPen(QPen(ignColor, 1.5, Qt::SolidLine, Qt::RoundCap));
      p.setBrush(Qt::NoBrush);
      p.drawEllipse(QPointF(8.0, 8.0), 5.4, 5.4);
      p.drawLine(QPointF(4.3, 4.3), QPointF(11.7, 11.7));
    } else if (fileName.startsWith('.') || ext == "ini" || ext == "cfg" || ext == "conf" || ext == "toml") {
      // Clean minimal gear/settings icon for dotfiles (.editorconfig, .prettierrc, etc.) and config files
      QColor cfgColor = fileName.startsWith('.') ? QColor(0x90A4AE) : QColor(0x64B5F6);
      p.setPen(QPen(cfgColor, 1.5, Qt::SolidLine, Qt::RoundCap));
      p.setBrush(Qt::NoBrush);
      p.drawEllipse(QPointF(8.0, 8.0), 3.2, 3.2);
      // 4 cardinal + 4 diagonal gear teeth
      p.drawLine(QPointF(8.0, 2.2), QPointF(8.0, 4.0));
      p.drawLine(QPointF(8.0, 12.0), QPointF(8.0, 13.8));
      p.drawLine(QPointF(2.2, 8.0), QPointF(4.0, 8.0));
      p.drawLine(QPointF(12.0, 8.0), QPointF(13.8, 8.0));
      p.drawLine(QPointF(3.9, 3.9), QPointF(5.2, 5.2));
      p.drawLine(QPointF(10.8, 10.8), QPointF(12.1, 12.1));
      p.drawLine(QPointF(12.1, 3.9), QPointF(10.8, 5.2));
      p.drawLine(QPointF(5.2, 10.8), QPointF(3.9, 12.1));
    } else if (ext == "yml" || ext == "yaml") {
      // Clean purple YAML bars icon
      QColor ymlColor(0xBA68C8);
      p.setPen(QPen(ymlColor, 1.5, Qt::SolidLine, Qt::RoundCap));
      p.drawLine(QPointF(3.0, 4.2), QPointF(13.0, 4.2));
      p.drawLine(QPointF(5.5, 8.0), QPointF(13.0, 8.0));
      p.drawLine(QPointF(5.5, 11.8), QPointF(11.0, 11.8));
    } else if (ext == "sh" || ext == "bat" || ext == "cmd" || ext == "ps1") {
      // Clean teal terminal >_ icon
      QColor shColor(0x55C4B0);
      p.setPen(QPen(shColor, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(QRectF(2.0, 2.8, 12.0, 10.4), 1.5, 1.5);
      p.drawLine(QPointF(4.5, 6.2), QPointF(7.0, 8.0));
      p.drawLine(QPointF(7.0, 8.0), QPointF(4.5, 9.8));
      p.drawLine(QPointF(8.2, 10.0), QPointF(11.4, 10.0));
    } else if (ext == "amx") {
      // Clean compiled AMX binary badge
      QColor amxColor(0xFF8A65);
      p.setPen(QPen(amxColor, 1.3));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(QRectF(2.4, 2.4, 11.2, 11.2), 1.8, 1.8);
      p.setFont(QFont("Consolas", 5, QFont::Bold));
      p.setPen(amxColor);
      p.drawText(QRectF(2.0, 2.0, 12.0, 12.0), Qt::AlignCenter, "AMX");
    } else if (fileName == "readme.md") {
      // Blue info circle 'i'
      p.setPen(Qt::NoPen);
      p.setBrush(QColor(0x42A5F5));
      p.drawEllipse(QPointF(8.0, 8.0), 6.2, 6.2);
      p.setBrush(QColor(0x1E2227));
      p.drawEllipse(QPointF(8.0, 4.9), 0.9, 0.9);
      p.drawRoundedRect(QRectF(7.1, 6.8, 1.8, 4.8), 0.7, 0.7);
    } else if (ext == "md") {
      // Clean blue M↓
      QColor mdColor(0x42A5F5);
      p.setPen(QPen(mdColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawLine(QPointF(2.2, 11.5), QPointF(2.2, 4.8));
      p.drawLine(QPointF(2.2, 4.8), QPointF(5.0, 8.2));
      p.drawLine(QPointF(5.0, 8.2), QPointF(7.8, 4.8));
      p.drawLine(QPointF(7.8, 4.8), QPointF(7.8, 11.5));
      // Down arrow
      p.drawLine(QPointF(12.0, 4.8), QPointF(12.0, 11.5));
      p.drawLine(QPointF(10.0, 9.5), QPointF(12.0, 11.6));
      p.drawLine(QPointF(14.0, 9.5), QPointF(12.0, 11.6));
    } else if (fileName == "license.txt" || fileName == "license") {
      // Orange ribbon/medal
      QColor licColor(0xFF7043);
      p.setPen(QPen(licColor, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.setBrush(Qt::NoBrush);
      p.drawEllipse(QPointF(8.0, 6.0), 3.6, 3.6);
      p.drawLine(QPointF(6.2, 9.3), QPointF(5.2, 14.0));
      p.drawLine(QPointF(9.8, 9.3), QPointF(10.8, 14.0));
    } else if (ext == "json") {
      // Clean yellow { }
      QFont jf("Consolas", 9, QFont::Bold);
      p.setFont(jf);
      p.setPen(QColor(0xFBC02D));
      p.drawText(QRectF(0, 0, 16, 16), Qt::AlignCenter, "{}");
    } else if (ext == "c" || ext == "cpp" || ext == "h" || ext == "hpp") {
      QFont cf("Segoe UI", 10, QFont::Bold);
      p.setFont(cf);
      p.setPen(ext == "h" || ext == "hpp" ? QColor(0xAB47BC) : QColor(0x42A5F5));
      p.drawText(QRectF(0, 0, 16, 16), Qt::AlignCenter, ext.startsWith('h') ? "H" : "C");
    } else if (ext == "xml" || ext == "ui" || ext == "qrc" || ext == "html") {
      QFont xf("Consolas", 7, QFont::Bold);
      p.setFont(xf);
      p.setPen(QColor(0xFF7043));
      p.drawText(QRectF(0, 0, 16, 16), Qt::AlignCenter, "</>");
    } else if (ext == "sql" || ext == "db" || ext == "sqlite" || ext == "sqlite3") {
      QColor dbColor(0xFFB300);
      p.setPen(QPen(dbColor, 1.3));
      p.setBrush(Qt::NoBrush);
      p.drawEllipse(QRectF(3.5, 2.5, 9.0, 3.2));
      p.drawLine(QPointF(3.5, 4.1), QPointF(3.5, 12.0));
      p.drawLine(QPointF(12.5, 4.1), QPointF(12.5, 12.0));
      p.drawArc(QRectF(3.5, 10.4, 9.0, 3.2), 180 * 16, 180 * 16);
    } else if (ext == "png" || ext == "jpg" || ext == "jpeg" || ext == "ico" || ext == "gif" || ext == "bmp") {
      QColor imgColor(0x66BB6A);
      p.setPen(QPen(imgColor, 1.3));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(QRectF(2.2, 3.0, 11.6, 10.0), 1.4, 1.4);
      p.drawLine(QPointF(3.5, 11.5), QPointF(6.5, 8.0));
      p.drawLine(QPointF(6.5, 8.0), QPointF(9.0, 10.2));
      p.drawLine(QPointF(9.0, 10.2), QPointF(11.0, 8.5));
      p.drawLine(QPointF(11.0, 8.5), QPointF(12.8, 11.5));
    } else {
      // Clean minimal document silhouette (blue for text/config, slate-gray for others)
      bool isDoc = (ext == "txt" || ext == "log" || ext == "ini" || ext == "cfg" || ext == "new");
      QColor docColor = isDoc ? QColor(0x42A5F5) : QColor(0x90A4AE);
      p.setPen(QPen(docColor, 1.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.setBrush(Qt::NoBrush);
      QPainterPath doc;
      doc.moveTo(3.2, 2.0);
      doc.lineTo(9.8, 2.0);
      doc.lineTo(12.8, 5.0);
      doc.lineTo(12.8, 14.0);
      doc.lineTo(3.2, 14.0);
      doc.closeSubpath();
      p.drawPath(doc);
      p.drawLine(QPointF(5.2, 7.2), QPointF(10.8, 7.2));
      p.drawLine(QPointF(5.2, 9.6), QPointF(10.8, 9.6));
      p.drawLine(QPointF(5.2, 12.0), QPointF(8.8, 12.0));
    }

    QIcon ic(pix);
    cache_.insert(key, ic);
    return ic;
  }

  mutable QHash<QString, QIcon> cache_;
};

} // namespace

ProjectExplorerWidget::ProjectExplorerWidget(QWidget *parent)
  : QWidget(parent),
    headerWidget_(new QWidget(this)),
    titleLabel_(new QLabel(tr("EXPLORER"), headerWidget_)),
    newFileButton_(new QToolButton(headerWidget_)),
    newFolderButton_(new QToolButton(headerWidget_)),
    collapseAllButton_(new QToolButton(headerWidget_)),
    refreshButton_(new QToolButton(headerWidget_)),
    stack_(new QStackedWidget(this)),
    emptyPage_(new QWidget(stack_)),
    emptyLabel_(new QLabel(tr("You have not yet opened a folder."), emptyPage_)),
    openFolderButton_(new QPushButton(tr("Open Folder"), emptyPage_)),
    treeView_(new ExplorerTreeView(stack_)),
    model_(new QFileSystemModel(this))
{
  setMinimumWidth(160);

  // Header bar (VSCode-style). Clicking project name returns selection to root.
  headerWidget_->setObjectName(QString::fromUtf8("explorerHeader"));
  headerWidget_->setAcceptDrops(true);
  headerWidget_->installEventFilter(this);
  QHBoxLayout *headerLayout = new QHBoxLayout(headerWidget_);
  headerLayout->setContentsMargins(8, 4, 4, 4);
  headerLayout->setSpacing(2);

  QFont titleFont = titleLabel_->font();
  titleFont.setBold(true);
  titleFont.setPointSize(titleFont.pointSize() > 1 ? titleFont.pointSize() - 1 : titleFont.pointSize());
  titleLabel_->setFont(titleFont);
  titleLabel_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
  titleLabel_->setCursor(Qt::PointingHandCursor);
  titleLabel_->installEventFilter(this);

  newFileButton_->setIcon(style()->standardIcon(QStyle::SP_FileIcon));
  newFileButton_->setToolTip(tr("New File..."));
  newFileButton_->setAutoRaise(true);
  newFileButton_->setIconSize(QSize(14, 14));

  newFolderButton_->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
  newFolderButton_->setToolTip(tr("New Folder..."));
  newFolderButton_->setAutoRaise(true);
  newFolderButton_->setIconSize(QSize(14, 14));

  collapseAllButton_->setIcon(style()->standardIcon(QStyle::SP_TitleBarShadeButton));
  collapseAllButton_->setToolTip(tr("Collapse Folders in Explorer"));
  collapseAllButton_->setAutoRaise(true);
  collapseAllButton_->setIconSize(QSize(14, 14));

  refreshButton_->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));
  refreshButton_->setToolTip(tr("Refresh Explorer"));
  refreshButton_->setAutoRaise(true);
  refreshButton_->setIconSize(QSize(14, 14));

  headerLayout->addWidget(titleLabel_, 1);
  headerLayout->addWidget(newFileButton_);
  headerLayout->addWidget(newFolderButton_);
  headerLayout->addWidget(collapseAllButton_);
  headerLayout->addWidget(refreshButton_);

  // Empty state page.
  QVBoxLayout *emptyLayout = new QVBoxLayout(emptyPage_);
  emptyLayout->setContentsMargins(16, 20, 16, 16);
  emptyLayout->setSpacing(10);
  emptyLabel_->setWordWrap(true);
  emptyLayout->addWidget(emptyLabel_);
  emptyLayout->addWidget(openFolderButton_);
  emptyLayout->addStretch(1);

  // File tree view with Material-style folder/file icons.
  // Defer setModel() until setRootPath() so Windows doesn't enumerate My Computer / WSL / network drives on boot.
  static MaterialIconProvider materialIcons;
  model_->setIconProvider(&materialIcons);
  model_->setOption(QFileSystemModel::DontResolveSymlinks, true);
  model_->setFilter(QDir::AllDirs | QDir::NoDotAndDotDot | QDir::Files);
  model_->setReadOnly(false);

  treeView_->setHeaderHidden(true);
  treeView_->setAnimated(true);
  treeView_->setIndentation(16);
  treeView_->setSortingEnabled(true);
  treeView_->setUniformRowHeights(true);
  treeView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
  treeView_->setContextMenuPolicy(Qt::CustomContextMenu);
  treeView_->setFrameShape(QFrame::NoFrame);

  if (auto *etv = static_cast<ExplorerTreeView *>(treeView_)) {
    etv->rootPathProvider = [this]() { return rootPath_; };
    etv->onEmptySpaceClicked = [this]() { selectRoot(); };
    etv->onMoveRequested = [this](const QString &src, const QString &destDir) {
      moveItemToDirectory(src, destDir);
    };
  }

  // VSCode-style inline creation widget (overlaid inside tree viewport).
  inlineCreateWidget_ = new QWidget(treeView_->viewport());
  inlineCreateWidget_->setObjectName("inlineCreateWidget");
  QHBoxLayout *icLayout = new QHBoxLayout(inlineCreateWidget_);
  icLayout->setContentsMargins(4, 1, 4, 1);
  icLayout->setSpacing(6);
  inlineCreateIcon_ = new QLabel(inlineCreateWidget_);
  inlineCreateIcon_->setFixedSize(16, 16);
  inlineCreateEdit_ = new QLineEdit(inlineCreateWidget_);
  inlineCreateEdit_->setObjectName("inlineCreateEdit");
  inlineCreateEdit_->installEventFilter(this);
  icLayout->addWidget(inlineCreateIcon_);
  icLayout->addWidget(inlineCreateEdit_, 1);
  inlineCreateWidget_->hide();

  connect(inlineCreateEdit_, &QLineEdit::returnPressed,
          this, &ProjectExplorerWidget::commitInlineCreate);

  stack_->addWidget(emptyPage_);
  stack_->addWidget(treeView_);
  stack_->setCurrentWidget(emptyPage_);

  QVBoxLayout *mainLayout = new QVBoxLayout(this);
  mainLayout->setContentsMargins(0, 0, 0, 0);
  mainLayout->setSpacing(0);
  mainLayout->addWidget(headerWidget_);
  mainLayout->addWidget(stack_, 1);

  connect(openFolderButton_, &QPushButton::clicked,
          this, &ProjectExplorerWidget::openFolderRequested);
  connect(newFileButton_, &QToolButton::clicked,
          this, &ProjectExplorerWidget::createNewFile);
  connect(newFolderButton_, &QToolButton::clicked,
          this, &ProjectExplorerWidget::createNewFolder);
  connect(collapseAllButton_, &QToolButton::clicked,
          this, &ProjectExplorerWidget::collapseAll);
  connect(refreshButton_, &QToolButton::clicked,
          this, &ProjectExplorerWidget::refresh);
  connect(treeView_, &QTreeView::clicked,
          this, &ProjectExplorerWidget::onItemClicked);
  connect(treeView_, &QTreeView::activated,
          this, &ProjectExplorerWidget::onItemActivated);
  connect(treeView_, &QTreeView::customContextMenuRequested,
          this, &ProjectExplorerWidget::onCustomContextMenuRequested);

  updateHeaderButtons();
  toggleDarkMode(false);
}

ProjectExplorerWidget::~ProjectExplorerWidget() {
}

void ProjectExplorerWidget::setRootPath(const QString &path) {
  QFileInfo info(path);
  if (!info.exists() || !info.isDir()) {
    return;
  }

  rootPath_ = QDir::cleanPath(info.absoluteFilePath());
  QModelIndex rootIndex = model_->setRootPath(rootPath_);
  if (treeView_->model() != model_) {
    treeView_->setModel(model_);
    treeView_->setColumnHidden(1, true); // Size
    treeView_->setColumnHidden(2, true); // Type
    treeView_->setColumnHidden(3, true); // Date Modified
    treeView_->sortByColumn(0, Qt::AscendingOrder);
  }
  treeView_->setRootIndex(rootIndex);

  QString folderName = info.fileName();
  if (folderName.isEmpty()) {
    folderName = rootPath_;
  }
  titleLabel_->setText(folderName.toUpper());
  titleLabel_->setToolTip(rootPath_);

  stack_->setCurrentWidget(treeView_);
  updateHeaderButtons();
}

void ProjectExplorerWidget::clearRootPath() {
  rootPath_.clear();
  titleLabel_->setText(tr("EXPLORER"));
  titleLabel_->setToolTip(QString());
  stack_->setCurrentWidget(emptyPage_);
  updateHeaderButtons();
}

QString ProjectExplorerWidget::rootPath() const {
  return rootPath_;
}

bool ProjectExplorerWidget::hasOpenFolder() const {
  return !rootPath_.isEmpty();
}

void ProjectExplorerWidget::selectFile(const QString &filePath) {
  if (rootPath_.isEmpty() || filePath.isEmpty()) {
    return;
  }

  QString cleanFile = QDir::cleanPath(QFileInfo(filePath).absoluteFilePath());
  if (!cleanFile.startsWith(rootPath_, Qt::CaseInsensitive)) {
    return;
  }

  QModelIndex idx = model_->index(cleanFile);
  if (!idx.isValid()) {
    return;
  }

  QModelIndex rootIdx = treeView_->rootIndex();
  QModelIndex parent = idx.parent();
  while (parent.isValid() && parent != rootIdx) {
    treeView_->expand(parent);
    parent = parent.parent();
  }

  treeView_->setCurrentIndex(idx);
  treeView_->scrollTo(idx);
}

void ProjectExplorerWidget::selectRoot() {
  if (rootPath_.isEmpty()) return;
  cancelInlineCreate();
  treeView_->clearSelection();
  treeView_->setCurrentIndex(QModelIndex());
  treeView_->scrollToTop();
  emit statusMessageRequested(tr("Target folder: %1 (root)").arg(QFileInfo(rootPath_).fileName()));
}

bool ProjectExplorerWidget::eventFilter(QObject *watched, QEvent *event) {
  if (watched == titleLabel_ && event->type() == QEvent::MouseButtonPress) {
    QMouseEvent *me = static_cast<QMouseEvent *>(event);
    if (me->button() == Qt::LeftButton && !rootPath_.isEmpty()) {
      selectRoot();
      return true;
    }
  }

  if (watched == headerWidget_) {
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
      QDropEvent *de = static_cast<QDropEvent *>(event);
      if (de->mimeData()->hasUrls() && !rootPath_.isEmpty()) {
        de->acceptProposedAction();
        return true;
      }
    } else if (event->type() == QEvent::Drop) {
      QDropEvent *de = static_cast<QDropEvent *>(event);
      if (de->mimeData()->hasUrls() && !rootPath_.isEmpty()) {
        for (const QUrl &url : de->mimeData()->urls()) {
          if (url.isLocalFile()) {
            moveItemToDirectory(url.toLocalFile(), rootPath_);
          }
        }
        de->acceptProposedAction();
        return true;
      }
    }
  }

  if (watched == inlineCreateEdit_) {
    if (event->type() == QEvent::KeyPress) {
      QKeyEvent *ke = static_cast<QKeyEvent *>(event);
      if (ke->key() == Qt::Key_Escape) {
        cancelInlineCreate();
        return true;
      }
    } else if (event->type() == QEvent::FocusOut) {
      cancelInlineCreate();
    }
  }

  return QWidget::eventFilter(watched, event);
}

void ProjectExplorerWidget::setTheme(AppTheme theme) {
  theme_ = theme;
  darkMode_ = Theme::isDark(theme);
  QString extra;
  if (theme == AppTheme::QawnoModern) {
    extra =
      "#inlineCreateWidget { background-color: #20232B; }"
      "#inlineCreateEdit { background-color: #17191F; color: #D9DEE8; border: 1px solid #8B9CF7; border-radius: 3px; padding: 2px 6px; }";
  } else if (theme == AppTheme::NativeDark) {
    extra =
      "#inlineCreateWidget { background-color: #21252B; }"
      "#inlineCreateEdit { background-color: #1D1F23; color: #E0E0E0; border: 1px solid #007ACC; border-radius: 2px; padding: 2px 6px; }";
  } else {
    extra =
      "#inlineCreateWidget { background-color: #F3F3F3; }"
      "#inlineCreateEdit { background-color: #FFFFFF; color: #222222; border: 1px solid #007ACC; border-radius: 2px; padding: 2px 6px; }";
  }
  setStyleSheet(Theme::projectExplorerStyleSheet(theme) + extra);
}

void ProjectExplorerWidget::toggleDarkMode(bool darkMode) {
  setTheme(darkMode ? AppTheme::NativeDark : AppTheme::NativeLight);
}

void ProjectExplorerWidget::refresh() {
  if (rootPath_.isEmpty()) {
    return;
  }
  QString path = rootPath_;
  model_->setRootPath(QString());
  QModelIndex rootIndex = model_->setRootPath(path);
  treeView_->setRootIndex(rootIndex);
}

void ProjectExplorerWidget::collapseAll() {
  treeView_->collapseAll();
}

void ProjectExplorerWidget::onItemClicked(const QModelIndex &index) {
  if (!index.isValid() || model_->isDir(index)) {
    return;
  }
  openFileIndex(index);
}

void ProjectExplorerWidget::onItemActivated(const QModelIndex &index) {
  if (!index.isValid() || model_->isDir(index)) {
    return;
  }
  openFileIndex(index);
}

void ProjectExplorerWidget::openFileIndex(const QModelIndex &index) {
  QString filePath = model_->filePath(index);
  if (filePath.isEmpty()) {
    return;
  }
  if (isBinaryFile(filePath)) {
    emit statusMessageRequested(
      tr("Binary file not opened in editor: %1").arg(QFileInfo(filePath).fileName()));
    return;
  }
  emit fileOpened(filePath);
}

bool ProjectExplorerWidget::isBinaryFile(const QString &filePath) const {
  static const QSet<QString> binaryExts = {
    "amx", "exe", "dll", "so", "dylib", "pdb", "obj", "o", "lib", "a",
    "png", "jpg", "jpeg", "gif", "ico", "bmp", "webp", "tga",
    "zip", "rar", "7z", "tar", "gz", "bz2", "xz",
    "pdf", "mp3", "wav", "ogg", "mp4", "avi", "mkv",
    "ttf", "otf", "woff", "woff2", "db", "sqlite", "sqlite3",
    "txd", "dff", "col", "img"
  };

  QString ext = QFileInfo(filePath).suffix().toLower();
  return binaryExts.contains(ext);
}

void ProjectExplorerWidget::onCustomContextMenuRequested(const QPoint &pos) {
  if (rootPath_.isEmpty()) {
    return;
  }

  QModelIndex index = treeView_->indexAt(pos);
  QString targetDir = targetDirectoryForIndex(index);

  QMenu menu(this);
  QAction *newFileAction = menu.addAction(tr("New File..."));
  QAction *newFolderAction = menu.addAction(tr("New Folder..."));

  QAction *renameAction = nullptr;
  QAction *deleteAction = nullptr;
  if (index.isValid()) {
    menu.addSeparator();
    renameAction = menu.addAction(tr("Rename..."));
    deleteAction = menu.addAction(tr("Delete"));
  }

  menu.addSeparator();
  QAction *revealAction = menu.addAction(tr("Reveal in File Explorer"));
  QAction *collapseAction = menu.addAction(tr("Collapse All"));
  QAction *refreshAction = menu.addAction(tr("Refresh"));

  QAction *chosen = menu.exec(treeView_->viewport()->mapToGlobal(pos));
  if (!chosen) {
    return;
  }

  if (chosen == newFileAction) {
    createNewFileIn(targetDir);
  } else if (chosen == newFolderAction) {
    createNewFolderIn(targetDir);
  } else if (chosen == renameAction && index.isValid()) {
    renameItem(index);
  } else if (chosen == deleteAction && index.isValid()) {
    deleteItem(index);
  } else if (chosen == revealAction) {
    revealInFileManager(targetDir);
  } else if (chosen == collapseAction) {
    collapseAll();
  } else if (chosen == refreshAction) {
    refresh();
  }
}

void ProjectExplorerWidget::createNewFile() {
  if (rootPath_.isEmpty()) {
    return;
  }
  createNewFileIn(targetDirectoryForIndex(treeView_->currentIndex()));
}

void ProjectExplorerWidget::createNewFolder() {
  if (rootPath_.isEmpty()) {
    return;
  }
  createNewFolderIn(targetDirectoryForIndex(treeView_->currentIndex()));
}

QString ProjectExplorerWidget::targetDirectoryForIndex(const QModelIndex &index) const {
  if (!index.isValid()) {
    return rootPath_;
  }
  QString path = model_->filePath(index);
  if (model_->isDir(index)) {
    return path;
  }
  return QFileInfo(path).absolutePath();
}

void ProjectExplorerWidget::createNewFileIn(const QString &dirPath) {
  showInlineCreate(dirPath, false);
}

void ProjectExplorerWidget::createNewFolderIn(const QString &dirPath) {
  showInlineCreate(dirPath, true);
}

void ProjectExplorerWidget::showInlineCreate(const QString &dirPath, bool isFolder) {
  if (dirPath.isEmpty() || !inlineCreateWidget_) return;

  inlineCreateDir_ = QDir::cleanPath(dirPath);
  inlineCreateIsFolder_ = isFolder;

  QIcon icon = isFolder
    ? style()->standardIcon(QStyle::SP_DirIcon)
    : style()->standardIcon(QStyle::SP_FileIcon);
  inlineCreateIcon_->setPixmap(icon.pixmap(14, 14));
  inlineCreateEdit_->clear();
  inlineCreateEdit_->setPlaceholderText(isFolder ? tr("New folder name...") : tr("New file name..."));

  int y = 2;
  int indentX = 8;
  QString cleanRoot = QDir::cleanPath(rootPath_);
  if (inlineCreateDir_.compare(cleanRoot, Qt::CaseInsensitive) != 0) {
    QModelIndex dirIdx = model_->index(inlineCreateDir_);
    if (dirIdx.isValid()) {
      treeView_->expand(dirIdx);
      treeView_->scrollTo(dirIdx);
      QRect r = treeView_->visualRect(dirIdx);
      if (r.isValid()) {
        y = r.bottom() + 1;
        indentX = r.left() + treeView_->indentation();
      }
    }
  }

  int rowH = 26;
  int availW = qMax(120, treeView_->viewport()->width() - indentX - 6);
  if (y + rowH > treeView_->viewport()->height()) {
    y = qMax(2, treeView_->viewport()->height() - rowH - 2);
  }
  inlineCreateWidget_->setGeometry(indentX, y, availW, rowH);
  inlineCreateWidget_->show();
  inlineCreateWidget_->raise();
  inlineCreateEdit_->setFocus(Qt::OtherFocusReason);
}

void ProjectExplorerWidget::cancelInlineCreate() {
  if (inlineCreateWidget_ && inlineCreateWidget_->isVisible()) {
    inlineCreateWidget_->hide();
    inlineCreateEdit_->clear();
  }
}

void ProjectExplorerWidget::commitInlineCreate() {
  QString name = inlineCreateEdit_->text().trimmed();
  QString dirPath = inlineCreateDir_;
  bool isFolder = inlineCreateIsFolder_;
  cancelInlineCreate();

  if (name.isEmpty() || dirPath.isEmpty()) {
    return;
  }

  if (isFolder) {
    QDir dir(dirPath);
    if (!dir.mkpath(name)) {
      QMessageBox::critical(this, QCoreApplication::applicationName(),
                            tr("Could not create folder \"%1\".").arg(name));
      return;
    }
    QModelIndex idx = model_->index(dir.filePath(name));
    if (idx.isValid()) {
      treeView_->expand(idx.parent());
      treeView_->setCurrentIndex(idx);
    }
    return;
  }

  QString fullPath = QDir(dirPath).filePath(name);
  if (QFileInfo::exists(fullPath)) {
    QMessageBox::warning(this, QCoreApplication::applicationName(),
                         tr("A file or folder named \"%1\" already exists.").arg(name));
    return;
  }

  QDir().mkpath(QFileInfo(fullPath).absolutePath());
  QFile file(fullPath);
  if (!file.open(QIODevice::WriteOnly)) {
    QMessageBox::critical(this, QCoreApplication::applicationName(),
                          tr("Could not create %1: %2.").arg(name, file.errorString()));
    return;
  }
  file.close();

  emit fileOpened(fullPath);
  selectFile(fullPath);
}

void ProjectExplorerWidget::moveItemToDirectory(const QString &srcPath, const QString &destDir) {
  QFileInfo srcInfo(srcPath);
  QFileInfo destDirInfo(destDir);
  if (!srcInfo.exists() || !destDirInfo.exists() || !destDirInfo.isDir()) {
    return;
  }

  QString cleanSrc = QDir::cleanPath(srcInfo.absoluteFilePath());
  QString cleanDestDir = QDir::cleanPath(destDirInfo.absoluteFilePath());
  QString cleanSrcParent = QDir::cleanPath(srcInfo.absolutePath());

  if (cleanSrcParent.compare(cleanDestDir, Qt::CaseInsensitive) == 0) {
    return; // Already in target directory
  }

  // Prevent moving a folder into itself or its own descendant.
  if (srcInfo.isDir() &&
      (cleanDestDir.compare(cleanSrc, Qt::CaseInsensitive) == 0 ||
       cleanDestDir.startsWith(cleanSrc + "/", Qt::CaseInsensitive))) {
    emit statusMessageRequested(tr("Cannot move a folder into itself."));
    return;
  }

  QString destPath = QDir::cleanPath(QDir(cleanDestDir).filePath(srcInfo.fileName()));
  if (QFileInfo::exists(destPath)) {
    QMessageBox::warning(this, QCoreApplication::applicationName(),
                         tr("A file or folder named \"%1\" already exists in \"%2\".")
                           .arg(srcInfo.fileName(), destDirInfo.fileName()));
    return;
  }

  if (!QDir().rename(cleanSrc, destPath)) {
    QMessageBox::critical(this, QCoreApplication::applicationName(),
                          tr("Could not move \"%1\" to \"%2\".").arg(srcInfo.fileName(), destDirInfo.fileName()));
    return;
  }

  emit fileRenamed(cleanSrc, destPath);
  emit statusMessageRequested(tr("Moved %1 to %2").arg(srcInfo.fileName(), destDirInfo.fileName()));
  selectFile(destPath);
}

void ProjectExplorerWidget::renameItem(const QModelIndex &index) {
  QString oldPath = model_->filePath(index);
  QFileInfo info(oldPath);

  bool ok = false;
  QString newName = QInputDialog::getText(
    this,
    tr("Rename"),
    tr("New name:"),
    QLineEdit::Normal,
    info.fileName(),
    &ok).trimmed();

  if (!ok || newName.isEmpty() || newName == info.fileName()) {
    return;
  }

  QString newPath = info.dir().filePath(newName);
  if (QFileInfo::exists(newPath)) {
    QMessageBox::warning(this, QCoreApplication::applicationName(),
                         tr("A file or folder named \"%1\" already exists.").arg(newName));
    return;
  }

  if (!QFile::rename(oldPath, newPath)) {
    QMessageBox::critical(this, QCoreApplication::applicationName(),
                          tr("Could not rename \"%1\" to \"%2\".").arg(info.fileName(), newName));
    return;
  }

  emit fileRenamed(oldPath, newPath);
}

void ProjectExplorerWidget::deleteItem(const QModelIndex &index) {
  QString path = model_->filePath(index);
  QFileInfo info(path);
  bool isDir = info.isDir();

  QString message = isDir
    ? tr("Are you sure you want to permanently delete the folder \"%1\" and all its contents?").arg(info.fileName())
    : tr("Are you sure you want to permanently delete \"%1\"?").arg(info.fileName());

  int result = QMessageBox::question(
    this,
    QCoreApplication::applicationName(),
    message,
    QMessageBox::Yes | QMessageBox::No,
    QMessageBox::No);

  if (result != QMessageBox::Yes) {
    return;
  }

  bool removed = isDir ? QDir(path).removeRecursively() : QFile::remove(path);
  if (!removed) {
    QMessageBox::critical(this, QCoreApplication::applicationName(),
                          tr("Could not delete \"%1\".").arg(info.fileName()));
    return;
  }

  emit fileDeleted(path);
}

void ProjectExplorerWidget::revealInFileManager(const QString &path) {
  QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

void ProjectExplorerWidget::updateHeaderButtons() {
  bool open = hasOpenFolder();
  newFileButton_->setVisible(open);
  newFolderButton_->setVisible(open);
  collapseAllButton_->setVisible(open);
  refreshButton_->setVisible(open);
}
