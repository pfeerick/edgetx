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

// Ported from TX Workshop

#include "widgetscripts.h"

#include <QDir>
#include <QMap>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

// So that no file can keep Companion busy for long
constexpr size_t MOST_BYTES {256 * 1024};
constexpr size_t MOST_INSIDE {50};
constexpr int MOST_WORK {1000000};
constexpr int VALUE_COST {1000};
constexpr int DEEPEST {8};

bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }

struct Token
{
  enum Kind { Word, Text, Number, Symbol, Bad };

  Kind kind;
  std::string text;
  int number = 0;
};

class Lexer
{
  public:
    explicit Lexer(const std::string & script) : s(script) {}

    bool read(std::vector<Token> & tokens)
    {
      if (s.compare(0, 3, "\xEF\xBB\xBF") == 0)
        pos = 3;

      while (true) {
        while (pos < s.size() && strchr(" \t\r\n\f\v", s[pos]) && s[pos])
          pos++;
        if (pos >= s.size())
          return true;

        const char c = s[pos];
        std::string text;

        if (s.compare(pos, 2, "--") == 0) {
          pos += 2;
          if (!longText(text))
            pos = std::min(s.find('\n', pos), s.size());
        }
        else if (longText(text)) {
          tokens.push_back({Token::Text, text});
        }
        else if (c == '"' || c == '\'') {
          Token token {Token::Text, ""};
          if (!quotedText(token))
            return false;
          tokens.push_back(token);
        }
        else if (isDigit(c) || (c == '.' && pos + 1 < s.size() && isDigit(s[pos + 1]))) {
          tokens.push_back(number());
        }
        else if (isLetter(c)) {
          const size_t start = pos;
          while (pos < s.size() && (isLetter(s[pos]) || isDigit(s[pos])))
            pos++;
          tokens.push_back({Token::Word, s.substr(start, pos - start)});
        }
        else {
          static const char * const symbols[] = {
            "...", "..", "==", "~=", "<=", ">=", "//", "::", "<<", ">>", "+", "-", "*", "/", "%", "^", "#",
            "&", "~", "|", "<", ">", "=", "(", ")", "{", "}", "[", "]", ";", ":", ",", ".",
          };
          const auto symbol = std::find_if(std::begin(symbols), std::end(symbols), [&](const char * symbol) {
            return s.compare(pos, strlen(symbol), symbol) == 0;
          });
          if (symbol == std::end(symbols))
            return false;
          tokens.push_back({Token::Symbol, *symbol});
          pos += strlen(*symbol);
        }
      }
    }

  private:
    const std::string & s;
    size_t pos = 0;

    // between brackets such as [[ and ]] or [==[ and ]==]
    bool longText(std::string & text)
    {
      if (pos >= s.size() || s[pos] != '[')
        return false;
      size_t start = pos + 1;
      while (start < s.size() && s[start] == '=')
        start++;
      if (start >= s.size() || s[start] != '[')
        return false;
      const std::string close = "]" + std::string(start - pos - 1, '=') + "]";
      start++;
      const size_t end = s.find(close, start);
      if (end == std::string::npos)
        return false;
      text = s.substr(start, end - start);
      if (!text.empty() && text[0] == '\r')
        text.erase(0, 1);
      if (!text.empty() && text[0] == '\n')
        text.erase(0, 1);
      pos = end + close.size();
      return true;
    }

    bool quotedText(Token & token)
    {
      const char quote = s[pos++];
      for (; pos < s.size(); pos++) {
        const char c = s[pos];
        if (c == quote) {
          pos++;
          return true;
        }
        if (c == '\n')
          return false;
        if (c == '\\') {
          if (++pos >= s.size())
            return false;
          // names have no other escapes
          if (s[pos] != '\\' && s[pos] != '"' && s[pos] != '\'')
            token.kind = Token::Bad;
        }
        token.text += s[pos];
      }
      return false;
    }

