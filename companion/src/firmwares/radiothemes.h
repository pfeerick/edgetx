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

#pragma once

#include <QRgb>
#include <QSize>
#include <QString>
#include <QVector>

// A theme of color radios, from the THEMES folder of the SD card
struct RadioTheme
{
  QString name;
  QString author;
  QString info;
  QString folder;  // empty for the one that is part of the radio
  QVector<QRgb> colors;

  // The file with the picture behind the main views, empty if there is none
  QString background(const QString & sdPath, const QSize & lcd) const;

  static RadioTheme builtIn();
  static bool read(const QString & file, RadioTheme & theme);
  // In the order of the radio, the built-in one first
  static QVector<RadioTheme> list(const QString & sdPath);
  // The one with the name in the radio settings, or else the built-in one, same as the radio
  static RadioTheme selected(const QVector<RadioTheme> & themes, const QString & name);
};
