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

// Colour radio main views, top bar and widgets

#include "gtests.h"

#include <QByteArray>
#include <QSet>

#include "firmwares/eeprominterface.h"
#include "firmwares/edgetx/edgetxinterface.h"
#include "firmwares/generalsettings.h"
#include "firmwares/screendefinitions.h"
#include "firmwares/screengeometry.h"

namespace {

class CustomScreensTest : public ::testing::Test
{
 protected:
  void SetUp() override
  {
    Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("tx16s"));
    ASSERT_NE(getCurrentFirmware(), nullptr);
    model.clear();
    model.used = true;
  }

  ModelData reload(const ModelData & in)
  {
    writeModelToYaml(in, yaml);
    ModelData out;
    out.clear();
    loadModelFromYaml(out, yaml);
    return out;
  }

  ModelData load(const char * text)
  {
    ModelData out;
    out.clear();
    EXPECT_TRUE(loadModelFromYaml(out, QByteArray(text)));
    return out;
  }

  static WidgetDefinition widget(const std::string & name)
  {
    for (const auto & def : ScreenDefinitions::builtInWidgets(getCurrentFirmware())) {
      if (def.name == name)
        return def;
    }
    return WidgetDefinition();
  }

  ZonePersistentData & zone(int screen, int index)
  {
    return model.customScreens.customScreenData[screen].layoutPersistentData.zones[index];
  }

  const std::string & layoutId(int screen)
  {
    return model.customScreens.customScreenData[screen].layoutId;
  }

  void addScreens(const std::vector<std::string> & ids)
  {
    model.customScreens.clear();
    for (size_t i = 0; i < ids.size(); i++)
      ScreenOperations::setLayout(model.customScreens.customScreenData[i], ScreenDefinitions::layout(ids[i]));
  }

  ModelData model;
  QByteArray yaml;
};

void expectSame(const ZonePersistentData & a, const ZonePersistentData & b, const std::string & what)
{
  EXPECT_EQ(a.widgetName, b.widgetName) << what;
  for (int i = 0; i < MAX_WIDGET_OPTIONS; i++) {
    const auto & x = a.widgetData.options[i];
    const auto & y = b.widgetData.options[i];
    EXPECT_EQ(x.type, y.type) << what << " option " << i;
    EXPECT_EQ(x.value.unsignedValue, y.value.unsignedValue) << what << " option " << i;
    EXPECT_EQ(x.value.signedValue, y.value.signedValue) << what << " option " << i;
    EXPECT_EQ(x.value.boolValue, y.value.boolValue) << what << " option " << i;
    EXPECT_EQ(x.value.stringValue, y.value.stringValue) << what << " option " << i;
    EXPECT_EQ(x.value.colorValue, y.value.colorValue) << what << " option " << i;
    EXPECT_TRUE(x.value.sourceValue == y.value.sourceValue) << what << " option " << i;
  }
}

}  // namespace

TEST_F(CustomScreensTest, EveryWidgetSurvivesSaving)
{
  addScreens({"Layout2x4", "Layout2x4"});
  const auto widgets = ScreenDefinitions::builtInWidgets(getCurrentFirmware());
  ASSERT_GE(widgets.size(), 8);

  for (int i = 0; i < widgets.size(); i++)
    ScreenOperations::setWidget(zone(i / 8, i % 8), widgets.at(i));
  ScreenOperations::setWidget(model.topBarData.zones[0], widget("Value"));

  ModelData out = reload(model);
  for (int i = 0; i < widgets.size(); i++)
    expectSame(zone(i / 8, i % 8), out.customScreens.customScreenData[i / 8].layoutPersistentData.zones[i % 8], widgets.at(i).name);
  expectSame(model.topBarData.zones[0], out.topBarData.zones[0], "top bar");
}

