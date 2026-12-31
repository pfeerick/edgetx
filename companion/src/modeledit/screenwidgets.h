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
#include "screenpicture.h"

#include <QWidget>

class FilteredItemModel;
class QButtonGroup;
class QComboBox;
class QFormLayout;
class QLabel;
class QPushButton;

// What the editors below need to know about the radio and the model
struct ScreenEditorContext
{
  ModelData * model = nullptr;
  GeneralSettings * generalSettings = nullptr;
  FilteredItemModel * sources = nullptr;
  FilteredItemModel * switches = nullptr;
  QVector<WidgetDefinition> widgets;
  QVector<QRgb> themeColors;
  QPixmap background;
  QString sdPath;
  int timers = 0;

  WidgetDefinition widget(const std::string & name) const;
  QString title(const std::string & name) const;
  QRgb color(unsigned int value) const;
};

// Edits a list of options of a layout or widget
class ScreenOptionsEditor : public QWidget
{
    Q_OBJECT

  public:
    ScreenOptionsEditor(QWidget * parent, const ScreenEditorContext & context);

    void setOptions(const QVector<ScreenOption> & options, const ZoneOptionValueTyped * values);
    void clear();

  signals:
    void optionChanged(int index, const ZoneOptionValueTyped & value);

  private:
    const ScreenEditorContext & context;
    QWidget * content;

    QWidget * createEditor(const ScreenOption & option, int index, const ZoneOptionValueTyped & value);
    QComboBox * createColorEditor(const ScreenOption & option, int index, const ZoneOptionValueTyped & value);
};

// Shows where the zones are and which widgets they have
class ScreenZonesView : public QWidget
{
    Q_OBJECT

  public:
    ScreenZonesView(QWidget * parent, const QSize & size);

    // the rectangles are in pixels of the picture
    void setZones(const QVector<QRect> & rects, const ScreenPicture & picture);
    void setText(int index, const QString & text);
    int current() const;
    void setCurrent(int index);

  signals:
    void currentChanged(int index);
    void topBarClicked(int index);

  protected:
    void paintEvent(QPaintEvent * event) override;
    void resizeEvent(QResizeEvent * event) override;

  private:
    QButtonGroup * group;
    QVector<QPushButton *> buttons;
    QVector<QPushButton *> topBarButtons;  // of a main view, they lead to the editor of the top bar
    QVector<QRect> rects;
    ScreenPicture picture;

    void placeButtons();
    void updateTopBarButtons();
    QRect scaled(const QRect & rect) const;
    void styleButton(QPushButton * button, bool used);
};

// Chooses the widget of each zone and edits its options
class ScreenWidgetsEditor : public QWidget
{
    Q_OBJECT

  public:
    ScreenWidgetsEditor(QWidget * parent, const ScreenEditorContext & context, const QSize & viewSize);

    void setZones(ZonePersistentData * zones, const QVector<QRect> & rects, const ScreenPicture & picture);
    int current() const;
    void setCurrent(int index);
    // adds a setting of the zone above those of its widget
    void addZoneSetting(const QString & label, QWidget * editor);

  signals:
    void currentChanged(int index);
    void rebuilt();  // there are new editors
    void topBarClicked(int index);
    void modified();

  private:
    const ScreenEditorContext & context;
    ZonePersistentData * zones = nullptr;
    int count = 0;
    ScreenZonesView * view;
    QWidget * details;
    QFormLayout * form;
    QComboBox * widgetCombo;
    QLabel * note;
    ScreenOptionsEditor * options;

    ZonePersistentData * zone() const;
    void updateZone();
    void onWidgetChosen();
    void onOptionChanged(int index, const ZoneOptionValueTyped & value);
};
