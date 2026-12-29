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

#include "Theme.h"

AppTheme Theme::loadFromSettings(const QSettings &settings) {
  bool legacyDark = settings.value("DarkMode", false).toBool();
  if (settings.contains("Theme")) {
    return fromString(settings.value("Theme").toString(), legacyDark);
  }
  return legacyDark ? AppTheme::NativeDark : AppTheme::NativeLight;
}

void Theme::saveToSettings(QSettings &settings, AppTheme theme) {
  settings.setValue("Theme", toString(theme));
  // Keep legacy DarkMode setting in sync for backward compatibility.
  settings.setValue("DarkMode", isDark(theme));
}

QString Theme::toString(AppTheme theme) {
  switch (theme) {
  case AppTheme::NativeDark:
    return QStringLiteral("NativeDark");
  case AppTheme::QawnoModern:
    return QStringLiteral("QawnoModern");
  case AppTheme::NativeLight:
  default:
    return QStringLiteral("NativeLight");
  }
}

AppTheme Theme::fromString(const QString &name, bool fallbackDarkMode) {
  if (name.compare(QStringLiteral("QawnoModern"), Qt::CaseInsensitive) == 0) {
    return AppTheme::QawnoModern;
  }
  if (name.compare(QStringLiteral("NativeDark"), Qt::CaseInsensitive) == 0) {
    return AppTheme::NativeDark;
  }
  if (name.compare(QStringLiteral("NativeLight"), Qt::CaseInsensitive) == 0) {
    return AppTheme::NativeLight;
  }
  return fallbackDarkMode ? AppTheme::NativeDark : AppTheme::NativeLight;
}

QPalette Theme::buildPalette(AppTheme theme, const QPalette &defaultPalette) {
  if (theme == AppTheme::NativeLight) {
    return defaultPalette;
  }

  if (theme == AppTheme::NativeDark) {
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Window, QColor(0x21252B));
    darkPalette.setColor(QPalette::WindowText, QColor(0xCCCCCC));
    darkPalette.setColor(QPalette::Base, QColor(0x282C34));
    darkPalette.setColor(QPalette::AlternateBase, QColor(0x21252B));
    darkPalette.setColor(QPalette::ToolTipBase, QColor(0x252526));
    darkPalette.setColor(QPalette::ToolTipText, QColor(0xCCCCCC));
    darkPalette.setColor(QPalette::Text, QColor(0xCCCCCC));
    darkPalette.setColor(QPalette::Button, QColor(0x2C313A));
    darkPalette.setColor(QPalette::ButtonText, QColor(0xCCCCCC));
    darkPalette.setColor(QPalette::BrightText, Qt::red);
    darkPalette.setColor(QPalette::Link, QColor(0x4FC1FF));
    darkPalette.setColor(QPalette::Highlight, QColor(0x324054));
    darkPalette.setColor(QPalette::HighlightedText, Qt::white);
    return darkPalette;
  }

  // Qawno Modern palette (Linux-inspired: GNOME Builder / Zed / KDE Kate)
  QPalette modernPalette;
  modernPalette.setColor(QPalette::Window, QColor(ModernPaletteTokens::SidebarBg));
  modernPalette.setColor(QPalette::WindowText, QColor(ModernPaletteTokens::TextPrimary));
  modernPalette.setColor(QPalette::Base, QColor(ModernPaletteTokens::MainBg));
  modernPalette.setColor(QPalette::AlternateBase, QColor(ModernPaletteTokens::SidebarBg));
  modernPalette.setColor(QPalette::ToolTipBase, QColor(ModernPaletteTokens::ElevatedBg));
  modernPalette.setColor(QPalette::ToolTipText, QColor(ModernPaletteTokens::TextPrimary));
  modernPalette.setColor(QPalette::Text, QColor(ModernPaletteTokens::TextPrimary));
  modernPalette.setColor(QPalette::Button, QColor(ModernPaletteTokens::ElevatedBg));
  modernPalette.setColor(QPalette::ButtonText, QColor(ModernPaletteTokens::TextPrimary));
  modernPalette.setColor(QPalette::BrightText, QColor(ModernPaletteTokens::Error));
  modernPalette.setColor(QPalette::Link, QColor(ModernPaletteTokens::Accent));
  modernPalette.setColor(QPalette::Highlight, QColor(0x303854));
  modernPalette.setColor(QPalette::HighlightedText, QColor(ModernPaletteTokens::TextPrimary));
  modernPalette.setColor(QPalette::Disabled, QPalette::Text, QColor(ModernPaletteTokens::TextMuted));
  modernPalette.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(ModernPaletteTokens::TextMuted));
  modernPalette.setColor(QPalette::Disabled, QPalette::WindowText, QColor(ModernPaletteTokens::TextMuted));
  return modernPalette;
}

