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

// Widgets that are Lua scripts on the SD card of color radios

#include "gtests.h"

#include <QDir>
#include <QTemporaryDir>

#include "firmwares/eeprominterface.h"
#include "firmwares/widgetscripts.h"

namespace {

void writeFile(const QString & path, const QByteArray & text)
{
  QDir().mkpath(QFileInfo(path).absolutePath());
  QFile file(path);
  ASSERT_TRUE(file.open(QFile::WriteOnly));
  file.write(text);
}

WidgetDefinition readOptions(const std::string & options)
{
  return WidgetScripts::read("return { name = \"A\", " + options + " }");
}

int returned(const std::string & script)
{
  const LuaValue value = LuaValue::returnedBy(script);
  return value.kind == LuaValue::Number ? value.number : -999;
}

}  // namespace

TEST(WidgetScripts, ReadsWhatAScriptSays)
{
  const WidgetDefinition def = WidgetScripts::read(R"#(
    -- a comment with return and "quotes"
    --[[ and a long one: return 5 ]]
    local app = "Ours"
    local options = {
      { "Size", VALUE, 500, -10, 2000 },
      { "Turn", VALUE },
      { "Steps", SLIDER, 4, 1, 8 },
      { "On", BOOL, 1 },
      { "Label", STRING, "Hi" },
      { "Tint", COLOR, COLOR_THEME_FOCUS },
      { "Named", COLOR, YELLOW },
      { "Edge", COLOR, lcd.RGB(1, 2, 3) },
      { "From", SOURCE, "ch3" },
      { "Best", SOURCE, {"RSSI", "1RSS"} },
      { "Pick", CHOICE, 2, { "One", "Two" } },
      { "Look", FILE, "a.png", "/IMAGES" },
      { "When", SWITCH, "SA-" },
      { "Lap", TIMER, 1 },
    }
    local function create(zone, options) return { zone = zone, options = options } end
    return { name = app, options = options, create = create, refresh = function(w) return w end }
  )#");

  EXPECT_EQ(def.name, "Ours");
  EXPECT_TRUE(def.script);
  ASSERT_TRUE(def.optionsKnown);
  ASSERT_EQ(def.options.size(), 14);
  for (const auto & option : def.options)
    EXPECT_TRUE(option.known) << option.name.toStdString();

  EXPECT_EQ(def.options[0].deflt.signedValue, 500);
  EXPECT_EQ(def.options[0].min, -10);
  EXPECT_EQ(def.options[0].max, 2000);
  EXPECT_EQ(def.options[1].min, -100);
  EXPECT_EQ(def.options[1].max, 100);
  EXPECT_EQ(def.options[2].deflt.unsignedValue, 4u);
  EXPECT_TRUE(def.options[3].deflt.boolValue);
  EXPECT_EQ(def.options[4].deflt.stringValue, "Hi");
  EXPECT_EQ(def.options[5].deflt.colorValue, 6u);
  EXPECT_EQ(def.options[6].deflt.colorValue, 29u);
  EXPECT_EQ(def.options[7].deflt.colorValue, 0u);
  EXPECT_TRUE(def.options[8].deflt.sourceValue == RawSource(SOURCE_TYPE_CH, 3));
  EXPECT_TRUE(def.options[9].deflt.sourceValue == RawSource());
  EXPECT_EQ(def.options[10].choices, QStringList({"One", "Two"}));
  EXPECT_EQ(def.options[10].deflt.unsignedValue, 2u);
  EXPECT_EQ(def.options[11].path, "/IMAGES");
  EXPECT_EQ(def.options[12].type, ZoneOption::Switch);
  EXPECT_EQ(def.options[13].deflt.unsignedValue, 1u);
}

TEST(WidgetScripts, NeedsACertainName)
{
  for (const char * script : {
         "",
         "return { options = {} }",
         "return { name = make(), options = {} }",
         "return { name = \"\", options = {} }",
         "return { name = \"A\" .. b }",
         "if x then return { name = \"A\" } end return { name = \"B\" }",
         "local name = \"A\" name = \"B\" return { name = name }",
         "return { name = \"A\"",
         "return { name = \"A }",
       }) {
    EXPECT_FALSE(WidgetScripts::read(script).isValid()) << script;
  }
}

