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

#include "screendefinitions.h"
#include "eeprominterface.h"

#include <algorithm>

namespace {

enum ThemeColor {
  PRIMARY1,
  PRIMARY2,
  SECONDARY1 = 3,
  SECONDARY3 = 5,
  WARNING = 9,
};

ScreenOption makeOption(const QString & name, ZoneOption::Type type)
{
  ScreenOption opt;
  opt.name = name;
  opt.type = type;
  return opt;
}

ScreenOption boolOption(const QString & name, bool deflt)
{
  ScreenOption opt = makeOption(name, ZoneOption::Bool);
  opt.deflt.boolValue = deflt;
  return opt;
}

ScreenOption numberOption(const QString & name, int deflt, int min, int max)
{
  ScreenOption opt = makeOption(name, ZoneOption::Integer);
  opt.deflt.signedValue = deflt;
  opt.min = min;
  opt.max = max;
  return opt;
}

ScreenOption colorOption(const QString & name, unsigned int deflt)
{
  ScreenOption opt = makeOption(name, ZoneOption::Color);
  opt.deflt.colorValue = deflt;
  return opt;
}

ScreenOption sourceOption(const QString & name, const RawSource & deflt)
{
  ScreenOption opt = makeOption(name, ZoneOption::Source);
  opt.deflt.sourceValue = deflt;
  return opt;
}

ScreenOption textOption(const QString & name, const char * deflt)
{
  ScreenOption opt = makeOption(name, ZoneOption::String);
  opt.deflt.stringValue = deflt;
  return opt;
}

QVector<QRect> column(int x, int w, int count)
{
  QVector<QRect> zones;
  const int h = LayoutDefinition::ZONE_UNITS / count;
  for (int i = 0; i < count; i++)
    zones << QRect(x, i * h, w, h);
  return zones;
}

}  // namespace

void ScreenOption::reset(ZoneOptionValueTyped & opt) const
{
  opt.type = zoneValueEnumFromType(type);
  opt.value = deflt;
}

bool ScreenOption::matches(const ZoneOptionValueTyped & opt) const
{
  return opt.type == zoneValueEnumFromType(type);
}

unsigned int ScreenDefinitions::rgbColor(QRgb rgb)
{
  return 0x80000000 | (rgb & 0xFFFFFF);
}

QStringList ScreenDefinitions::textSizes()
{
  return { tr("Standard"), tr("Bold"), "XXS", "XS", "L", "XL", "XXL", "LXL" };
}

QStringList ScreenDefinitions::alignments()
{
  return { tr("Left"), tr("Center"), tr("Right") };
}

QStringList ScreenDefinitions::themeColors()
{
  return { tr("Primary 1"), tr("Primary 2"), tr("Primary 3"),
           tr("Secondary 1"), tr("Secondary 2"), tr("Secondary 3"),
           tr("Focus"), tr("Edit"), tr("Active"), tr("Warning"), tr("Disabled"),
           tr("Quick menu background"), tr("Quick menu text") };
}

// from radio/src/gui/colorlcd/colors.cpp
QVector<QRgb> ScreenDefinitions::defaultThemeColors()
{
  return { qRgb(0, 0, 0), qRgb(255, 255, 255), qRgb(12, 63, 102),
           qRgb(18, 94, 153), qRgb(182, 224, 242), qRgb(228, 238, 242),
           qRgb(20, 161, 229), qRgb(0, 153, 9), qRgb(255, 222, 0), qRgb(224, 0, 0),
           qRgb(140, 140, 140), qRgb(0, 0, 0), qRgb(255, 255, 255) };
}

// from radio/src/gui/colorlcd/colors.cpp
static const QVector<QRgb> & fixedColors()
{
  static const QVector<QRgb> colors = {
    0x000000, 0xFFFFFF, 0xEAEAEA, 0xC0C0C0, 0x404040, 0x606060, 0xFF0000, 0xA00000, 0xFF9999, 0x00FF00,
    0x00A000, 0x00B43C, 0x0000FF, 0x0000A0, 0x00FFFF, 0xFFFF00, 0x9C6D20, 0x6A4810, 0xE5641E, 0xC000C0,
  };
  return colors;
}

constexpr unsigned int FIRST_FIXED_COLOR {14};

bool ScreenDefinitions::isFixedColor(unsigned int index)
{
  return index >= FIRST_FIXED_COLOR && index < FIRST_FIXED_COLOR + fixedColors().size();
}