    Token number()
    {
      const size_t start = pos;
      const bool hex = s.compare(pos, 2, "0x") == 0 || s.compare(pos, 2, "0X") == 0;
      while (pos < s.size() && (isLetter(s[pos]) || isDigit(s[pos]) || s[pos] == '.' ||
                                (!hex && (s[pos] == '+' || s[pos] == '-') && (s[pos - 1] == 'e' || s[pos - 1] == 'E'))))
        pos++;
      const std::string text = s.substr(start, pos - start);
      char * end;
      const double value = strtod(text.c_str(), &end);
      if (*end || value != std::floor(value) || value > INT_MAX)
        return {Token::Bad, text};
      return {Token::Number, text, (int)value};
    }
};

class Script
{
  public:
    explicit Script(const std::vector<Token> & tokens) : tokens(tokens) {}

    LuaValue result()
    {
      if (!matchBrackets())
        return LuaValue();

      int place = -1;
      for (int i = 0; i < size(); i++) {
        if (!is(i, "return"))
          continue;
        // one inside a function is that function's own
        if (std::any_of(inside[i].begin(), inside[i].end(), [&](int opening) { return is(opening, "function"); }))
          continue;
        // with another one, it depends on something
        if (place >= 0 || !inside[i].empty())
          return LuaValue();
        place = i;
      }
      if (place < 0)
        return LuaValue();

      int end;
      const LuaValue value = read(place + 1, DEEPEST, end);
      if (is(end, ";"))
        end++;
      return end == size() ? value : LuaValue();
    }

  private:
    const std::vector<Token> & tokens;
    // for each token, the places of those that opened a bracket or block around it
    std::vector<std::vector<int>> inside;
    int work = MOST_WORK;

    int size() const { return tokens.size(); }

    bool is(int place, const char * text) const
    {
      return place >= 0 && place < size() && tokens[place].text == text &&
             (tokens[place].kind == Token::Word || tokens[place].kind == Token::Symbol);
    }

    bool hasTime(int cost)
    {
      work = std::max(0, work - cost);
      return work > 0;
    }

    bool matchBrackets()
    {
      std::vector<int> open;
      inside.reserve(tokens.size());

      for (int i = 0; i < size(); i++) {
        std::vector<const char *> openings;
        if (is(i, "end"))
          openings = {"function", "if", "do"};
        else if (is(i, "until"))
          openings = {"repeat"};
        else if (is(i, ")"))
          openings = {"("};
        else if (is(i, "}"))
          openings = {"{"};
        else if (is(i, "]"))
          openings = {"["};

        if (!openings.empty()) {
          if (open.empty() || std::none_of(openings.begin(), openings.end(), [&](const char * text) { return is(open.back(), text); }))
            return false;
          open.pop_back();
        }

        inside.push_back(open);
        for (const char * text : {"function", "if", "do", "repeat", "(", "{", "["}) {
          if (is(i, text))
            open.push_back(i);
        }
        if (open.size() > MOST_INSIDE)
          return false;
      }

      return open.empty();
    }

    // Reads the expression at a place as far as it is a simple one, and says where it stopped.
    // The caller checks that nothing follows.
    LuaValue read(int place, int deepest, int & end)
    {
      LuaValue value;
      end = place;
      if (place >= size() || !hasTime(VALUE_COST))
        return value;

      const Token & token = tokens[place];
      end = place + 1;

      switch (token.kind) {
        case Token::Text:
          value.kind = LuaValue::Text;
          value.text = token.text;
          break;

        case Token::Number:
          value.kind = LuaValue::Number;
          value.number = token.number;
          break;

        case Token::Bad:
          break;

        case Token::Symbol:
          if (token.text == "{")
            return table(place, deepest, end);
          if (token.text == "-") {
            if (end < size() && tokens[end].kind == Token::Number) {
              value.kind = LuaValue::Number;
              value.number = -tokens[end].number;
              end++;
            }
          }
          else {
            end = place;
          }
          break;

        case Token::Word:
          if (token.text == "nil") {
            value.kind = LuaValue::Nil;
          }
          else if (token.text == "true" || token.text == "false") {
            value.kind = LuaValue::Bool;
            value.number = token.text == "true";
          }
          else if (token.text == "function") {
            value = function(place, deepest, end);
          }
          else if (token.text != "not") {
            value = variable(token.text, deepest);
            while (is(end, ".") && isWord(end + 1)) {
              const LuaValue * field = value.kind == LuaValue::Table ? value.field(tokens[end + 1].text) : nullptr;
              value = field ? LuaValue(*field) : LuaValue();
              end += 2;
            }
          }
          break;
      }

      return value;
    }