TEST(WidgetScripts, DoesNotGuessOptions)
{
  for (const char * options : { "", "options = make()", "options = { n = 1 }" }) {
    const WidgetDefinition def = readOptions(options);
    EXPECT_TRUE(def.isValid()) << options;
    EXPECT_FALSE(def.optionsKnown) << options;
  }

  for (const char * option : {
         "{ \"A\", OTHER }", "{ \"A\", 5 }", "{ make(), VALUE }", "{ \"A\", VALUE, 1, low(), 5 }",
         "{ \"A\", CHOICE, 1 }", "{ \"A\", CHOICE, 1, { \"One\", two() } }", "{ \"A\", SLIDER, 1, -5, 5 }",
         "{ \"A\", FILE, \"a\" }", "5",
       }) {
    const WidgetDefinition def = readOptions(std::string("options = { ") + option + ", { \"B\", BOOL, 1 } }");
    ASSERT_EQ(def.options.size(), 2) << option;
    EXPECT_FALSE(def.options[0].known) << option;
    EXPECT_TRUE(def.options[1].known) << option;
  }

  const WidgetDefinition none = readOptions("options = {}");
  EXPECT_TRUE(none.optionsKnown);
  EXPECT_TRUE(none.options.isEmpty());
}

// An option that can't be read must not lose the value that the radio stored
TEST(WidgetScripts, KeepsValuesOfUnreadableOptions)
{
  const WidgetDefinition def = readOptions("options = { { \"A\", VALUE, 1, low(), 5 }, { \"B\", VALUE, 7 } }");
  ZonePersistentData zone;
  zone.widgetName = "A";
  zone.widgetData.options[0].type = ZOV_Unsigned;
  zone.widgetData.options[0].value.unsignedValue = 1234;

  ScreenOperations::completeOptions(zone, def);
  EXPECT_EQ(zone.widgetData.options[0].type, ZOV_Unsigned);
  EXPECT_EQ(zone.widgetData.options[0].value.unsignedValue, 1234u);
  EXPECT_EQ(zone.widgetData.options[1].value.signedValue, 7);
}

TEST(WidgetScripts, NewWidgetsGetTheirDefaults)
{
  const WidgetDefinition def = readOptions("options = { { \"A\", CHOICE, 2, { \"One\", \"Two\" } }, { \"B\", SLIDER, 4 }, { \"C\", VALUE, 7 } }");
  ZonePersistentData zone;
  ScreenOperations::setWidget(zone, def);
  EXPECT_EQ(zone.widgetData.options[0].value.unsignedValue, 2u);
  EXPECT_EQ(zone.widgetData.options[1].value.unsignedValue, 4u);
  EXPECT_EQ(zone.widgetData.options[2].value.signedValue, 7);
}
TEST(WidgetScripts, OnlyTrustsPlainVariables)
{
  EXPECT_EQ(returned("local a = 5 return a"), 5);
  EXPECT_EQ(returned("local a = 0x10; local b = a return b"), 16);
  EXPECT_EQ(returned("return -3;"), -3);
  EXPECT_EQ(returned("return 5 + 1"), -999);
  EXPECT_EQ(returned("local a = 5 + 1 return a"), -999);
  EXPECT_EQ(returned("local a = 5 if b then a = 6 end return a"), -999);
  EXPECT_EQ(returned("local a, b = 5, 6 return a"), -999);
  EXPECT_EQ(returned("local a = b local b = a return a"), -999);
  EXPECT_EQ(returned("local a = 5 local function f(a) a = 6 end return a"), 5);

  // a table can be changed by who it is handed to
  EXPECT_EQ(LuaValue::returnedBy("local t = {1} return t").kind, LuaValue::Table);
  EXPECT_EQ(LuaValue::returnedBy("local t = {1} change(t) return t").kind, LuaValue::Other);
  EXPECT_EQ(LuaValue::returnedBy("local t = {1} t[1] = 2 return t").kind, LuaValue::Other);
}

TEST(WidgetScripts, ReadsTablesThatOnlyLaterFunctionsUse)
{
  const std::string types = "local types = { labels = { \"One\", \"Two\" } } ";
  const std::string result = " return { name = \"A\", create = create, options = { { \"Type\", CHOICE, 1, types.labels } } }";

  const WidgetDefinition def = WidgetScripts::read(types + "local function create(z) return load(\"app\")(types) end" + result);
  ASSERT_EQ(def.options.size(), 1);
  EXPECT_TRUE(def.options[0].known);
  EXPECT_EQ(def.options[0].choices, QStringList({"One", "Two"}));

  for (const char * other : {
         "local function create() change(types) end create()",
         "local function create() types.labels = {} end",
         "local function create() types.labels[1] = 5 end",
         "change(types.labels)",
         "types.labels, x = {}, 1",
         "local x = types.labels",
       }) {
    const WidgetDefinition changed = WidgetScripts::read(types + other + result);
    ASSERT_EQ(changed.options.size(), 1) << other;
    EXPECT_FALSE(changed.options[0].known) << other;
  }
  EXPECT_EQ(returned("local t = { a = { b = 5 } } return t.a.b"), 5);
  EXPECT_EQ(returned("local t = { a = 5 } return t.b"), -999);
}