QRgb ScreenDefinitions::fixedColor(unsigned int index)
{
  return fixedColors().value(index - FIRST_FIXED_COLOR);
}

// enum SwitchSources in radio/src/dataconstants.h
static QVector<QPair<RawSwitchType, int>> switchCounts()
{
  const Board::Type board = getCurrentBoard();
  return {
    { SWITCH_TYPE_SWITCH, 20 * 3 },
    { SWITCH_TYPE_MULTIPOS_POT, 16 * 6 },
    { SWITCH_TYPE_TRIM, Boards::getCapability(board, Board::NumTrims) > 6 ? 16 : 12 },
    { SWITCH_TYPE_VIRTUAL, 64 },
    { SWITCH_TYPE_ON, 1 },
    { SWITCH_TYPE_ONE, 1 },
    { SWITCH_TYPE_FLIGHT_MODE, 9 },
    { SWITCH_TYPE_TELEMETRY, 1 },
    { SWITCH_TYPE_SENSOR, Boards::getCapability(board, Board::IsH7) ? 99 : 60 },
    { SWITCH_TYPE_ACT, 1 },
    { SWITCH_TYPE_TRAINER, 1 },
  };
}

// The index of the first switch of a type
static int firstSwitch(RawSwitchType type)
{
  const Board::Type board = getCurrentBoard();
  switch (type) {
    case SWITCH_TYPE_ON:
      return 0;
    case SWITCH_TYPE_MULTIPOS_POT:  // counts from the first stick
      return 1 + Boards::getCapability(board, Board::Sticks) * Boards::getCapability(board, Board::MultiposPotsPositions);
    default:
      return 1;
  }
}

int ScreenDefinitions::switchNumber(const RawSwitch & sw)
{
  if (sw.type == SWITCH_TYPE_OFF)
    return -switchNumber(RawSwitch(SWITCH_TYPE_ON));

  int number = 1;
  for (const auto & [type, count] : switchCounts()) {
    if (type == sw.type) {
      const int offset = abs(sw.index) - firstSwitch(type);
      if (offset < 0 || offset >= count)
        return 0;
      return sw.index < 0 ? -(number + offset) : number + offset;
    }
    number += count;
  }
  return 0;
}

RawSwitch ScreenDefinitions::switchNumbered(int number)
{
  if (number == 0)
    return RawSwitch();

  int offset = abs(number) - 1;
  for (const auto & [type, count] : switchCounts()) {
    if (offset < count) {
      if (type == SWITCH_TYPE_ON)
        return RawSwitch(number < 0 ? SWITCH_TYPE_OFF : SWITCH_TYPE_ON);
      const int index = firstSwitch(type) + offset;
      return RawSwitch(type, number < 0 ? -index : index);
    }
    offset -= count;
  }
  return RawSwitch(MAX_SWITCH_TYPE);
}

// from radio/src/gui/colorlcd/layouts
QVector<LayoutDefinition> ScreenDefinitions::layouts()
{
  const QVector<ScreenOption> common = {
    boolOption(tr("Top bar"), true),
    boolOption(tr("%1 mode").arg(Boards::getRadioModeString(getCurrentBoard())), true),
    boolOption(tr("Sliders"), true),
    boolOption(tr("Trims"), true),
    boolOption(tr("Mirror"), false),
  };

  const auto left = [](int count) { return column(0, 30, count); };
  const auto right = [](int count) { return column(30, 30, count); };
  const auto full = [](int count) { return column(0, 60, count); };

  QVector<LayoutDefinition> list = {
    { "Layout1x1", tr("Full screen"), full(1), common },
    { "Layout1x1AM", tr("App mode"), full(1), {} },
    { "Layout1x2", "1 x 2", full(2), common },
    { "Layout1x3", "1 x 3", full(3), common },
    { "Layout1x4", "1 x 4", full(4), common },
    { "Layout1x6", "1 x 6", full(6), common + QVector<ScreenOption>{
      boolOption(tr("Background"), true),
      colorOption(tr("Color"), rgbColor(qRgb(50, 50, 50))) } },
    { "Layout1P2", "1 + 2", { QRect(0, 0, 60, 30), QRect(0, 30, 60, 15), QRect(0, 45, 60, 15) }, common },
    { "Layout1P3", "1 + 3", left(1) + right(3), common },
    { "Layout1P4", "1 + 4", left(1) + right(4), common },
    { "Layout2P1", "2 + 1", right(1) + left(2), common },
    { "Layout2P3", "2 + 3", left(2) + right(3), common },
    { "Layout2x1", "2 x 1", left(1) + right(1), common },
    { "Layout2x2", "2 x 2", left(2) + right(2), common },
    { "Layout2x3", "2 x 3", left(3) + QVector<QRect>{
      QRect(30, 20, 30, 20), QRect(30, 40, 30, 20), QRect(30, 0, 30, 20) }, common },
    { "Layout2x4", "2 x 4", left(4) + right(4), common + QVector<ScreenOption>{
      boolOption(tr("Panel 1 background"), true),
      colorOption(tr("Color"), rgbColor(qRgb(77, 112, 203))),
      boolOption(tr("Panel 2 background"), true),
      colorOption(tr("Color"), rgbColor(qRgb(77, 112, 203))) } },
    { "Layout4P2", "4 + 2", left(4) + right(2), common },
    { "Layout4P2B", "4 + 2B", left(4) + QVector<QRect>{
      QRect(30, 0, 30, 45), QRect(30, 45, 30, 15) }, common },
  };

  return list;
}