    LuaValue table(int start, int deepest, int & end)
    {
      const size_t around = inside[start].size();
      const auto isEnd = [&](int place) { return is(place, "}") && inside[place].size() == around; };
      const auto endsValue = [&](int place) {
        return isEnd(place) || ((is(place, ",") || is(place, ";")) && inside[place].size() == around + 1);
      };

      LuaValue result;
      result.kind = LuaValue::Table;
      int place = start + 1;

      while (!isEnd(place)) {
        // name = value or ["name"] = value
        const bool quoted = is(place, "[") && place + 1 < size() && tokens[place + 1].kind == Token::Text &&
                            is(place + 2, "]") && is(place + 3, "=");
        const bool named = quoted || (isWord(place) && is(place + 1, "="));
        const std::string name = named ? tokens[quoted ? place + 1 : place].text : "";
        int stop;
        LuaValue value = read(quoted ? place + 4 : named ? place + 2 : place, deepest, stop);
        // such as a calculation, a function or a field with a calculated name
        while (!endsValue(stop)) {
          value = LuaValue();
          stop++;
        }
        if (named)
          result.fields.emplace_back(name, value);
        else
          result.list.push_back(value);
        place = isEnd(stop) ? stop : stop + 1;
      }

      end = place + 1;
      return result;
    }

    // Only understands functions such as
    //   function(name) local texts = { a = "A" } return texts[name] end
    LuaValue function(int start, int deepest, int & end)
    {
      LuaValue result;
      const int last = closing(start, "end");
      end = last + 1;
      if (last >= size() || !hasTime(VALUE_COST))
        return result;
      result.kind = LuaValue::Function;

      const int open = is(start + 1, "(") ? start + 1 : start + 2;
      if (deepest == 0 || !is(open, "(") || !isWord(open + 1))
        return result;
      const char * parameter = tokens[open + 1].text.c_str();

      int place = closing(open, ")") + 1;
      std::string name;
      LuaValue texts;
      if (is(place, "local") && isWord(place + 1) && is(place + 2, "=") && is(place + 3, "{")) {
        name = tokens[place + 1].text;
        texts = table(place + 3, deepest - 1, place);
        if (is(place, ";"))
          place++;
      }

      if (!is(place, "return") || !isWord(place + 1) || !is(place + 2, "[") || !is(place + 3, parameter) || !is(place + 4, "]"))
        return result;
      if (tokens[place + 1].text != name)
        texts = variable(tokens[place + 1].text, deepest - 1);
      place += 5;
      if (is(place, "or") && is(place + 1, parameter))
        place += 2;
      if (is(place, ";"))
        place++;
      if (place == last && texts.kind == LuaValue::Table)
        result.fields = texts.fields;
      return result;
    }

