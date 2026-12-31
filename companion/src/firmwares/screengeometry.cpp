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

#include "screengeometry.h"
#include "generalsettings.h"
#include "helpers.h"
#include "modeldata.h"

// based on layout.cpp, topbar.cpp, view_main_decoration.cpp, sliders.h and etx_lv_theme.h
// in radio/src/gui/colorlcd

namespace {

// Where the radio has room for pots and sliders
enum SliderSlot {
  SLOT_BOTTOM_LEFT,
  SLOT_BOTTOM_CENTER,
  SLOT_BOTTOM_RIGHT,
  SLOT_LEFT,
  SLOT_RIGHT,
  SLOT_LEFT_2,
  SLOT_RIGHT_2,
  SLOT_COUNT
};

struct Sliders
{
  int input[SLOT_COUNT] = {-1, -1, -1, -1, -1, -1, -1};
  bool centerIsMultiPos = false;
  bool vertical = false;  // there is space for them, even if none is used
  bool has(SliderSlot slot) const { return input[slot] >= 0; }
};

QSize lcdSize(Board::Type board)
{
  return QSize(Boards::getCapability(board, Board::LcdWidth), Boards::getCapability(board, Board::LcdHeight));
}

Sliders findSliders(Board::Type board, const GeneralSettings & settings)
{
  // those that the radio reads itself, Companion adds the axes of gyros
  QVector<int> inputs;
  for (int i = 0; i < Boards::getCapability(board, Board::Inputs); i++) {
    const Board::InputInfo info = Boards::getInputInfo(i, board);
    if (info.type == Board::AIT_FLEX && info.tag.rfind("TILT_", 0) != 0 && info.tag != "G_FORCE")
      inputs << i;
  }

  const auto type = [&](int pot) {
    return pot < inputs.size() ? settings.inputConfig[inputs.at(pot)].flexType : Board::FLEX_NONE;
  };
  const auto available = [&](int pot) { return type(pot) != Board::FLEX_NONE && type(pot) < Board::FLEX_SWITCH; };
  const auto multiPos = [&](int pot) { return type(pot) == Board::FLEX_MULTIPOS; };

  Sliders sliders;
  const auto put = [&](SliderSlot slot, int pot) {
    if (available(pot))
      sliders.input[slot] = inputs.at(pot);
  };

  if (IS_SENDUWING_H17(board)) {
    // MAIN_VIEW_FLEX_SLOTS
    static constexpr int pots[SLOT_COUNT] = {0, 4, 3, 1, 2, 5, 6};
    for (int i = 0; i < SLOT_COUNT; i++)
      put((SliderSlot)i, pots[i]);
    sliders.centerIsMultiPos = sliders.has(SLOT_BOTTOM_CENTER) && multiPos(pots[SLOT_BOTTOM_CENTER]);
    sliders.vertical = sliders.has(SLOT_LEFT) || sliders.has(SLOT_RIGHT) || sliders.has(SLOT_LEFT_2) || sliders.has(SLOT_RIGHT_2);
    return sliders;
  }

  put(SLOT_BOTTOM_LEFT, 0);

  int next;
  if (IS_FLYSKY_PL18U(board)) {
    put(SLOT_BOTTOM_CENTER, 2);
    put(SLOT_BOTTOM_RIGHT, 1);
    next = 3;
  }
  else {
    next = 1;
    if (!available(next)) {
      next++;
    }
    else if (IS_FAMILY_PL18(board) || multiPos(next)) {
      sliders.centerIsMultiPos = !IS_FAMILY_PL18(board);
      put(SLOT_BOTTOM_CENTER, next++);
    }
    put(SLOT_BOTTOM_RIGHT, next++);
  }

  sliders.vertical = inputs.size() > next;
  put(SLOT_LEFT, next);
  put(SLOT_RIGHT, next + 1);
  put(SLOT_LEFT_2, next + 2);
  put(SLOT_RIGHT_2, next + 3);
  return sliders;
}

enum { TRIM_LH, TRIM_LV, TRIM_RV, TRIM_RH, TRIM_COUNT };

// The trim that is next to a stick depends on the stick mode
int trimIndex(Board::Type board, const GeneralSettings & settings, int trim)
{
  static constexpr int modes[4][TRIM_COUNT] = { {0, 1, 2, 3}, {0, 2, 1, 3}, {3, 1, 2, 0}, {3, 2, 1, 0} };
  return Boards::isSurface(board) ? trim : modes[std::min(settings.stickMode, 3u)][trim];
}

bool isTrimUsed(const ModelData & model, int flightMode, int trim)
{
  const int mode = model.flightModeData[flightMode].trimMode[trim];
  return mode >= 0 && mode != TRIM_MODE_3POS;
}

// The radio leaves space for a trim that any flight mode uses
bool canTrimShow(const ModelData & model, int trim)
{
  for (int i = 0; i < CPN_MAX_FLIGHT_MODES; i++) {
    if ((i == 0 || model.flightModeData[i].swtch.type != SWITCH_TYPE_NONE) && isTrimUsed(model, i, trim))
      return true;
  }
  return false;
}

}  // namespace

