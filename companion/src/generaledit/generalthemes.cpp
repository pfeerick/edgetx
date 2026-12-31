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

#include "generalthemes.h"
#include "appdata.h"
#include "screendefinitions.h"

#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

GeneralThemesPanel::GeneralThemesPanel(QWidget * parent, GeneralSettings & generalSettings, Firmware * firmware):
  GeneralPanel(parent, generalSettings, firmware),
  themes(RadioTheme::list(g.profile[g.id()].sdPath().trimmed()))
{
  QVBoxLayout * layout = new QVBoxLayout(this);
  QFormLayout * form = new QFormLayout();
  form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

  combo = new QComboBox(this);
  for (const auto & theme : themes)
    combo->addItem(theme.name);
  form->addRow(tr("Theme"), combo);

  author = new QLabel(this);
  form->addRow(tr("Author"), author);
  info = new QLabel(this);
  form->addRow(tr("Information"), info);
  layout->addLayout(form);

  note = new QLabel(tr("This theme was not found on the SD card of the radio profile. The radio uses its default theme if it does not have it."), this);
  note->setWordWrap(true);
  layout->addWidget(note);

  picture = new QLabel(this);
  layout->addWidget(picture);

  constexpr int COLUMNS {3};
  QGridLayout * grid = new QGridLayout();
  const QStringList names = ScreenDefinitions::themeColors();
  for (int i = 0; i < names.size(); i++) {
    QLabel * color = new QLabel(this);
    color->setFixedSize(32, 20);
    colors << color;
    grid->addWidget(color, i / COLUMNS, i % COLUMNS * 2);
    grid->addWidget(new QLabel(names.at(i), this), i / COLUMNS, i % COLUMNS * 2 + 1);
  }
  grid->setColumnStretch(COLUMNS * 2, 1);
  layout->addLayout(grid);
  layout->addStretch();

  connect(combo, &QComboBox::activated, this, &GeneralThemesPanel::onThemeChosen);

  update();
  disableMouseScrolling();
}

void GeneralThemesPanel::update()
{
  const QString name(generalSettings.selectedTheme);
  const RadioTheme theme = RadioTheme::selected(themes, name);
  const bool found = name.isEmpty() || theme.name == name;

  if (!found && combo->findText(name) < 0)
    combo->addItem(name);
  combo->setCurrentIndex(combo->findText(found ? theme.name : name));

  note->setVisible(!found);
  author->setText(found ? theme.author : QString());
  info->setText(found ? theme.info : QString());

  for (int i = 0; i < colors.size(); i++) {
    colors.at(i)->setVisible(found);
    colors.at(i)->setStyleSheet(QString("background: %1; border: 1px solid gray;").arg(QColor(theme.colors.at(i)).name()));
  }

  const QPixmap logo = found && !theme.folder.isEmpty() ? QPixmap(theme.folder + "/logo.png") : QPixmap();
  picture->setPixmap(logo);
  picture->setVisible(!logo.isNull());
}

void GeneralThemesPanel::onThemeChosen()
{
  const QByteArray name = combo->currentText().toUtf8().left(SELECTED_THEME_NAME_LEN);
  if (name == generalSettings.selectedTheme)
    return;

  memset(generalSettings.selectedTheme, 0, sizeof(generalSettings.selectedTheme));
  memcpy(generalSettings.selectedTheme, name.constData(), name.size());
  update();
  emit modified();
}
