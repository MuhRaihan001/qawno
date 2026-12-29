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

#ifndef THEME_H
#define THEME_H

#include <QColor>
#include <QPalette>
#include <QSettings>
#include <QString>

enum class AppTheme {
  NativeLight = 0,
  NativeDark = 1,
  QawnoModern = 2
};

struct ModernPaletteTokens {
  static constexpr const char* MainBg        = "#17191F";
  static constexpr const char* SidebarBg     = "#20232B";
  static constexpr const char* ElevatedBg    = "#292D37";
  static constexpr const char* Border        = "#343A46";
  static constexpr const char* TextPrimary   = "#D9DEE8";
  static constexpr const char* TextSecondary = "#929BAA";
  static constexpr const char* TextMuted     = "#697384";
  static constexpr const char* Accent        = "#8B9CF7";
  static constexpr const char* AccentHover   = "#A4B1FF";
  static constexpr const char* Success       = "#55C4B0";
  static constexpr const char* Warning       = "#E6B566";
  static constexpr const char* Error         = "#E47777";
};

class Theme {
 public:
  static AppTheme loadFromSettings(const QSettings &settings);
  static void saveToSettings(QSettings &settings, AppTheme theme);
  static QString toString(AppTheme theme);
  static AppTheme fromString(const QString &name, bool fallbackDarkMode = false);

  static bool isDark(AppTheme theme) {
    return theme == AppTheme::NativeDark || theme == AppTheme::QawnoModern;
  }

  static QPalette buildPalette(AppTheme theme, const QPalette &defaultPalette);
  static QString applicationStyleSheet(AppTheme theme);
  static QString activityBarStyleSheet(AppTheme theme);
  static QString outputHeaderStyleSheet(AppTheme theme);
  static QString projectExplorerStyleSheet(AppTheme theme);
  static QString searchPanelStyleSheet(AppTheme theme);
  static QString gitPanelStyleSheet(AppTheme theme);
  static QString quickOpenStyleSheet(AppTheme theme);
  static QString paramHintStyleSheet(AppTheme theme);
  static QString completionPopupStyleSheet(AppTheme theme);
};

#endif // THEME_H