TEST(WidgetScripts, ShowsTranslatedNames)
{
  const std::string options = "options = { { \"arm_id\", SWITCH }, { \"My size\", VALUE }, { \"plain\", BOOL } }, translate = ";
  const std::string texts = "{ arm_id = \"Arm switch\", [\"My size\"] = \"Size\", App = \"The app\" }";

  for (const std::string & script : {
         "local function translate(name) local t = " + texts + " return t[name] end return { name = \"App\", " + options + "translate }",
         "local t = " + texts + " local function tr(n, lang) return t[n] or n end return { name = \"App\", " + options + "tr }",
         "return { name = \"App\", " + options + "function(n) local t = " + texts + "; return t[n]; end }",
       }) {
    const WidgetDefinition def = WidgetScripts::read(script);
    EXPECT_EQ(def.name, "App") << script;
    EXPECT_EQ(def.title, "The app") << script;
    ASSERT_EQ(def.options.size(), 3) << script;
    EXPECT_EQ(def.options[0].name, "Arm switch") << script;
    EXPECT_EQ(def.options[1].name, "Size") << script;
    EXPECT_EQ(def.options[2].name, "plain") << script;
  }

  // not a plain lookup
  const WidgetDefinition other = WidgetScripts::read(
    "local function tr(n) local t = " + texts + " if x then t = {} end return t[n] end return { name = \"App\", " + options + "tr }");
  ASSERT_EQ(other.options.size(), 3);
  EXPECT_EQ(other.options[0].name, "arm_id");
}

TEST(WidgetScripts, SurvivesBrokenScripts)
{
  const std::string script = "local a = \"x\\n\" --[==[ c ]==] return { name = [[A]], options = { { 'B', VALUE, .5e1, -1 } } }";
  EXPECT_EQ(WidgetScripts::read(script).name, "A");
  for (size_t i = 0; i < script.size(); i++) {
    WidgetScripts::read(script.substr(0, i));
    WidgetScripts::read(script.substr(i));
  }

  LuaValue::returnedBy("return " + std::string(200000, '{'));
  LuaValue::returnedBy("return " + std::string(200000, '('));
  LuaValue::returnedBy(std::string("return \0 5", 10));
  std::string chain = "local a0 = 1 ";
  for (int i = 1; i < 5000; i++)
    chain += "local a" + std::to_string(i) + " = {a" + std::to_string(i - 1) + ", a" + std::to_string(i - 1) + "} ";
  LuaValue::returnedBy(chain + "return a4999");
}

TEST(WidgetScripts, AddsThoseOfAnSdCard)
{
  QTemporaryDir sd;
  const QString widgets = sd.path() + "/WIDGETS/";
  writeFile(widgets + "One/main.lua", "return { name = \"alpha\", options = {} }");
  writeFile(widgets + "Two/main.lua", "return { name = \"Text\", options = { { \"New\", BOOL } } }");
  writeFile(widgets + "Three/main.lua", "return make()");
  writeFile(widgets + "Four/readme.txt", "no script");
  writeFile(widgets + ".Five/main.lua", "return { name = \"hidden\", options = {} }");

  WidgetDefinition text;
  text.name = "Text";
  text.title = "Text";
  QVector<WidgetDefinition> all = { text };

  EXPECT_EQ(WidgetScripts::add(sd.path(), all), QStringList("Three"));
  ASSERT_EQ(all.size(), 2);
  EXPECT_EQ(all[0].name, "alpha");
  EXPECT_EQ(all[1].name, "Text");
  EXPECT_TRUE(all[1].script);

  EXPECT_TRUE(WidgetScripts::add("", all).isEmpty());
  EXPECT_TRUE(WidgetScripts::add(sd.path() + "/none", all).isEmpty());
  EXPECT_EQ(all.size(), 2);
}
