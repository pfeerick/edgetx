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

// Themes on the SD card of color radios

#include "gtests.h"

#include <QDir>
#include <QTemporaryDir>

#include "firmwares/generalsettings.h"
#include "firmwares/radiothemes.h"

namespace {

void writeFile(const QString & path, const QByteArray & text)
{
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  ASSERT_TRUE(file.open(QFile::WriteOnly));
  file.write(text);
}

}  // namespace

TEST(RadioThemes, ListsThoseOfAnSdCard)
{
  QTemporaryDir sd;
  const QString folder = sd.path() + "/THEMES/";
  writeFile(folder + "a/theme.yml", "---\nsummary:\n  name: Night\n  author: Someone\n  info: Dark\ncolors:\n  PRIMARY1: 0x102030\n  PRIMARY2: RGB(1, 0x02,3)\n  FOCUS: nonsense\n");
  writeFile(folder + "b/theme.yml", "summary:\n  name: A name that is much too long for it\n");
  writeFile(folder + "c/theme.yml", "summary: [\n");
  writeFile(folder + "d/theme.yml", "- 1\n");
  writeFile(folder + ".e/theme.yml", "summary:\n  name: Hidden\n");

  const QVector<RadioTheme> themes = RadioTheme::list(sd.path());
  ASSERT_EQ(themes.size(), 3);
  EXPECT_EQ(themes[0].name, "EdgeTX Default");
  EXPECT_EQ(themes[1].name.size(), SELECTED_THEME_NAME_LEN);

  const RadioTheme theme = RadioTheme::selected(themes, "Night");
  EXPECT_EQ(theme.author, "Someone");
  EXPECT_EQ(theme.info, "Dark");
  EXPECT_EQ(theme.colors.size(), RadioTheme::builtIn().colors.size());
  EXPECT_EQ(theme.colors[0] & 0xFFFFFF, 0x102030u);
  EXPECT_EQ(theme.colors[1] & 0xFFFFFF, 0x010203u);
  EXPECT_EQ(theme.colors[2], RadioTheme::builtIn().colors[2]);
  EXPECT_EQ(theme.colors[6] & 0xFFFFFF, 0u);

  // what the radio does for one that it doesn't have
  EXPECT_EQ(RadioTheme::selected(themes, "Gone").name, "EdgeTX Default");
  EXPECT_EQ(RadioTheme::list("").size(), 1);
}

TEST(RadioThemes, FindsTheBackground)
{
  QTemporaryDir sd;
  const QString folder = sd.path() + "/THEMES/";
  const QSize lcd(480, 320);
  RadioTheme theme = RadioTheme::builtIn();
  EXPECT_EQ(theme.background(sd.path(), lcd), "");
  EXPECT_EQ(theme.background("", lcd), "");

  writeFile(folder + "EdgeTX/background.png", "x");
  EXPECT_EQ(theme.background(sd.path(), lcd), folder + "EdgeTX/background.png");
  theme.folder = folder + "a";
  EXPECT_EQ(theme.background(sd.path(), lcd), folder + "EdgeTX/background.png");
  writeFile(folder + "a/background.png", "x");
  EXPECT_EQ(theme.background(sd.path(), lcd), folder + "a/background.png");
  writeFile(folder + "a/background_480x320.png", "x");
  EXPECT_EQ(theme.background(sd.path(), lcd), folder + "a/background_480x320.png");
}
