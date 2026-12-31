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

#include "modeledit.h"
#include "eeprominterface.h"
#include "screenwidgets.h"

class CompoundItemModelFactory;
class FilteredItemModel;
class QComboBox;
class QLabel;
class QPushButton;
class QTabWidget;

class UserInterfacePanel : public ModelPanel
{
    Q_OBJECT

  public:
    UserInterfacePanel(QWidget * parent, ModelData & model, GeneralSettings & generalSettings, Firmware * firmware,
                       const ScreenEditorContext & context);

    void update() override;
    void selectWidget(int index);

  private:
    const ScreenEditorContext & context;
    ScreenWidgetsEditor * editor;
    QComboBox * width;

    int zones() const;
    QVector<int> widths() const;
    void updateWidth();
    void onWidthChosen();
};

class CustomScreenPanel : public ModelPanel
{
    Q_OBJECT

  public:
    CustomScreenPanel(QWidget * parent, ModelData & model, int index, GeneralSettings & generalSettings, Firmware * firmware,
                      const ScreenEditorContext & context);

    void update() override;

  signals:
    void topBarClicked(int index);

  protected:
    void showEvent(QShowEvent * event) override;

  private:
    const ScreenEditorContext & context;
    RadioLayout::CustomScreenData & screen;
    QComboBox * layoutCombo;
    ScreenOptionsEditor * options;
    ScreenWidgetsEditor * editor;
    QLabel * note;

    void updateZones(const LayoutDefinition & layout);
    void onLayoutChosen();
    void onOptionChanged(int index, const ZoneOptionValueTyped & value);
};

class ColorCustomScreensPanel : public ModelPanel
{
    Q_OBJECT

  public:
    ColorCustomScreensPanel(QWidget * parent, ModelData & model, GeneralSettings & generalSettings, Firmware * firmware,
                            CompoundItemModelFactory * sharedItemModels);
    virtual ~ColorCustomScreensPanel();

    void update() override;

  private:
    ScreenEditorContext context;
    QTabWidget * tabWidget;
    UserInterfacePanel * userInterface;
    QPushButton * addButton;
    QPushButton * leftButton;
    QPushButton * rightButton;
    QPushButton * removeButton;

    int currentScreen() const;
    void addPanel(GenericPanel * panel, const QString & title);
    void rebuildScreens(int current);
    void updateButtons();
    void moveScreen(int step);
    void removeScreen();
};