    // The value of a variable that the script sets once, outside everything, and doesn't
    // change later, or its name if the script doesn't set it at all
    LuaValue variable(const std::string & name, int deepest)
    {
      const char * text = name.c_str();
      int setAt = -1;
      bool handedOn = false;

      for (int i = 0; i < size(); i++) {
        if (!is(i, text))
          continue;
        const std::vector<int> & around = inside[i];
        if (!hasTime(1 + around.size()))
          return LuaValue();

        const auto isIn = [&](const char * opening) { return !around.empty() && is(around.back(), opening); };
        const bool isField = is(i - 1, ".") || is(i - 1, ":") || (isIn("{") && is(i + 1, "="));
        // a function's own variable with the same name
        const bool isOther = std::any_of(around.begin(), around.end(), [&](int opening) { return hasParameter(opening, text); });
        if (isField || isOther)
          continue;

        const bool oneOfMany = !isIn("{") && !isIn("(") && (is(i - 1, ",") || is(i + 1, ","));
        if (oneOfMany)
          return LuaValue();

        if (is(i - 1, "function")) {
          if (setAt >= 0 || !inside[i - 1].empty() || !is(i + 1, "("))
            return LuaValue();
          setAt = i - 1;
        }
        else if (is(i + 1, "=")) {
          if (setAt >= 0 || !around.empty())
            return LuaValue();
          setAt = i + 2;
        }
        else {
          // the part that is used, such as t.a[1]
          int next = i + 1;
          while ((is(next, ".") && isWord(next + 1)) || is(next, "["))
            next = is(next, "[") ? closing(next, "]") + 1 : next + 2;
          const bool whole = next == i + 1;
          const bool ends = is(next, ",") || is(next, ";") || is(next, "}") || next >= size();
          const bool kept = (whole && is(i - 1, "#")) || ((whole || ends) && (isIn("{") || (is(i - 1, "return") && around.empty())));
          const bool changed = is(next, "=") || is(next, ":") || (!whole && is(next, ",") && !isIn("{") && !isIn("("));
          handedOn = handedOn || changed || !(kept || isInLaterFunction(i));
        }
      }

      LuaValue value;
      if (setAt < 0) {
        value.kind = LuaValue::Name;
        value.text = name;
        return value;
      }
      if (deepest == 0)
        return value;

      int end;
      value = read(setAt, deepest - 1, end);
      const bool whole = end >= size() || is(end, ";") ||
                         (tokens[end].kind == Token::Word && tokens[end].text != "and" && tokens[end].text != "or");
      // something else could have changed what is in a table
      if (!whole || (handedOn && value.kind == LuaValue::Table))
        return LuaValue();
      return value;
    }

    // In a function that the script only returns, so that it runs after the radio has read the rest
    bool isInLaterFunction(int place)
    {
      if (inside[place].empty())
        return false;
      const int start = inside[place].front();
      if (!is(start, "function") || !isWord(start + 1) || !hasTime(VALUE_COST))
        return false;

      const char * name = tokens[start + 1].text.c_str();
      for (int i = 0; i < size(); i++) {
        if (i == start + 1 || !is(i, name) || is(i - 1, ".") || is(i - 1, ":"))
          continue;
        const std::vector<int> & around = inside[i];
        const bool returned = around.size() == 1 && is(around[0], "{") && is(around[0] - 1, "return");
        if (!returned || !(is(i + 1, "=") || is(i + 1, ",") || is(i + 1, ";") || is(i + 1, "}")))
          return false;
      }
      return true;
    }

    bool isWord(int place) const
    {
      return place >= 0 && place < size() && tokens[place].kind == Token::Word;
    }

    // Where the bracket or block that opens at a place ends
    int closing(int place, const char * text) const
    {
      const size_t around = inside[place].size();
      int end = place + 1;
      while (end < size() && !(inside[end].size() == around && is(end, text)))
        end++;
      return end;
    }

    bool hasParameter(int place, const char * name) const
    {
      if (!is(place, "function"))
        return false;
      const int last = std::min(size(), place + 100);
      while (place < last && !is(place, "("))
        place++;
      for (; place < last && !is(place, ")"); place++) {
        if (is(place, name))
          return true;
      }
      return false;
    }
};