QString Theme::applicationStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeLight) {
    return QString();
  }

  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
      "QMainWindow, QDialog, QMessageBox { background-color: #21252B; color: #CCCCCC; }"
      "QMenuBar { background-color: #181A1F; color: #CCCCCC; border-bottom: 1px solid #121418; }"
      "QMenuBar::item { background: transparent; padding: 4px 8px; }"
      "QMenuBar::item:selected { background-color: #2C313A; color: #FFFFFF; }"
      "QMenu { background-color: #21252B; color: #CCCCCC; border: 1px solid #3A3F4B; }"
      "QMenu::item { padding: 5px 24px 5px 12px; }"
      "QMenu::item:selected { background-color: #094771; color: #FFFFFF; }"
      "QMenu::separator { height: 1px; background: #333842; margin: 4px 0px; }"
      "QStatusBar { background-color: #181A1F; color: #9DA5B4; border-top: 1px solid #121418; }"
      "QStatusBar QLabel { color: #9DA5B4; }"
      "QTabWidget::pane { border: none; background-color: #282C34; }"
      "QTabBar { background-color: #21252B; }"
      "QTabBar::tab { background-color: #21252B; color: #9DA5B4; border: none; border-right: 1px solid #181A1F; padding: 6px 12px; }"
      "QTabBar::tab:selected { background-color: #282C34; color: #FFFFFF; border-top: 2px solid #007ACC; }"
      "QTabBar::tab:hover:!selected { background-color: #2C313A; color: #CCCCCC; }"
      "QSplitter::handle { background-color: #181A1F; }"
      "QSplitter::handle:horizontal { width: 2px; }"
      "QSplitter::handle:vertical { height: 2px; }"
      "QListWidget { background-color: #21252B; color: #CCCCCC; border: 1px solid #333842; outline: 0; }"
      "QListWidget::item:selected { background-color: #324054; color: #FFFFFF; }"
      "QListWidget::item:hover:!selected { background-color: #2C313A; }"
      "OutputWidget { background-color: #1E2227; color: #CCCCCC; border: none; }"
      "QToolTip { background-color: #252526; color: #CCCCCC; border: 1px solid #454545; padding: 3px 6px; }"
      "QScrollBar:vertical { background: #21252B; width: 10px; margin: 0px; }"
      "QScrollBar::handle:vertical { background: #3E4451; min-height: 24px; border-radius: 3px; }"
      "QScrollBar::handle:vertical:hover { background: #4E5666; }"
      "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
      "QScrollBar:horizontal { background: #21252B; height: 10px; margin: 0px; }"
      "QScrollBar::handle:horizontal { background: #3E4451; min-width: 24px; border-radius: 3px; }"
      "QScrollBar::handle:horizontal:hover { background: #4E5666; }"
      "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }"
    );
  }

  // Qawno Modern — minimalist Linux developer environment
  return QStringLiteral(
    "QMainWindow, QDialog, QMessageBox {"
    "  background-color: #20232B;"
    "  color: #D9DEE8;"
    "}"
    "QWidget#outerWidget, QWidget#centralWidget {"
    "  background-color: #17191F;"
    "}"
    /* Menu Bar */
    "QMenuBar {"
    "  background-color: #20232B;"
    "  color: #929BAA;"
    "  border-bottom: 1px solid #343A46;"
    "  padding: 2px 4px;"
    "  spacing: 2px;"
    "}"
    "QMenuBar::item {"
    "  background: transparent;"
    "  padding: 4px 9px;"
    "  border-radius: 3px;"
    "}"
    "QMenuBar::item:selected, QMenuBar::item:pressed {"
    "  background-color: #292D37;"
    "  color: #D9DEE8;"
    "}"
    /* Context & Dropdown Menus */
    "QMenu {"
    "  background-color: #20232B;"
    "  color: #D9DEE8;"
    "  border: 1px solid #343A46;"
    "  padding: 4px;"
    "}"
    "QMenu::item {"
    "  padding: 5px 28px 5px 24px;"
    "  border-radius: 3px;"
    "}"
    "QMenu::item:selected {"
    "  background-color: #292D37;"
    "  color: #FFFFFF;"
    "}"
    "QMenu::item:disabled {"
    "  color: #697384;"
    "}"
    "QMenu::separator {"
    "  height: 1px;"
    "  background: #343A46;"
    "  margin: 4px 6px;"
    "}"
    "QMenu::indicator {"
    "  width: 14px;"
    "  height: 14px;"
    "  left: 6px;"
    "}"
    /* Status Bar */
    "QStatusBar {"
    "  background-color: #20232B;"
    "  color: #929BAA;"
    "  border-top: 1px solid #343A46;"
    "  min-height: 22px;"
    "  padding-left: 6px;"
    "}"
    "QStatusBar::item { border: none; }"
    "QStatusBar QLabel { color: #929BAA; }"
    /* Editor Tabs — compact Zed-inspired */
    "QTabWidget::pane {"
    "  border: none;"
    "  background-color: #17191F;"
    "}"
    "QTabWidget::tab-bar {"
    "  alignment: left;"
    "}"
    "QTabBar {"
    "  background-color: #20232B;"
    "  qproperty-drawBase: 0;"
    "}"
    "QTabBar::tab {"
    "  background-color: #20232B;"
    "  color: #929BAA;"
    "  border: none;"
    "  border-right: 1px solid #343A46;"
    "  border-bottom: 1px solid #343A46;"
    "  border-top: 2px solid transparent;"
    "  padding: 6px 12px;"
    "  min-height: 18px;"
    "}"
    "QTabBar::tab:selected {"
    "  background-color: #17191F;"
    "  color: #D9DEE8;"
    "  border-top: 2px solid #8B9CF7;"
    "  border-bottom: 1px solid #17191F;"
    "}"
    "QTabBar::tab:hover:!selected {"
    "  background-color: #292D37;"
    "  color: #D9DEE8;"
    "}"
    "QTabBar::close-button {"
    "  subcontrol-position: right;"
    "  margin: 2px;"
    "}"
    /* Splitters — crisp 1px separators */
    "QSplitter::handle {"
    "  background-color: #343A46;"
    "}"
    "QSplitter::handle:horizontal { width: 1px; }"
    "QSplitter::handle:vertical { height: 1px; }"
    "QSplitter::handle:hover {"
    "  background-color: #8B9CF7;"
    "}"
    /* Editor surface */
    "EditorWidget {"
    "  background-color: #17191F;"
    "  color: #D9DEE8;"
    "  border: none;"
    "  selection-background-color: #303854;"
    "  selection-color: #D9DEE8;"
    "}"
    /* Function / Native List */
    "QListWidget#functions {"
    "  background-color: #20232B;"
    "  color: #D9DEE8;"
    "  border: none;"
    "  outline: 0;"
    "  padding: 2px 0px;"
    "}"
    "QListWidget#functions::item {"
    "  padding: 3px 10px;"
    "  border-radius: 2px;"
    "}"
    "QListWidget#functions::item:hover:!selected {"
    "  background-color: #292D37;"
    "}"
    "QListWidget#functions::item:selected {"
    "  background-color: #2E3446;"
    "  color: #FFFFFF;"
    "  border-left: 2px solid #8B9CF7;"
    "}"
    "QListWidget#functions::item:disabled {"
    "  color: #929BAA;"
    "}"
    /* Generic ListWidget (e.g. dialogs) */
    "QListWidget {"
    "  background-color: #20232B;"
    "  color: #D9DEE8;"
    "  border: 1px solid #343A46;"
    "  outline: 0;"
    "}"
    "QListWidget::item:selected {"
    "  background-color: #2E3446;"
    "  color: #FFFFFF;"
    "}"
    "QListWidget::item:hover:!selected {"
    "  background-color: #292D37;"
    "}"
    /* Output Panel */
    "OutputWidget {"
    "  background-color: #17191F;"
    "  color: #D9DEE8;"
    "  border: none;"
    "  padding: 4px 8px;"
    "  selection-background-color: #303854;"
    "  selection-color: #D9DEE8;"
    "}"
    /* Dialog Controls */
    "QDialog QLabel, QMessageBox QLabel {"
    "  color: #D9DEE8;"
    "}"
    "QLineEdit, QSpinBox, QComboBox {"
    "  background-color: #17191F;"
    "  color: #D9DEE8;"
    "  border: 1px solid #343A46;"
    "  border-radius: 3px;"
    "  padding: 4px 8px;"
    "  selection-background-color: #303854;"
    "}"
    "QLineEdit:focus, QSpinBox:focus, QComboBox:focus {"
    "  border: 1px solid #8B9CF7;"
    "}"
    "QComboBox::drop-down {"
    "  border: none;"
    "  width: 20px;"
    "}"
    "QComboBox QAbstractItemView {"
    "  background-color: #20232B;"
    "  color: #D9DEE8;"
    "  border: 1px solid #343A46;"
    "  selection-background-color: #292D37;"
    "}"
    "QPushButton {"
    "  background-color: #292D37;"
    "  color: #D9DEE8;"
    "  border: 1px solid #343A46;"
    "  border-radius: 3px;"
    "  padding: 5px 14px;"
    "}"
    "QPushButton:hover {"
    "  background-color: #323744;"
    "  border-color: #8B9CF7;"
    "}"
    "QPushButton:pressed {"
    "  background-color: #232730;"
    "}"
    "QPushButton:default {"
    "  background-color: #8B9CF7;"
    "  color: #17191F;"
    "  border: 1px solid #8B9CF7;"
    "  font-weight: 600;"
    "}"
    "QPushButton:default:hover {"
    "  background-color: #A4B1FF;"
    "  border-color: #A4B1FF;"
    "}"
    "QPushButton:disabled {"
    "  background-color: #20232B;"
    "  color: #697384;"
    "  border-color: #292D37;"
    "}"
    "QCheckBox, QRadioButton {"
    "  color: #D9DEE8;"
    "  spacing: 6px;"
    "}"
    "QGroupBox {"
    "  color: #929BAA;"
    "  border: 1px solid #343A46;"
    "  border-radius: 3px;"
    "  margin-top: 8px;"
    "  padding-top: 8px;"
    "}"
    "QGroupBox::title {"
    "  subcontrol-origin: margin;"
    "  left: 8px;"
    "  padding: 0 4px;"
    "}"
    /* Tooltips */
    "QToolTip {"
    "  background-color: #292D37;"
    "  color: #D9DEE8;"
    "  border: 1px solid #343A46;"
    "  padding: 4px 8px;"
    "}"
    /* Minimal Scrollbars */
    "QScrollBar:vertical {"
    "  background: transparent;"
    "  width: 9px;"
    "  margin: 0px;"
    "}"
    "QScrollBar::handle:vertical {"
    "  background: #343A46;"
    "  min-height: 28px;"
    "  border-radius: 4px;"
    "  margin: 2px;"
    "}"
    "QScrollBar::handle:vertical:hover {"
    "  background: #4B5366;"
    "}"
    "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }"
    "QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }"
    "QScrollBar:horizontal {"
    "  background: transparent;"
    "  height: 9px;"
    "  margin: 0px;"
    "}"
    "QScrollBar::handle:horizontal {"
    "  background: #343A46;"
    "  min-width: 28px;"
    "  border-radius: 4px;"
    "  margin: 2px;"
    "}"
    "QScrollBar::handle:horizontal:hover {"
    "  background: #4B5366;"
    "}"
    "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }"
    "QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }"
  );
}

