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

#include <vector>

// Reads what a Lua script returns to the radio, without running it.
// That only works for what is written out plainly, anything else is Other.
struct LuaValue
{
  enum Kind { Nil, Bool, Number, Text, Name /* not set by the script, such as SOURCE */, Table, Function, Other };

  Kind kind = Other;
  int number = 0;  // also of Bool
  std::string text;
  std::vector<LuaValue> list;
  std::vector<std::pair<std::string, LuaValue>> fields;  // of a Function: what it looks up by its first parameter

  const LuaValue * field(const std::string & name) const;

  static LuaValue returnedBy(const std::string & script);
};

class WidgetScripts
{
  public:
    // Not valid if the script doesn't say plainly what its widget is called
    static WidgetDefinition read(const std::string & script);

    // Adds the widgets of an SD card to those of the radio. Returns the folders that can't be read.
    static QStringList add(const QString & sdPath, QVector<WidgetDefinition> & widgets);
};