// from radio/src/lua/api_colorlcd.cpp, by their number in the file
int colorIndex(const std::string & name)
{
  static const std::vector<std::string> names = {
    "COLOR_THEME_PRIMARY1", "COLOR_THEME_PRIMARY2", "COLOR_THEME_PRIMARY3",
    "COLOR_THEME_SECONDARY1", "COLOR_THEME_SECONDARY2", "COLOR_THEME_SECONDARY3",
    "COLOR_THEME_FOCUS", "COLOR_THEME_EDIT", "COLOR_THEME_ACTIVE", "COLOR_THEME_WARNING", "COLOR_THEME_DISABLED",
    "", "", "CUSTOM_COLOR",
    "BLACK", "WHITE", "LIGHTWHITE", "LIGHTGREY", "GREY", "DARKGREY", "RED", "DARKRED", "LIGHTRED", "GREEN",
    "DARKGREEN", "BRIGHTGREEN", "BLUE", "DARKBLUE", "CYAN", "YELLOW", "LIGHTBROWN", "DARKBROWN", "ORANGE", "MAGENTA",
  };
  const auto it = std::find(names.begin(), names.end(), name);
  return it == names.end() ? -1 : it - names.begin();
}

// Only the names that mean the same in every model
RawSource sourceNamed(const std::string & text)
{
  const QString name = QString::fromStdString(text).toLower();
  bool ok;
  const int channel = name.mid(2).toInt(&ok);
  if (ok && name == QString("ch%1").arg(channel) && channel >= 1 && channel <= CPN_MAX_CHNOUT)
    return RawSource(SOURCE_TYPE_CH, channel);
  return RawSource();
}

void readDefault(ScreenOption & option, const LuaValue & value)
{
  switch (option.type) {
    case ZoneOption::Integer:
      option.deflt.signedValue = value.number;
      break;
    case ZoneOption::Bool:
      option.deflt.boolValue = value.number != 0;
      break;
    case ZoneOption::String:
    case ZoneOption::File:
      if (value.kind == LuaValue::Text)
        option.deflt.stringValue = value.text;
      break;
    case ZoneOption::Color:
      if (value.kind == LuaValue::Name)
        option.deflt.colorValue = std::max(0, colorIndex(value.text));
      break;
    case ZoneOption::Source:
      if (value.kind == LuaValue::Text)
        option.deflt.sourceValue = sourceNamed(value.text);
      else if (value.number >= 1 && value.number <= CPN_MAX_INPUTS)
        option.deflt.sourceValue = RawSource(SOURCE_TYPE_VIRTUAL_INPUT, value.number);
      break;
    case ZoneOption::Switch:  // its number depends on the radio
      break;
    default:
      option.deflt.unsignedValue = std::max(0, value.number);
  }
}

// Such as { "Size", VALUE, 5, -10, 2000 }
ScreenOption readOption(const LuaValue & value)
{
  static const QMap<std::string, ZoneOption::Type> types = {
    { "VALUE", ZoneOption::Integer }, { "SOURCE", ZoneOption::Source }, { "BOOL", ZoneOption::Bool },
    { "STRING", ZoneOption::String }, { "COLOR", ZoneOption::Color }, { "TEXT_SIZE", ZoneOption::TextSize },
    { "ALIGNMENT", ZoneOption::Align }, { "TIMER", ZoneOption::Timer }, { "SWITCH", ZoneOption::Switch },
    { "SLIDER", ZoneOption::Slider }, { "CHOICE", ZoneOption::Choice }, { "FILE", ZoneOption::File },
  };

  ScreenOption option;
  option.known = false;
  option.name = "?";
  const auto & list = value.list;

  if (list.empty() || list[0].kind != LuaValue::Text)
    return option;
  option.name = QString::fromStdString(list[0].text);
  if (!value.fields.empty() || list.size() < 2 || list[1].kind != LuaValue::Name || !types.contains(list[1].text))
    return option;

  option.type = types.value(list[1].text);
  if (list.size() > 2)
    readDefault(option, list[2]);

  if (option.type == ZoneOption::Integer || option.type == ZoneOption::Slider) {
    option.min = option.type == ZoneOption::Integer ? -100 : 0;
    option.max = option.type == ZoneOption::Integer ? 100 : 9;
    for (size_t i = 3; i < list.size() && i < 5; i++) {
      if (list[i].kind == LuaValue::Nil)
        continue;
      if (list[i].kind != LuaValue::Number || (option.type == ZoneOption::Slider && list[i].number < 0))
        return option;
      (i == 3 ? option.min : option.max) = list[i].number;
    }
  }
  else if (option.type == ZoneOption::Choice) {
    if (list.size() < 4 || list[3].kind != LuaValue::Table || !list[3].fields.empty())
      return option;
    for (const auto & text : list[3].list) {
      if (text.kind != LuaValue::Text)
        return option;
      option.choices << QString::fromStdString(text.text);
    }
  }
  else if (option.type == ZoneOption::File) {
    if (list.size() < 4 || list[3].kind != LuaValue::Text)
      return option;
    option.path = QString::fromStdString(list[3].text);
  }

  option.known = true;
  return option;
}

}  // namespace