int ScreenGeometry::scaled(const QSize & lcd, int value)
{
  if (lcd.width() > lcd.height()) {
    if (lcd.width() == 320)
      return (value * 8 + 5) / 10;
    if (lcd.width() == 800)
      return (value * 11 + 4) / 8;
  }
  return value;
}

ScreenGeometry ScreenGeometry::topBarOnly(Board::Type board)
{
  ScreenGeometry g;
  g.lcd = lcdSize(board);
  g.headerHeight = scaled(g.lcd, 45);
  g.iconSize = (scaled(g.lcd, 15) & ~1) + 1 + 2;
  g.fontHeight = scaled(g.lcd, 21);
  g.logo = true;
  g.topBar = true;
  return g;
}

QVector<QRect> ScreenGeometry::topBarZones(Board::Type board, const ModelData & model)
{
  const QSize lcd = lcdSize(board);
  const int unit = scaled(lcd, lcd.width() >= 800 ? 74 : 70);
  const int gap = scaled(lcd, 2);
  const int margin = scaled(lcd, 3);
  const int count = RadioLayout::topBarZones();

  QVector<QRect> rects;
  int x = scaled(lcd, 47) + 1;
  int used = 0;
  for (int i = 0; i < count; i++) {
    const int width = std::min((int)model.topbarWidgetWidth[i], count - used);
    if (width <= 0)
      break;
    const int size = std::min((width - 1) * (unit + gap) + unit, lcd.width() - x);
    rects << QRect(x, margin, size, scaled(lcd, 45) - 2 * margin);
    x += width * (unit + gap);
    used += width;
  }
  return rects;
}

