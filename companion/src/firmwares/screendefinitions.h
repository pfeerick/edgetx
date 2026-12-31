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

#include "customisation_data.h"

#include <QRect>
#include <QRgb>
#include <QStringList>
#include <QVector>

class Firmware;
class RawSwitch;
class ModelData;

// What the radio knows about its layouts and widgets, which model files don't hold

struct ScreenOption
{
  QString name;
  ZoneOption::Type type = ZoneOption::Integer;
  ZoneOptionValue deflt;
  int min = 0;
  int max = 0;
  QStringList choices;  // Choice: the first one is stored as 1
  QString path;         // File: folder on the SD card
  bool known = true;    // false if a script doesn't say plainly what it is

  void reset(ZoneOptionValueTyped & opt) const;
  bool matches(const ZoneOptionValueTyped & opt) const;
};

struct LayoutDefinition
{
  std::string id;
  QString name;
  QVector<QRect> zones;  // in units of 1 / ZONE_UNITS of the screen
  QVector<ScreenOption> options;

  static constexpr int ZONE_UNITS {60};

  bool isValid() const { return !id.empty(); }
  bool isAppMode() const { return id == "Layout1x1AM"; }
};

struct WidgetDefinition
{
  std::string name;
  QString title;
  QVector<ScreenOption> options;
  bool script = false;
  bool optionsKnown = true;

  bool isValid() const { return !name.empty(); }
};

class ScreenDefinitions
{
  Q_DECLARE_TR_FUNCTIONS(ScreenDefinitions)

  public:
    static QVector<LayoutDefinition> layouts();
    static LayoutDefinition layout(const std::string & id);
    static QVector<WidgetDefinition> builtInWidgets(Firmware * firmware);

    static QStringList textSizes();
    static QStringList alignments();
    static QStringList themeColors();
    static QVector<QRgb> defaultThemeColors();
    static unsigned int rgbColor(QRgb rgb);
    // colors that the radio only has for scripts, by their number in the file
    static bool isFixedColor(unsigned int index);
    static QRgb fixedColor(unsigned int index);

    // Options hold the number that color radios have for a switch
    static int switchNumber(const RawSwitch & sw);
    static RawSwitch switchNumbered(int number);
};

class ScreenOperations
{
  public:
    // Keeps the widgets that fit and the options that both layouts have
    static void setLayout(RadioLayout::CustomScreenData & screen, const LayoutDefinition & layout);
    static int widgetsLost(const RadioLayout::CustomScreenData & screen, const LayoutDefinition & layout);

    static void setWidget(ZonePersistentData & zone, const WidgetDefinition & widget);
    // Does what the radio does when it loads a widget: resets options of another type
    static void completeOptions(ZonePersistentData & zone, const WidgetDefinition & widget);

    // The radio stops at the first one without a layout
    static int screenCount(const ModelData & model);
    static bool addScreen(ModelData & model);
    static bool removeScreen(ModelData & model, int index);
    static bool moveScreen(ModelData & model, int from, int to);

    static QVector<int> topBarWidths(const QVector<int> & widths, int zones, int index, int width);
    static void setTopBarWidths(ModelData & model, const QVector<int> & widths);
};