LayoutDefinition ScreenDefinitions::layout(const std::string & id)
{
  for (const auto & def : layouts()) {
    if (def.id == id)
      return def;
  }
  return LayoutDefinition();
}

// from radio/src/gui/colorlcd/widgets
QVector<WidgetDefinition> ScreenDefinitions::builtInWidgets(Firmware * firmware)
{
  QVector<WidgetDefinition> list = {
    { "Date Time", tr("Date & Time"), { colorOption(tr("Color"), PRIMARY2) } },
    { "Gauge", tr("Gauge"), {
      sourceOption(tr("Source"), RawSource(SOURCE_TYPE_VIRTUAL_INPUT, 1)),
      numberOption(tr("Min"), -1024, -1024, 1024),
      numberOption(tr("Max"), 1024, -1024, 1024),
      colorOption(tr("Color"), WARNING) } },
    { "Internal GPS", tr("Internal GPS"), {} },
    { "ModelBmp", tr("Model info"), {
      colorOption(tr("Color"), SECONDARY1),
      makeOption(tr("Size"), ZoneOption::TextSize),
      boolOption(tr("Fill background"), false),
      colorOption(tr("Background color"), SECONDARY3),
      boolOption(tr("Use theme color"), true) } },
    { "Outputs", tr("Outputs"), {
      numberOption(tr("First channel"), 1, 1, 32),
      numberOption(tr("Last channel"), 32, 1, 32),
      boolOption(tr("Fill background"), false),
      colorOption(tr("Background color"), SECONDARY3),
      colorOption(tr("Text color"), PRIMARY1),
      colorOption(tr("Color"), SECONDARY1) } },
    { "Radio Info", tr("Radio Info"), {
      colorOption(tr("Low battery"), rgbColor(0xF44336)),
      colorOption(tr("Mid battery"), rgbColor(0xFFC107)),
      colorOption(tr("High battery"), rgbColor(0x4CAF50)) } },
    { "Text", tr("Text"), {
      textOption(tr("Text"), "My Label"),
      colorOption(tr("Color"), SECONDARY1),
      makeOption(tr("Size"), ZoneOption::TextSize),
      boolOption(tr("Shadow"), false),
      makeOption(tr("Alignment"), ZoneOption::Align) } },
    { "Timer", tr("Timer"), { makeOption(tr("Timer source"), ZoneOption::Timer) } },
    { "Value", tr("Value"), {
      sourceOption(tr("Source"), RawSource(SOURCE_TYPE_INPUT, 1)),
      colorOption(tr("Color"), PRIMARY2),
      boolOption(tr("Shadow"), false),
      makeOption(tr("Align label"), ZoneOption::Align),
      makeOption(tr("Align value"), ZoneOption::Align) } },
  };

  if (!firmware || !firmware->getCapability(InternalGPSAvailable))
    list.removeIf([](const WidgetDefinition & def) { return def.name == "Internal GPS"; });

  return list;
}

void ScreenOperations::setLayout(RadioLayout::CustomScreenData & screen, const LayoutDefinition & layout)
{
  const LayoutDefinition previous = ScreenDefinitions::layout(screen.layoutId);
  LayoutPersistentData & data = screen.layoutPersistentData;

  // App mode has no options, so there is nothing to carry over from or to it
  const int common = previous.options.isEmpty() || layout.options.isEmpty() ? 0 : LAYOUT_OPTION_LAST_DEFAULT + 1;

  for (int i = 0; i < MAX_LAYOUT_OPTIONS; i++) {
    if (i >= layout.options.size())
      data.options[i].clear();
    else if (i >= common || !layout.options.at(i).matches(data.options[i]))
      layout.options.at(i).reset(data.options[i]);
  }

  for (int i = layout.zones.size(); i < MAX_LAYOUT_ZONES; i++)
    data.zones[i].clear();

  screen.layoutId = layout.id;
}

