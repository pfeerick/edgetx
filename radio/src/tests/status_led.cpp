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

// Status LED colour per phase: Off may darken the LED while ready or
// transmitting, never while an error is shown.

#include <filesystem>
#include <fstream>

#include "gtests.h"
#include "hal/led_driver.h"

#if defined(STATUS_LED_COLORS)

#include "location.h"
#include "storage/sdcard_common.h"
#include "storage/sdcard_yaml.h"

namespace fs = std::filesystem;

class StatusLedTest : public ::testing::Test
{
 protected:
  fs::path scratchDir;

  void SetUp() override
  {
    scratchDir = fs::temp_directory_path() / fs::path("edgetx-gtest-status-led");
    std::error_code ec;
    fs::remove_all(scratchDir, ec);
    fs::create_directories(scratchDir / "RADIO", ec);
    ASSERT_FALSE(ec) << "could not create scratch RADIO directory";

    simuFatfsSetPaths(scratchDir.string().c_str(), nullptr);
    memclear(&g_eeGeneral, sizeof(g_eeGeneral));
  }

  void TearDown() override
  {
    simuFatfsSetPaths(TESTS_PATH, nullptr);
    memclear(&g_eeGeneral, sizeof(g_eeGeneral));

    std::error_code ec;
    fs::remove_all(scratchDir, ec);
  }

  std::string readRadioYaml()
  {
    std::ifstream f(scratchDir / "RADIO" / "radio.yml");
    return std::string(std::istreambuf_iterator<char>(f), {});
  }
};

TEST_F(StatusLedTest, OffOnlyAvailableOutsideErrors)
{
  EXPECT_FALSE(statusLedColorAvailable(STATUS_LED_COLOR_OFF));
  EXPECT_TRUE(statusLedOffOrColorAvailable(STATUS_LED_COLOR_OFF));
  EXPECT_FALSE(statusLedOffOrColorAvailable(STATUS_LED_COLOR_DEFAULT));
}

TEST_F(StatusLedTest, DefaultsUnchanged)
{
  // settings written before the colour options load as DEFAULT
  EXPECT_EQ(statusLedPhaseColor(STATUS_LED_PHASE_ERROR), STATUS_LED_COLOR_RED);
#if STATUS_LED_HAS_BLUE
  EXPECT_EQ(statusLedPhaseColor(STATUS_LED_PHASE_READY), STATUS_LED_COLOR_BLUE);
#endif
#if STATUS_LED_HAS_GREEN
  EXPECT_EQ(statusLedPhaseColor(STATUS_LED_PHASE_EMIT), STATUS_LED_COLOR_GREEN);
#endif
}

TEST_F(StatusLedTest, OffDarkensReadyAndTransmitting)
{
  g_eeGeneral.statusLedReady = STATUS_LED_COLOR_OFF;
  g_eeGeneral.statusLedEmit = STATUS_LED_COLOR_OFF;
  EXPECT_EQ(statusLedPhaseColor(STATUS_LED_PHASE_READY), STATUS_LED_COLOR_OFF);
  EXPECT_EQ(statusLedPhaseColor(STATUS_LED_PHASE_EMIT), STATUS_LED_COLOR_OFF);
  // the error colour is independent of the other phases
  EXPECT_EQ(statusLedPhaseColor(STATUS_LED_PHASE_ERROR), STATUS_LED_COLOR_RED);
}

TEST_F(StatusLedTest, OffIgnoredForErrors)
{
  // e.g. a hand-edited radio.yml: an error must still light the LED
  g_eeGeneral.statusLedError = STATUS_LED_COLOR_OFF;
  EXPECT_EQ(statusLedPhaseColor(STATUS_LED_PHASE_ERROR), STATUS_LED_COLOR_RED);
}

TEST_F(StatusLedTest, OffSurvivesSaveAndLoad)
{
  g_eeGeneral.statusLedError = STATUS_LED_COLOR_RED;
  g_eeGeneral.statusLedReady = STATUS_LED_COLOR_OFF;
  g_eeGeneral.statusLedEmit = STATUS_LED_COLOR_OFF;
  ASSERT_EQ(writeGeneralSettings(), nullptr);

  std::string yaml = readRadioYaml();
  EXPECT_NE(yaml.find("statusLedReady: LED_COLOR_OFF"), std::string::npos) << yaml;
  EXPECT_NE(yaml.find("statusLedEmit: LED_COLOR_OFF"), std::string::npos) << yaml;
  EXPECT_NE(yaml.find("statusLedError: LED_COLOR_RED"), std::string::npos) << yaml;

  memclear(&g_eeGeneral, sizeof(g_eeGeneral));
  ASSERT_EQ(loadRadioSettingsYaml(true), nullptr);
  EXPECT_EQ(g_eeGeneral.statusLedError, STATUS_LED_COLOR_RED);
  EXPECT_EQ(g_eeGeneral.statusLedReady, STATUS_LED_COLOR_OFF);
  EXPECT_EQ(g_eeGeneral.statusLedEmit, STATUS_LED_COLOR_OFF);
}

#endif  // STATUS_LED_COLORS