QString Theme::activityBarStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
      "#activityBar { background-color: #181A1F; border-right: 1px solid #121418; }"
      "#activityBar QToolButton { background: transparent; border: none; border-left: 2px solid transparent; padding: 6px; }"
      "#activityBar QToolButton:hover { background-color: #252930; }"
      "#activityBar QToolButton:checked { background-color: #21252B; border-left: 2px solid #007ACC; }"
    );
  }
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "#activityBar {"
      "  background-color: #17191F;"
      "  border-right: 1px solid #343A46;"
      "}"
      "#activityBar QToolButton {"
      "  background: transparent;"
      "  border: none;"
      "  border-left: 2px solid transparent;"
      "  padding: 6px;"
      "  margin: 1px 0px;"
      "}"
      "#activityBar QToolButton:hover {"
      "  background-color: #20232B;"
      "}"
      "#activityBar QToolButton:checked {"
      "  background-color: #292D37;"
      "  border-left: 2px solid #8B9CF7;"
      "}"
    );
  }
  return QStringLiteral(
    "#activityBar { background-color: #E4E4E4; border-right: 1px solid #D0D0D0; }"
    "#activityBar QToolButton { background: transparent; border: none; border-left: 2px solid transparent; padding: 6px; }"
    "#activityBar QToolButton:hover { background-color: #D8D8D8; }"
    "#activityBar QToolButton:checked { background-color: #F3F3F3; border-left: 2px solid #007ACC; }"
  );
}