TEST_F(CustomScreensTest, EveryLayoutSurvivesSaving)
{
  for (const auto & def : ScreenDefinitions::layouts()) {
    addScreens({def.id});
    ModelData out = reload(model);
    const auto & screen = out.customScreens.customScreenData[0];
    EXPECT_EQ(screen.layoutId, def.id);
    for (int i = 0; i < def.options.size(); i++) {
      const auto & want = def.options.at(i);
      const auto & got = screen.layoutPersistentData.options[i];
      EXPECT_TRUE(want.matches(got)) << def.id << " option " << i;
      EXPECT_EQ(got.value.boolValue, want.deflt.boolValue) << def.id << " option " << i;
      EXPECT_EQ(got.value.colorValue, want.deflt.colorValue) << def.id << " option " << i;
    }
  }
}

TEST_F(CustomScreensTest, LayoutsCoverTheScreen)
{
  QSet<QString> ids;
  for (const auto & def : ScreenDefinitions::layouts()) {
    ids << QString::fromStdString(def.id);
    EXPECT_LE(def.zones.size(), MAX_LAYOUT_ZONES);
    EXPECT_LE(def.options.size(), MAX_LAYOUT_OPTIONS);
    int area = 0;
    for (int i = 0; i < def.zones.size(); i++) {
      area += def.zones.at(i).width() * def.zones.at(i).height();
      for (int j = 0; j < i; j++)
        EXPECT_FALSE(def.zones.at(i).intersects(def.zones.at(j))) << def.id;
    }
    EXPECT_EQ(area, LayoutDefinition::ZONE_UNITS * LayoutDefinition::ZONE_UNITS) << def.id;
  }
  EXPECT_EQ(ids.size(), 17);
}

TEST_F(CustomScreensTest, ColorsDecode)
{
  ModelData m = load(
      "screenData:\n"
      "   0:\n"
      "      LayoutId: Layout1x1\n"
      "      layoutData:\n"
      "         zones:\n"
      "            0:\n"
      "               widgetName: Test\n"
      "               widgetData:\n"
      "                  options:\n"
      "                     0:\n"
      "                        type: Color\n"
      "                        value:\n"
      "                           color: COLIDX5\n"
      "                     1:\n"
      "                        type: Color\n"
      "                        value:\n"
      "                           color: 0x12AB34\n"
      "                     2:\n"
      "                        type: Color\n"
      "                        value:\n"
      "                           color: COLIDX\n"
      "                     3:\n"
      "                        type: Color\n"
      "                        value:\n"
      "                           color: rubbish\n"
      "                     4:\n"
      "                        type: Signed\n"
      "                        value:\n"
      "                           signedValue: -7\n");

  const auto * options = m.customScreens.customScreenData[0].layoutPersistentData.zones[0].widgetData.options;
  EXPECT_EQ(options[0].value.colorValue, 5u);
  EXPECT_EQ(options[1].value.colorValue, 0x8012AB34u);
  EXPECT_EQ(options[2].value.colorValue, 0u);
  EXPECT_EQ(options[3].value.colorValue, 0u);
  EXPECT_EQ(options[4].value.signedValue, -7);
  EXPECT_EQ(options[4].value.colorValue, 0u);
}