int ScreenOperations::widgetsLost(const RadioLayout::CustomScreenData & screen, const LayoutDefinition & layout)
{
  int count = 0;
  for (int i = layout.zones.size(); i < MAX_LAYOUT_ZONES; i++) {
    if (!screen.layoutPersistentData.zones[i].isEmpty())
      count++;
  }
  return count;
}

void ScreenOperations::setWidget(ZonePersistentData & zone, const WidgetDefinition & widget)
{
  zone.clear();
  zone.widgetName = widget.name;
  // an empty option has the type of some of them, so it would seem to be set
  for (int i = 0; i < widget.options.size() && i < MAX_WIDGET_OPTIONS; i++)
    widget.options.at(i).reset(zone.widgetData.options[i]);
}

void ScreenOperations::completeOptions(ZonePersistentData & zone, const WidgetDefinition & widget)
{
  ZoneOptionValueTyped * options = zone.widgetData.options;

  // Older files don't have the last channel, see radio/src/gui/colorlcd/widgets/outputs.cpp
  if (!widget.script && widget.name == "Outputs" && options[1].type == ZOV_Bool) {
    std::move_backward(options + 1, options + 5, options + 6);
    widget.options.at(1).reset(options[1]);
  }

  const int count = std::min<int>(widget.options.size(), MAX_WIDGET_OPTIONS);
  for (int i = 0; i < count; i++) {
    const ScreenOption & def = widget.options.at(i);
    if (def.known && !def.matches(options[i]))
      def.reset(options[i]);
  }
}

int ScreenOperations::screenCount(const ModelData & model)
{
  int count = 0;
  while (count < MAX_CUSTOM_SCREENS && !model.customScreens.customScreenData[count].isEmpty())
    count++;
  return count;
}

bool ScreenOperations::addScreen(ModelData & model)
{
  const int count = screenCount(model);
  if (count >= MAX_CUSTOM_SCREENS)
    return false;

  RadioLayout::CustomScreenData & screen = model.customScreens.customScreenData[count];
  screen.clear();
  setLayout(screen, ScreenDefinitions::layout("Layout2P1"));
  return true;
}

bool ScreenOperations::removeScreen(ModelData & model, int index)
{
  const int count = screenCount(model);
  // the radio always has at least one
  if (count < 2 || index < 0 || index >= count)
    return false;

  auto * screens = model.customScreens.customScreenData;
  for (int i = index; i < count - 1; i++)
    screens[i] = screens[i + 1];
  screens[count - 1].clear();

  if ((int)model.view > index)
    model.view--;
  model.view = std::min<int>(model.view, count - 2);
  return true;
}

bool ScreenOperations::moveScreen(ModelData & model, int from, int to)
{
  const int count = screenCount(model);
  if (from == to || from < 0 || to < 0 || from >= count || to >= count)
    return false;

  auto * screens = model.customScreens.customScreenData;
  const RadioLayout::CustomScreenData moved = screens[from];
  const int step = from < to ? 1 : -1;
  for (int i = from; i != to; i += step)
    screens[i] = screens[i + step];
  screens[to] = moved;

  const int view = model.view;
  if (view == from)
    model.view = to;
  else if (from < view && view <= to)
    model.view--;
  else if (to <= view && view < from)
    model.view++;
  return true;
}

QVector<int> ScreenOperations::topBarWidths(const QVector<int> & widths, int zones, int index, int width)
{
  QVector<int> result = widths;
  int remaining = zones;

  for (int i = 0; i < result.size(); i++) {
    if (i == index)
      result[i] = std::max(width, 1);
    else if (i > index && result[i] == 0)
      result[i] = 1;
    result[i] = std::clamp(result[i], 0, remaining);
    remaining -= result[i];
  }

  return result;
}

void ScreenOperations::setTopBarWidths(ModelData & model, const QVector<int> & widths)
{
  for (int i = 0; i < MAX_TOPBAR_ZONES && i < widths.size(); i++) {
    model.topbarWidgetWidth[i] = widths.at(i);
    if (widths.at(i) == 0)
      model.topBarData.zones[i].clear();
  }
}
