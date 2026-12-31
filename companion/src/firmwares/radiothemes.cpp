/*
 * Copyright (C) EdgeTX
 *
 * Based on code named
 *   opentx - https://github.com/opentx/opentx
 *   th9x - http://code.google.com/p/th9x
 *   er9x - http://code.google.com/p/er9x
 *   gruvin9x - http://code.google.com/p/gruvin9x
 *
 * License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include "radiothemes.h"
#include "generalsettings.h"
#include "screendefinitions.h"

#include <yaml-cpp/yaml.h>

#include <QDir>
#include <QRegularExpression>

// based on radio/src/gui/colorlcd/themes/theme_manager.cpp

static const char * const colorKeys[] = {
  "PRIMARY1", "PRIMARY2", "PRIMARY3", "SECONDARY1", "SECONDARY2", "SECONDARY3",
  "FOCUS", "EDIT", "ACTIVE", "WARNING", "DISABLED", "QM_BG", "QM_FG",
};

static QRgb parseColor(const QString & text)
{
  static const QRegularExpression hex("^0[xX]([0-9a-fA-F]{1,6})$");
  static const QRegularExpression rgb("^RGB\\( *([0-9a-fA-FxX]+), *([0-9a-fA-FxX]+), *([0-9a-fA-FxX]+) *\\)$");

  QRegularExpressionMatch match = hex.match(text);
  if (match.hasMatch())
    return 0xFF000000 | match.captured(1).toUInt(nullptr, 16);

  match = rgb.match(text);
  if (match.hasMatch())
    return qRgb(match.captured(1).toInt(nullptr, 0), match.captured(2).toInt(nullptr, 0), match.captured(3).toInt(nullptr, 0));

  return qRgb(0, 0, 0);
}

static QString scalar(const YAML::Node & node)
{
  return node && node.IsScalar() ? QString::fromStdString(node.Scalar()) : QString();
}

RadioTheme RadioTheme::builtIn()
{
  return { "EdgeTX Default", "EdgeTX Team", "Default EdgeTX Color Scheme", "", ScreenDefinitions::defaultThemeColors() };
}

QString RadioTheme::background(const QString & sdPath, const QSize & lcd) const
{
  QStringList files;
  if (!folder.isEmpty())
    files << QString("%1/background_%2x%3.png").arg(folder).arg(lcd.width()).arg(lcd.height()) << folder + "/background.png";
  if (!sdPath.isEmpty())
    files << sdPath + "/THEMES/EdgeTX/background.png";

  for (const QString & file : files) {
    if (QFile::exists(file))
      return file;
  }
  return QString();
}

bool RadioTheme::read(const QString & file, RadioTheme & theme)
{
  QFile f(file);
  if (!f.open(QFile::ReadOnly))
    return false;

  try {
    const YAML::Node node = YAML::Load(f.readAll().toStdString());
    if (!node.IsMap())
      return false;

    const YAML::Node summary = node["summary"];
    if (summary && summary.IsMap()) {
      theme.name = QString::fromUtf8(scalar(summary["name"]).toUtf8().left(SELECTED_THEME_NAME_LEN));
      theme.author = scalar(summary["author"]);
      theme.info = scalar(summary["info"]);
    }

    theme.colors = ScreenDefinitions::defaultThemeColors();
    const YAML::Node colors = node["colors"];
    if (colors && colors.IsMap()) {
      for (int i = 0; i < theme.colors.size(); i++) {
        const YAML::Node color = colors[colorKeys[i]];
        if (color && color.IsScalar())
          theme.colors[i] = parseColor(scalar(color));
      }
    }
  } catch (const YAML::Exception & e) {
    return false;
  }

  theme.folder = QFileInfo(file).absolutePath();
  return !theme.name.isEmpty();
}

QVector<RadioTheme> RadioTheme::list(const QString & sdPath)
{
  QVector<RadioTheme> themes;

  if (!sdPath.isEmpty()) {
    const QDir dir(sdPath + "/THEMES");
    for (const QString & name : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
      RadioTheme theme;
      if (!name.startsWith('.') && read(dir.filePath(name + "/theme.yml"), theme))
        themes << theme;
    }
    std::sort(themes.begin(), themes.end(), [](const RadioTheme & a, const RadioTheme & b) { return a.name < b.name; });
  }

  themes.prepend(builtIn());
  return themes;
}

RadioTheme RadioTheme::selected(const QVector<RadioTheme> & themes, const QString & name)
{
  for (const auto & theme : themes) {
    if (theme.name == name)
      return theme;
  }
  return builtIn();
}