QString Theme::outputHeaderStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
      "#outputHeader { background-color: #21252B; border-top: 1px solid #181A1F; border-bottom: 1px solid #181A1F; }"
      "#outputHeader QLabel { color: #BBBBBB; }"
      "#outputHeader QToolButton { color: #BBBBBB; background: transparent; border: none; padding: 2px 6px; border-radius: 3px; }"
      "#outputHeader QToolButton:hover { background-color: #2C313A; color: #FFFFFF; }"
    );
  }
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "#outputHeader {"
      "  background-color: #20232B;"
      "  border-top: 1px solid #343A46;"
      "  border-bottom: 1px solid #343A46;"
      "  min-height: 26px;"
      "}"
      "#outputHeader QLabel {"
      "  color: #929BAA;"
      "  letter-spacing: 0.6px;"
      "}"
      "#outputHeader QToolButton {"
      "  color: #929BAA;"
      "  background: transparent;"
      "  border: none;"
      "  padding: 2px 7px;"
      "  border-radius: 3px;"
      "}"
      "#outputHeader QToolButton:hover {"
      "  background-color: #292D37;"
      "  color: #D9DEE8;"
      "}"
    );
  }
  return QStringLiteral(
    "#outputHeader { background-color: #F3F3F3; border-top: 1px solid #D8D8D8; border-bottom: 1px solid #E0E0E0; }"
    "#outputHeader QLabel { color: #444444; }"
    "#outputHeader QToolButton { color: #444444; background: transparent; border: none; padding: 2px 6px; border-radius: 3px; }"
    "#outputHeader QToolButton:hover { background-color: #E0E0E0; color: #000000; }"
  );
}

