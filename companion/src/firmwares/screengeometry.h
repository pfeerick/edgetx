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

#include "screendefinitions.h"

class GeneralSettings;

// Where a color radio puts things on its main views, in pixels of its screen
struct ScreenGeometry
{
  enum ItemType { Slider, MultiPos, Trim, FlightMode };

  struct Item
  {
    ItemType type;
    QRect rect;
    bool vertical = false;
  };

  QSize lcd;
  int headerHeight = 0;
  int iconSize = 0;    // of the knobs of trims and sliders, with their shadow
  int fontHeight = 0;
  bool logo = false;
  bool topBar = false;
  QRect widgets;       // what the zones of the layout share
  QVector<QRect> zones;
  QVector<Item> items;

  static ScreenGeometry mainView(Board::Type board, const LayoutDefinition & layout, const LayoutPersistentData & data,
                                 const ModelData & model, const GeneralSettings & settings);
  static ScreenGeometry topBarOnly(Board::Type board);
  static QVector<QRect> topBarZones(Board::Type board, const ModelData & model);
  static int scaled(const QSize & lcd, int value);
};