// The numbers are those of enum SwitchSources of the radio
TEST_F(CustomScreensTest, SwitchesHaveTheNumbersOfTheRadio)
{
  const int sticks = Boards::getCapability(getCurrentBoard(), Board::Sticks);
  const QVector<QPair<RawSwitch, int>> known = {
    { RawSwitch(), 0 },
    { RawSwitch(SWITCH_TYPE_SWITCH, 1), 1 },
    { RawSwitch(SWITCH_TYPE_SWITCH, -16), -16 },
    { RawSwitch(SWITCH_TYPE_MULTIPOS_POT, sticks * 6 + 1), 61 },
    { RawSwitch(SWITCH_TYPE_TRIM, 1), 157 },
    { RawSwitch(SWITCH_TYPE_VIRTUAL, 1), 169 },
    { RawSwitch(SWITCH_TYPE_VIRTUAL, -64), -232 },
    { RawSwitch(SWITCH_TYPE_ON), 233 },
    { RawSwitch(SWITCH_TYPE_OFF), -233 },
    { RawSwitch(SWITCH_TYPE_ONE, 1), 234 },
    { RawSwitch(SWITCH_TYPE_FLIGHT_MODE, 1), 235 },
    { RawSwitch(SWITCH_TYPE_TELEMETRY, 1), 244 },
    { RawSwitch(SWITCH_TYPE_SENSOR, 1), 245 },
    { RawSwitch(SWITCH_TYPE_ACT, 1), 305 },
    { RawSwitch(SWITCH_TYPE_TRAINER, 1), 306 },
  };
  for (const auto & [sw, number] : known) {
    EXPECT_EQ(ScreenDefinitions::switchNumber(sw), number);
    EXPECT_TRUE(ScreenDefinitions::switchNumbered(number) == sw) << number;
  }

  for (int number = -306; number <= 306; number++)
    EXPECT_EQ(ScreenDefinitions::switchNumber(ScreenDefinitions::switchNumbered(number)), number);
  EXPECT_EQ(ScreenDefinitions::switchNumbered(307).type, MAX_SWITCH_TYPE);
}
TEST_F(CustomScreensTest, UnknownWidgetIsKept)
{
  ZonePersistentData & z = zone(0, 0);
  z.widgetName = "SomeScript";
  z.widgetData.options[0].type = ZOV_String;
  z.widgetData.options[0].value.stringValue = "a \"b\": c";
  z.widgetData.options[2].value.unsignedValue = 3;

  ModelData out = reload(model);
  expectSame(z, out.customScreens.customScreenData[0].layoutPersistentData.zones[0], "script");
}

TEST_F(CustomScreensTest, WidgetSourcesFollowTheModel)
{
  ScreenOperations::setWidget(zone(0, 0), widget("Value"));
  ScreenOperations::setWidget(zone(0, 1), widget("Gauge"));
  ScreenOperations::setWidget(model.topBarData.zones[0], widget("Value"));
  RawSource & a = zone(0, 0).widgetData.options[0].value.sourceValue;
  RawSource & b = zone(0, 1).widgetData.options[0].value.sourceValue;
  RawSource & c = model.topBarData.zones[0].widgetData.options[0].value.sourceValue;
  a = RawSource(SOURCE_TYPE_CH, 2);
  b = RawSource(SOURCE_TYPE_CH, 5);
  c = RawSource(SOURCE_TYPE_GVAR, 2);

  model.updateAllReferences(ModelData::REF_UPD_TYPE_CHANNEL, ModelData::REF_UPD_ACT_SWAP, 1, 3);
  EXPECT_TRUE(a == RawSource(SOURCE_TYPE_CH, 4));
  EXPECT_TRUE(b == RawSource(SOURCE_TYPE_CH, 5));

  model.updateAllReferences(ModelData::REF_UPD_TYPE_CHANNEL, ModelData::REF_UPD_ACT_SHIFT, 0, 0, -1);
  EXPECT_TRUE(a == RawSource(SOURCE_TYPE_CH, 3));
  EXPECT_TRUE(b == RawSource(SOURCE_TYPE_CH, 4));
  EXPECT_TRUE(c == RawSource(SOURCE_TYPE_GVAR, 2));

  model.updateAllReferences(ModelData::REF_UPD_TYPE_GLOBAL_VARIABLE, ModelData::REF_UPD_ACT_CLEAR, 1);
  EXPECT_FALSE(c.isSet());
}

TEST_F(CustomScreensTest, SensorSourcesFollowTheModel)
{
  ScreenOperations::setWidget(zone(0, 0), widget("Value"));
  RawSource & source = zone(0, 0).widgetData.options[0].value.sourceValue;

  // value, minimum and maximum of sensor 1, swapped with sensor 3
  for (int i = 1; i <= 3; i++) {
    source = RawSource(SOURCE_TYPE_TELEMETRY, i);
    model.updateAllReferences(ModelData::REF_UPD_TYPE_SENSOR, ModelData::REF_UPD_ACT_SWAP, 0, 2);
    EXPECT_TRUE(source == RawSource(SOURCE_TYPE_TELEMETRY, 6 + i)) << i << " became " << source.index;
  }
}