ScreenGeometry ScreenGeometry::mainView(Board::Type board, const LayoutDefinition & layout, const LayoutPersistentData & data,
                                        const ModelData & model, const GeneralSettings & settings)
{
  ScreenGeometry g = topBarOnly(board);

  const auto option = [&](int index) -> bool {
    if (index >= layout.options.size())
      return false;
    const ScreenOption & opt = layout.options.at(index);
    return opt.matches(data.options[index]) ? data.options[index].value.boolValue : opt.deflt.boolValue;
  };

  g.topBar = option(LAYOUT_OPTION_TOPBAR);
  g.logo = g.topBar || layout.isAppMode();
  const bool showFlightMode = option(LAYOUT_OPTION_FM);
  const bool showSliders = option(LAYOUT_OPTION_SLIDERS);
  const bool showTrims = option(LAYOUT_OPTION_TRIMS);

  const Sliders sliders = findSliders(board, settings);
  const bool hasCenter = sliders.centerIsMultiPos || (IS_FAMILY_PL18(board) && sliders.has(SLOT_BOTTOM_CENTER));
  const int icon = g.iconSize;
  const int lcdWidth = g.lcd.width();
  const int lcdHeight = g.lcd.height();

  const auto canShow = [&](int trim) { return canTrimShow(model, trimIndex(board, settings, trim)); };

  // ViewMainDecoration::getWidgetsZone()
  int x = 0, y = 0, w = lcdWidth, bottom = 0;
  if (g.topBar)
    y = g.headerHeight;
  if (showSliders) {
    if (sliders.vertical) {
      x += icon;
      w -= 2 * icon;
    }
    bottom += icon;
  }
  if (showTrims) {
    if (canShow(TRIM_LV)) {
      x += icon;
      w -= icon;
    }
    if (canShow(TRIM_RV))
      w -= icon;
    if (showFlightMode && (hasCenter || !showSliders))
      bottom += g.fontHeight;
    else if (canShow(TRIM_LH) || canShow(TRIM_RH))
      bottom += icon;
  }
  else if (showFlightMode) {
    bottom += g.fontHeight;
    if (!hasCenter && showSliders)
      bottom -= icon;
  }
  if (showSliders || showTrims || showFlightMode) {
    const int pad = scaled(g.lcd, 8);
    x += pad;
    y += pad;
    w -= 2 * pad;
    bottom += pad;
  }
  g.widgets = QRect(x, y, w, lcdHeight - y - bottom);

  // Layout::getZone()
  const bool mirrored = option(LAYOUT_OPTION_MIRRORED);
  constexpr int units = LayoutDefinition::ZONE_UNITS;
  for (const QRect & zone : layout.zones) {
    const int zw = w * zone.width() / units;
    const int zh = g.widgets.height() * zone.height() / units;
    int zx = w * zone.x() / units;
    if (mirrored)
      zx = w - zx - zw;
    g.zones << QRect(x + zx, y + g.widgets.height() * zone.y() / units, zw, zh);
  }

  // what is around the widgets, from the edges of the screen inwards
  const bool narrow = lcdWidth <= lcdHeight || lcdWidth == 320;
  const int length = (IS_FAMILY_PL18(board) ? 136 : (scaled(g.lcd, narrow ? 120 : 160) + 1) & ~1) + icon;
  const int top = (lcdHeight - length) / 2;
  int leftX = 0, rightX = lcdWidth - icon;
  int leftY = lcdHeight - icon, rightY = leftY, centerY = lcdHeight;

  if (showSliders) {
    if (sliders.has(SLOT_BOTTOM_LEFT)) {
      g.items << Item{Slider, QRect(0, leftY, length, icon)};
      leftY -= icon;
    }
    if (sliders.has(SLOT_BOTTOM_RIGHT)) {
      g.items << Item{Slider, QRect(lcdWidth - length, rightY, length, icon)};
      rightY -= icon;
    }
    if (sliders.has(SLOT_BOTTOM_CENTER)) {
      const int width = sliders.centerIsMultiPos ? 7 * scaled(g.lcd, 12) : length;
      centerY -= icon;
      g.items << Item{sliders.centerIsMultiPos ? MultiPos : Slider, QRect((lcdWidth - width) / 2, centerY, width, icon)};
    }

    const auto addVertical = [&](SliderSlot first, SliderSlot second, int at) {
      const int each = sliders.has(second) ? length / 2 : length;
      int from = top;
      for (SliderSlot slot : {first, second}) {
        if (sliders.has(slot)) {
          g.items << Item{Slider, QRect(at, from, icon, each), true};
          from += each;
        }
      }
      return from > top;
    };
    if (addVertical(SLOT_LEFT, SLOT_LEFT_2, leftX))
      leftX += icon;
    if (addVertical(SLOT_RIGHT, SLOT_RIGHT_2, rightX))
      rightX -= icon;
  }

  if (showTrims) {
    const auto isUsed = [&](int trim) { return isTrimUsed(model, 0, trimIndex(board, settings, trim)); };
    if (isUsed(TRIM_LH))
      g.items << Item{Trim, QRect(0, leftY, length, icon)};
    if (isUsed(TRIM_RH))
      g.items << Item{Trim, QRect(lcdWidth - length, rightY, length, icon)};
    if (isUsed(TRIM_LV))
      g.items << Item{Trim, QRect(leftX, top, icon, length), true};
    if (isUsed(TRIM_RV))
      g.items << Item{Trim, QRect(rightX, top, icon, length), true};
  }

  if (showFlightMode)
    g.items << Item{FlightMode, QRect(0, centerY - g.fontHeight, lcdWidth, g.fontHeight)};

  return g;
}