QString Theme::projectExplorerStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
      "ProjectExplorerWidget { background-color: #21252B; color: #CCCCCC; }"
      "#explorerHeader { background-color: #21252B; border-bottom: 1px solid #181A1F; }"
      "#explorerHeader QLabel { color: #BBBBBB; }"
      "#explorerHeader QToolButton { background: transparent; border: none; padding: 2px; border-radius: 3px; }"
      "#explorerHeader QToolButton:hover { background-color: #2C313A; }"
      "QTreeView { background-color: #21252B; color: #CCCCCC; border: none; outline: 0; }"
      "QTreeView::item { padding: 2px 0px; }"
      "QTreeView::item:hover { background-color: #2C313A; }"
      "QTreeView::item:selected { background-color: #324054; color: #FFFFFF; }"
      "QLabel { color: #BBBBBB; }"
      "QPushButton { background-color: #2C5282; color: #FFFFFF; border: none; padding: 6px 12px; border-radius: 2px; }"
      "QPushButton:hover { background-color: #31629B; }"
    );
  }
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "ProjectExplorerWidget { background-color: #20232B; color: #D9DEE8; }"
      "#explorerHeader { background-color: #20232B; border-bottom: 1px solid #343A46; min-height: 28px; }"
      "#explorerHeader QLabel { color: #929BAA; letter-spacing: 0.5px; }"
      "#explorerHeader QToolButton { background: transparent; border: none; padding: 3px; border-radius: 3px; color: #929BAA; }"
      "#explorerHeader QToolButton:hover { background-color: #292D37; color: #D9DEE8; }"
      "QTreeView { background-color: #20232B; color: #D9DEE8; border: none; outline: 0; show-decoration-selected: 1; }"
      "QTreeView::item { padding: 3px 4px; border-radius: 2px; }"
      "QTreeView::item:hover:!selected { background-color: #292D37; }"
      "QTreeView::item:selected { background-color: #2E3446; color: #FFFFFF; }"
      "QLabel { color: #929BAA; }"
      "QPushButton { background-color: #8B9CF7; color: #17191F; border: none; padding: 6px 14px; border-radius: 3px; font-weight: 600; }"
      "QPushButton:hover { background-color: #A4B1FF; }"
    );
  }
  return QStringLiteral(
    "ProjectExplorerWidget { background-color: #F3F3F3; color: #333333; }"
    "#explorerHeader { background-color: #F3F3F3; border-bottom: 1px solid #E0E0E0; }"
    "#explorerHeader QLabel { color: #444444; }"
    "#explorerHeader QToolButton { background: transparent; border: none; padding: 2px; border-radius: 3px; }"
    "#explorerHeader QToolButton:hover { background-color: #E0E0E0; }"
    "QTreeView { background-color: #F3F3F3; color: #333333; border: none; outline: 0; }"
    "QTreeView::item { padding: 2px 0px; }"
    "QTreeView::item:hover { background-color: #E8E8E8; }"
    "QTreeView::item:selected { background-color: #CCE8FF; color: #000000; }"
    "QLabel { color: #444444; }"
  );
}