const LuaValue * LuaValue::field(const std::string & name) const
{
  for (auto it = fields.rbegin(); it != fields.rend(); ++it) {
    if (it->first == name)
      return &it->second;
  }
  return nullptr;
}

LuaValue LuaValue::returnedBy(const std::string & script)
{
  std::vector<Token> tokens;
  if (script.size() > MOST_BYTES || !Lexer(script).read(tokens))
    return LuaValue();
  return Script(tokens).result();
}

WidgetDefinition WidgetScripts::read(const std::string & script)
{
  WidgetDefinition widget;
  const LuaValue value = LuaValue::returnedBy(script);
  const LuaValue * name = value.field("name");
  if (!name || name->kind != LuaValue::Text)
    return widget;

  widget.name = name->text;
  widget.title = QString::fromStdString(name->text);
  widget.script = true;

  const LuaValue * options = value.field("options");
  widget.optionsKnown = options && options->kind == LuaValue::Table && options->fields.empty();
  if (widget.optionsKnown) {
    for (size_t i = 0; i < options->list.size() && i < MAX_WIDGET_OPTIONS; i++)
      widget.options << readOption(options->list[i]);
  }

  // see LuaWidgetFactory::translateOptions() of the radio
  const LuaValue * translate = value.field("translate");
  if (translate && translate->kind == LuaValue::Function) {
    const auto show = [&](QString & text) {
      const LuaValue * shown = translate->field(text.toStdString());
      if (shown && shown->kind == LuaValue::Text)
        text = QString::fromStdString(shown->text);
    };
    show(widget.title);
    for (ScreenOption & option : widget.options)
      show(option.name);
  }

  return widget;
}

QStringList WidgetScripts::add(const QString & sdPath, QVector<WidgetDefinition> & widgets)
{
  QStringList unread;
  if (sdPath.isEmpty())
    return unread;

  const QDir dir(sdPath + "/WIDGETS");
  for (const QString & folder : dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase)) {
    QFile file(dir.filePath(folder + "/main.lua"));
    if (folder.startsWith('.') || !file.exists())
      continue;

    WidgetDefinition widget;
    if (file.size() <= (qint64)MOST_BYTES && file.open(QFile::ReadOnly))
      widget = read(file.readAll().toStdString());
    if (!widget.isValid()) {
      unread << folder;
      continue;
    }

    // the radio replaces those with the same name, its own too
    widgets.removeIf([&](const WidgetDefinition & other) { return other.name == widget.name; });
    widgets << widget;
  }

  std::stable_sort(widgets.begin(), widgets.end(), [](const WidgetDefinition & a, const WidgetDefinition & b) {
    return a.title.compare(b.title, Qt::CaseInsensitive) < 0;
  });
  return unread;
}
