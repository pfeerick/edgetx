/*
 * Copyright (C) EdgeTX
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

// Status LED phase colours: Companion's yaml names must match the firmware's
// enum_StatusLedColor, or a choice made on the radio is lost on save.

#include "gtests.h"

#include <QByteArray>

#include "firmwares/eeprominterface.h"
#include "firmwares/edgetx/edgetxinterface.h"
#include "firmwares/generalsettings.h"

namespace {

class StatusLedYaml : public ::testing::Test
{
 protected:
  void SetUp() override
  {
    Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("tx16s"));
    ASSERT_NE(getCurrentFirmware(), nullptr);
  }
};

}  // namespace

TEST_F(StatusLedYaml, OffRoundTrips)
{
  GeneralSettings in;
  in.statusLedError = GeneralSettings::STATUS_LED_COLOR_RED;
  in.statusLedReady = GeneralSettings::STATUS_LED_COLOR_OFF;
  in.statusLedEmit = GeneralSettings::STATUS_LED_COLOR_OFF;

  QByteArray yaml;
  ASSERT_TRUE(writeRadioSettingsToYaml(in, yaml));
  EXPECT_TRUE(yaml.contains("statusLedReady: LED_COLOR_OFF")) << yaml.toStdString();
  EXPECT_TRUE(yaml.contains("statusLedEmit: LED_COLOR_OFF")) << yaml.toStdString();
  EXPECT_TRUE(yaml.contains("statusLedError: LED_COLOR_RED")) << yaml.toStdString();

  GeneralSettings out;
  ASSERT_TRUE(loadRadioSettingsFromYaml(out, yaml));
  EXPECT_EQ(out.statusLedError, (unsigned)GeneralSettings::STATUS_LED_COLOR_RED);
  EXPECT_EQ(out.statusLedReady, (unsigned)GeneralSettings::STATUS_LED_COLOR_OFF);
  EXPECT_EQ(out.statusLedEmit, (unsigned)GeneralSettings::STATUS_LED_COLOR_OFF);
}