QString Theme::searchPanelStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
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
  }
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "SearchPanelWidget { background-color: #20232B; color: #D9DEE8; }"
      "#searchHeader { background-color: #20232B; border-bottom: 1px solid #343A46; min-height: 28px; }"
      "#searchHeader QLabel { color: #929BAA; letter-spacing: 0.5px; }"
      "QLabel { color: #929BAA; }"
      "QLineEdit { background-color: #17191F; color: #D9DEE8; border: 1px solid #343A46; padding: 4px 8px; border-radius: 3px; }"
      "QLineEdit:focus { border: 1px solid #8B9CF7; }"
      "QToolButton { color: #929BAA; background: transparent; border: 1px solid transparent; padding: 2px 5px; border-radius: 3px; }"
      "QToolButton:hover { background-color: #292D37; color: #D9DEE8; }"
      "QToolButton:checked { background-color: #2E3446; color: #8B9CF7; border: 1px solid #8B9CF7; }"
      "QTreeWidget { background-color: #20232B; color: #D9DEE8; border: none; outline: 0; }"
      "QTreeWidget::item { padding: 3px 4px; border-radius: 2px; }"
      "QTreeWidget::item:hover:!selected { background-color: #292D37; }"
      "QTreeWidget::item:selected { background-color: #2E3446; color: #FFFFFF; }"
    );
  }
  return QStringLiteral(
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

QString Theme::gitPanelStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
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
  }
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "GitPanelWidget { background-color: #20232B; color: #D9DEE8; }"
      "#gitHeader { background-color: #20232B; border-bottom: 1px solid #343A46; min-height: 28px; }"
      "#gitHeader QLabel { color: #929BAA; letter-spacing: 0.5px; }"
      "#branchButton { background-color: #292D37; color: #D9DEE8; border: 1px solid #343A46; padding: 2px 8px; border-radius: 3px; font-size: 11px; }"
      "#branchButton:hover { background-color: #323744; border-color: #8B9CF7; color: #FFFFFF; }"
      "QLabel { color: #929BAA; }"
      "QPlainTextEdit { background-color: #17191F; color: #D9DEE8; border: 1px solid #343A46; border-radius: 3px; padding: 4px 6px; }"
      "QPlainTextEdit:focus { border: 1px solid #8B9CF7; }"
      "QPushButton { background-color: #8B9CF7; color: #17191F; border: none; padding: 5px 12px; border-radius: 3px; font-weight: 600; }"
      "QPushButton:hover { background-color: #A4B1FF; }"
      "QPushButton:disabled { background-color: #292D37; color: #697384; }"
      "QToolButton { color: #929BAA; background: transparent; border: none; padding: 2px 5px; border-radius: 3px; }"
      "QToolButton:hover { background-color: #292D37; color: #D9DEE8; }"
      "QTreeWidget { background-color: #20232B; color: #D9DEE8; border: none; outline: 0; }"
      "QTreeWidget::item { padding: 3px 4px; border-radius: 2px; }"
      "QTreeWidget::item:hover:!selected { background-color: #292D37; }"
      "QTreeWidget::item:selected { background-color: #2E3446; color: #FFFFFF; }"
    );
  }
  return QStringLiteral(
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

QString Theme::quickOpenStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
      "#quickOpenDialog { background-color: #252526; border: 1px solid #3C3C3C; border-radius: 5px; }"
      "#quickOpenInput { background-color: #1E1E1E; color: #E0E0E0; border: 1px solid #007ACC; border-radius: 3px; padding: 6px 8px; font-size: 13px; }"
      "#quickOpenList { background-color: #252526; color: #CCCCCC; outline: 0; font-size: 12px; }"
      "#quickOpenList::item { padding: 5px 8px; border-radius: 3px; }"
      "#quickOpenList::item:selected { background-color: #094771; color: #FFFFFF; }"
      "#quickOpenList::item:hover:!selected { background-color: #2A2D2E; }"
    );
  }
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "#quickOpenDialog { background-color: #20232B; border: 1px solid #343A46; border-radius: 4px; }"
      "#quickOpenInput { background-color: #17191F; color: #D9DEE8; border: 1px solid #8B9CF7; border-radius: 3px; padding: 6px 10px; font-size: 13px; }"
      "#quickOpenList { background-color: #20232B; color: #D9DEE8; outline: 0; font-size: 12px; }"
      "#quickOpenList::item { padding: 6px 10px; border-radius: 3px; }"
      "#quickOpenList::item:selected { background-color: #2E3446; color: #FFFFFF; border-left: 2px solid #8B9CF7; }"
      "#quickOpenList::item:hover:!selected { background-color: #292D37; }"
    );
  }
  return QStringLiteral(
    "#quickOpenDialog { background-color: #FFFFFF; border: 1px solid #C8C8C8; border-radius: 5px; }"
    "#quickOpenInput { background-color: #FFFFFF; color: #222222; border: 1px solid #007ACC; border-radius: 3px; padding: 6px 8px; font-size: 13px; }"
    "#quickOpenList { background-color: #FFFFFF; color: #222222; outline: 0; font-size: 12px; }"
    "#quickOpenList::item { padding: 5px 8px; border-radius: 3px; }"
    "#quickOpenList::item:selected { background-color: #CCE8FF; color: #000000; }"
    "#quickOpenList::item:hover:!selected { background-color: #F0F0F0; }"
  );
}

QString Theme::paramHintStyleSheet(AppTheme theme) {
  if (theme == AppTheme::NativeDark) {
    return QStringLiteral(
      "QLabel { background-color: #252526; color: #CCCCCC; border: 1px solid #454545; padding: 3px 7px; border-radius: 3px; }"
    );
  }
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "QLabel { background-color: #292D37; color: #D9DEE8; border: 1px solid #343A46; padding: 4px 8px; border-radius: 3px; }"
    );
  }
  return QStringLiteral(
    "QLabel { background-color: #F3F3F3; color: #222222; border: 1px solid #C8C8C8; padding: 3px 7px; border-radius: 3px; }"
  );
}

QString Theme::completionPopupStyleSheet(AppTheme theme) {
  if (theme == AppTheme::QawnoModern) {
    return QStringLiteral(
      "QListWidget { background-color: #20232B; color: #D9DEE8; border: 1px solid #343A46; outline: 0; padding: 2px; }"
      "QListWidget::item { padding: 3px 8px; border-radius: 2px; }"
      "QListWidget::item:selected { background-color: #2E3446; color: #FFFFFF; }"
      "QListWidget::item:hover:!selected { background-color: #292D37; }"
    );
  }
  return QString();
}
