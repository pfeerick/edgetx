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

#include "screengeometry.h"

#include <QPixmap>

class QPainter;

// Draws a main view of a color radio, or only its top bar, without the main widgets
struct ScreenPicture
{
  // positions in the colors of a theme
  enum Color { COLOR_PRIMARY1 = 0, COLOR_PRIMARY2 = 1, COLOR_SECONDARY1 = 3, COLOR_SECONDARY3 = 5, COLOR_FOCUS = 6 };

  ScreenGeometry geometry;
  bool topBarOnly = false;
  QPixmap background;
  QVector<QRgb> themeColors;
  QVector<QPair<QRect, QRgb>> panels;
  QVector<QPair<QRect, QString>> topBarWidgets;
  QString flightMode;

  QSize size() const;
  QColor color(int index) const;
  void paint(QPainter & painter) const;  // in pixels of the radio's screen

  private:
    void paintTopBar(QPainter & painter) const;
    void paintItem(QPainter & painter, const ScreenGeometry::Item & item) const;
    void paintKnob(QPainter & painter, const QPoint & pos, bool trim, bool vertical) const;
};