TEST_F(CustomScreensTest, TimerWidgetFollowsTheModel)
{
  ScreenOperations::setWidget(zone(0, 0), widget("Timer"));
  unsigned int & timer = zone(0, 0).widgetData.options[0].value.unsignedValue;

  model.updateAllReferences(ModelData::REF_UPD_TYPE_TIMER, ModelData::REF_UPD_ACT_SWAP, 0, 2);
  EXPECT_EQ(timer, 2u);
  model.updateAllReferences(ModelData::REF_UPD_TYPE_TIMER, ModelData::REF_UPD_ACT_SHIFT, 0, 0, -1);
  EXPECT_EQ(timer, 1u);
  model.updateAllReferences(ModelData::REF_UPD_TYPE_CHANNEL, ModelData::REF_UPD_ACT_SWAP, 1, 2);
  EXPECT_EQ(timer, 1u);
}

TEST_F(CustomScreensTest, ChangingLayoutKeepsWhatFits)
{
  addScreens({"Layout2P1"});
  auto & screen = model.customScreens.customScreenData[0];
  screen.layoutPersistentData.options[LAYOUT_OPTION_TRIMS].value.boolValue = false;
  for (int i = 0; i < 3; i++)
    ScreenOperations::setWidget(zone(0, i), widget("Text"));

  const auto two = ScreenDefinitions::layout("Layout1x2");
  EXPECT_EQ(ScreenOperations::widgetsLost(screen, two), 1);
  ScreenOperations::setLayout(screen, two);
  EXPECT_FALSE(zone(0, 1).isEmpty());
  EXPECT_TRUE(zone(0, 2).isEmpty());
  EXPECT_EQ(screen.layoutPersistentData.options[LAYOUT_OPTION_TRIMS].value.boolValue, 0u);

  ScreenOperations::setLayout(screen, ScreenDefinitions::layout("Layout1x1AM"));
  EXPECT_TRUE(screen.layoutPersistentData.options[LAYOUT_OPTION_TRIMS].isEmpty());
  ScreenOperations::setLayout(screen, two);
  EXPECT_EQ(screen.layoutPersistentData.options[LAYOUT_OPTION_TRIMS].value.boolValue, 1u);
}

TEST_F(CustomScreensTest, OldOutputsWidgetGetsItsLastChannel)
{
  ZonePersistentData z;
  z.widgetName = "Outputs";
  auto * options = z.widgetData.options;
  options[0].type = ZOV_Signed;
  options[0].value.signedValue = 5;
  options[1].type = ZOV_Bool;
  options[1].value.boolValue = true;
  options[2].type = ZOV_Color;
  options[2].value.colorValue = 7;

  ScreenOperations::completeOptions(z, widget("Outputs"));
  EXPECT_EQ(options[0].value.signedValue, 5);
  EXPECT_EQ(options[1].type, ZOV_Signed);
  EXPECT_EQ(options[1].value.signedValue, 32);
  EXPECT_EQ(options[2].value.boolValue, 1u);
  EXPECT_EQ(options[3].value.colorValue, 7u);
}

