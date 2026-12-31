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

// Sensor sources come in threes (value, minimum, maximum), sensor switches do not

#include "gtests.h"

#include "firmwares/eeprominterface.h"

class SensorReferences : public ::testing::Test
{
 protected:
  void SetUp() override
  {
    Firmware::setCurrentVariant(Firmware::getFirmwareForFlavour("tx16s"));
    ASSERT_NE(getCurrentFirmware(), nullptr);
    model.clear();
    // the first mix has the sources and switches of sensor 1, the second those of sensor 2 etc
    for (int i = 0; i < SENSORS; i++) {
      MixData & mix = model.mixData[i];
      mix.destCh = i + 1;
      mix.srcRaw = source(i, i % 3);
      mix.swtch = RawSwitch(SWITCH_TYPE_SENSOR, i + 1);
    }
  }

  static RawSource source(int sensor, int which)
  {
    return RawSource(SOURCE_TYPE_TELEMETRY, sensor * 3 + which + 1);
  }

  void expectSensor(int mix, int sensor)
  {
    EXPECT_TRUE(model.mixData[mix].srcRaw == source(sensor, mix % 3)) << "source of mix " << mix;
    EXPECT_TRUE(model.mixData[mix].swtch == RawSwitch(SWITCH_TYPE_SENSOR, sensor + 1)) << "switch of mix " << mix;
  }

  static constexpr int SENSORS = 6;
  ModelData model;
};

TEST_F(SensorReferences, Swap)
{
  model.updateAllReferences(ModelData::REF_UPD_TYPE_SENSOR, ModelData::REF_UPD_ACT_SWAP, 1, 2);
  const int expected[SENSORS] = {0, 2, 1, 3, 4, 5};
  for (int i = 0; i < SENSORS; i++)
    expectSensor(i, expected[i]);
}

TEST_F(SensorReferences, Insert)
{
  model.updateAllReferences(ModelData::REF_UPD_TYPE_SENSOR, ModelData::REF_UPD_ACT_SHIFT, 2, 0, 1);
  const int expected[SENSORS] = {0, 1, 3, 4, 5, 6};
  for (int i = 0; i < SENSORS; i++)
    expectSensor(i, expected[i]);
}

TEST_F(SensorReferences, Clear)
{
  model.mixData[2].swtch = RawSwitch();
  model.updateAllReferences(ModelData::REF_UPD_TYPE_SENSOR, ModelData::REF_UPD_ACT_CLEAR, 2);
  // a mix without a source is removed, so the later ones move up
  const int expected[SENSORS - 1] = {0, 1, 3, 4, 5};
  for (int i = 0; i < SENSORS - 1; i++) {
    const int sensor = expected[i];
    EXPECT_TRUE(model.mixData[i].srcRaw == source(sensor, sensor % 3)) << "source of mix " << i;
    EXPECT_TRUE(model.mixData[i].swtch == RawSwitch(SWITCH_TYPE_SENSOR, sensor + 1)) << "switch of mix " << i;
  }
}