TEST_F(CustomScreensTest, AddRemoveAndMoveScreens)
{
  addScreens({"Layout1x1", "Layout1x2", "Layout1x3", "Layout1x4"});
  model.view = 1;

  EXPECT_TRUE(ScreenOperations::moveScreen(model, 1, 3));
  EXPECT_EQ(layoutId(1), "Layout1x3");
  EXPECT_EQ(layoutId(3), "Layout1x2");
  EXPECT_EQ(model.view, 3u);

  EXPECT_TRUE(ScreenOperations::moveScreen(model, 0, 2));
  EXPECT_EQ(layoutId(2), "Layout1x1");
  EXPECT_EQ(model.view, 3u);
  EXPECT_TRUE(ScreenOperations::moveScreen(model, 3, 0));
  EXPECT_EQ(layoutId(0), "Layout1x2");
  EXPECT_EQ(model.view, 0u);

  model.view = 3;
  EXPECT_TRUE(ScreenOperations::removeScreen(model, 3));
  EXPECT_EQ(model.view, 2u);
  EXPECT_TRUE(ScreenOperations::removeScreen(model, 0));
  EXPECT_EQ(model.view, 1u);
  EXPECT_TRUE(ScreenOperations::removeScreen(model, 0));
  EXPECT_FALSE(ScreenOperations::removeScreen(model, 0));
  EXPECT_EQ(model.getCustomScreensCount(), 1);

  while (ScreenOperations::addScreen(model)) {}
  EXPECT_EQ(model.getCustomScreensCount(), MAX_CUSTOM_SCREENS);
  EXPECT_EQ(layoutId(9), "Layout2P1");
  EXPECT_FALSE(ScreenOperations::moveScreen(model, 9, 10));
}

TEST_F(CustomScreensTest, TopBarWidthsFitTheRadio)
{
  const QVector<int> even = {1, 1, 1, 1, 1, 1, 0};
  EXPECT_EQ(ScreenOperations::topBarWidths(even, 6, 0, 3), (QVector<int>{3, 1, 1, 1, 0, 0, 0}));
  EXPECT_EQ(ScreenOperations::topBarWidths({3, 1, 1, 1, 0, 0, 0}, 6, 0, 1), (QVector<int>{1, 1, 1, 1, 1, 1, 0}));
  EXPECT_EQ(ScreenOperations::topBarWidths({2, 2, 2, 0, 0, 0, 0}, 6, 0, 3), (QVector<int>{3, 2, 1, 0, 0, 0, 0}));
  EXPECT_EQ(ScreenOperations::topBarWidths(even, 6, 1, 9), (QVector<int>{1, 5, 0, 0, 0, 0, 0}));

  ScreenOperations::setWidget(model.topBarData.zones[1], widget("Timer"));
  ScreenOperations::setWidget(model.topBarData.zones[5], widget("Timer"));
  ScreenOperations::setTopBarWidths(model, {3, 1, 1, 1, 0, 0, 0});
  EXPECT_FALSE(model.topBarData.zones[1].isEmpty());
  EXPECT_TRUE(model.topBarData.zones[5].isEmpty());

  ModelData out = reload(model);
  EXPECT_EQ(out.topbarWidgetWidth[0], 3);
  EXPECT_EQ(out.topBarData.zones[1].widgetName, "Timer");
}

// The expected numbers are those of ViewMainDecoration::getWidgetsZone() on the radio
TEST_F(CustomScreensTest, OptionsMoveTheWidgets)
{
  addScreens({"Layout2x1"});
  LayoutPersistentData & data = model.customScreens.customScreenData[0].layoutPersistentData;
  const auto show = [&](bool topBar, bool flightMode, bool sliders, bool trims, bool mirrored = false) {
    const bool values[] = {topBar, flightMode, sliders, trims, mirrored};
    for (int i = 0; i < 5; i++)
      data.options[i].value.boolValue = values[i];
  };
  const auto count = [](const ScreenGeometry & g, ScreenGeometry::ItemType type) {
    return std::count_if(g.items.begin(), g.items.end(), [=](const ScreenGeometry::Item & item) { return item.type == type; });
  };
  GeneralSettings settings;
  settings.init();
  const auto geometry = [&]() {
    return ScreenGeometry::mainView(getCurrentBoard(), ScreenDefinitions::layout("Layout2x1"), data, model, settings);
  };

  // 480 x 272, with a multi-position switch and sliders
  show(true, true, true, true);
  ScreenGeometry g = geometry();
  EXPECT_EQ(g.widgets, QRect(42, 53, 396, 173));
  EXPECT_EQ(count(g, ScreenGeometry::Trim), 4);
  EXPECT_EQ(count(g, ScreenGeometry::Slider), 4);
  EXPECT_EQ(count(g, ScreenGeometry::MultiPos), 1);
  EXPECT_EQ(count(g, ScreenGeometry::FlightMode), 1);
  for (const auto & item : g.items) {
    EXPECT_TRUE(QRect(QPoint(0, 0), g.lcd).contains(item.rect));
    EXPECT_FALSE(g.widgets.intersects(item.rect));
  }

  show(false, false, false, false);
  g = geometry();
  EXPECT_EQ(g.widgets, QRect(0, 0, 480, 272));
  EXPECT_TRUE(g.items.isEmpty());
  EXPECT_FALSE(g.logo);
  EXPECT_EQ(g.zones, (QVector<QRect>{QRect(0, 0, 240, 272), QRect(240, 0, 240, 272)}));
  show(false, false, false, false, true);
  EXPECT_EQ(geometry().zones, (QVector<QRect>{QRect(240, 0, 240, 272), QRect(0, 0, 240, 272)}));

  // a trim that no flight mode uses takes no space, the stick mode tells which one it is
  show(false, false, false, true);
  EXPECT_EQ(geometry().widgets, QRect(25, 8, 430, 239));
  model.flightModeData[0].trimMode[1] = -1;
  settings.stickMode = 0;
  EXPECT_EQ(geometry().widgets, QRect(8, 8, 447, 239));
  settings.stickMode = 1;
  EXPECT_EQ(geometry().widgets, QRect(25, 8, 447, 239));
  model.flightModeData[1].swtch = RawSwitch(SWITCH_TYPE_SWITCH, 1);
  EXPECT_EQ(geometry().widgets, QRect(25, 8, 430, 239));

  // the whole screen, whatever the options hold
  g = ScreenGeometry::mainView(getCurrentBoard(), ScreenDefinitions::layout("Layout1x1AM"), data, model, settings);
  EXPECT_EQ(g.widgets, QRect(0, 0, 480, 272));
  EXPECT_TRUE(g.logo);
  EXPECT_FALSE(g.topBar);
}

TEST_F(CustomScreensTest, SpaceDependsOnTheControlsOfTheRadio)
{
  const auto check = [&](const char * flavour, const QRect & expected) {
    Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour(flavour));
    GeneralSettings settings;
    settings.init();
    addScreens({"Layout1x1"});
    const LayoutPersistentData & data = model.customScreens.customScreenData[0].layoutPersistentData;
    const ScreenGeometry g = ScreenGeometry::mainView(getCurrentBoard(), ScreenDefinitions::layout("Layout1x1"), data, model, settings);
    EXPECT_EQ(g.widgets, expected) << flavour;
    for (const auto & item : g.items)
      EXPECT_FALSE(g.widgets.intersects(item.rect)) << flavour << " item " << item.type;
  };
  check("tx15", QRect(25, 53, 430, 225));      // two pots
  check("nv14", QRect(25, 53, 270, 385));      // portrait
  check("tx16smk3", QRect(57, 73, 686, 350));  // two sliders and a wide screen
}

TEST_F(CustomScreensTest, TopBarZonesFollowTheirWidths)
{
  std::fill_n(model.topbarWidgetWidth, MAX_TOPBAR_ZONES, 1);
  model.topbarWidgetWidth[1] = 2;
  model.topbarWidgetWidth[5] = 0;
  const QVector<QRect> rects = ScreenGeometry::topBarZones(getCurrentBoard(), model);
  ASSERT_EQ(rects.size(), 5);
  EXPECT_EQ(rects[0], QRect(48, 3, 70, 39));
  EXPECT_EQ(rects[1], QRect(120, 3, 142, 39));
  EXPECT_EQ(rects[4], QRect(408, 3, 70, 39));
}
