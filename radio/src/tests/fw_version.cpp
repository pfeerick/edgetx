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

#include "gtests.h"

#include "build_stamp.h"
#include "fw_version.h"

#include <string.h>

// An image as read by the bootloader: version at some offset after the
// vector table, filled around with something that is not a version
struct TestImage {
  alignas(4) uint8_t data[2048];

  TestImage() { memset(data, 0x5a, sizeof(data)); }

  void put(size_t offset, const void* src, size_t len)
  {
    memcpy(data + offset, src, len);
  }

  void putDesc(size_t offset, const char* text, const char* suffix,
               uint32_t magic = FW_VERSION_MAGIC,
               uint8_t structVersion = FW_VERSION_STRUCT_VERSION)
  {
    fw_version_t desc;
    memset(&desc, 0, sizeof(desc));
    strncpy(desc.text, text, sizeof(desc.text) - 1);
    desc.magic = magic;
    desc.struct_version = structVersion;
    desc.major = 3;
    desc.minor = 1;
    desc.revision = 0;
    strncpy(desc.suffix, suffix, sizeof(desc.suffix) - 1);
    put(offset, &desc, sizeof(desc));
  }

  void putString(size_t offset, const char* text)
  {
    put(offset, text, strlen(text) + 1);
  }
};

TEST(FwVersion, layout)
{
  // read by older bootloaders and Companion: the string must come first
  EXPECT_EQ(offsetof(fw_version_t, text), 0u);
  EXPECT_EQ(offsetof(fw_version_t, magic), size_t(FW_VERSION_TEXT_SIZE));
  EXPECT_EQ(offsetof(fw_version_t, suffix), size_t(FW_VERSION_TEXT_SIZE + 8));
  EXPECT_EQ(sizeof(fw_version_t), 96u);
}

TEST(FwVersion, runningImage)
{
  EXPECT_STREQ(firmware_version.text,
               "edgetx-" FLAVOUR "-" VERSION_DISPLAY " (" GIT_STR ")");
  EXPECT_EQ(firmware_version.magic, FW_VERSION_MAGIC);
  EXPECT_EQ(firmware_version.struct_version, FW_VERSION_STRUCT_VERSION);
  EXPECT_EQ(firmware_version.major, VERSION_MAJOR);
  EXPECT_EQ(firmware_version.minor, VERSION_MINOR);
  EXPECT_EQ(firmware_version.revision, VERSION_REVISION);
  EXPECT_STREQ(firmware_version.suffix, VERSION_SUFFIX_NAME);

  EXPECT_EQ(getFirmwareVersion(), firmware_version.text);
  EXPECT_EQ(getFirmwareVersionDesc(), &firmware_version);
}

TEST(FwVersion, findDescriptor)
{
  TestImage image;
  image.putDesc(0x200, "edgetx-x7-pre-3.1.0-PR1234 (abcdef12)", "PR1234");

  EXPECT_EQ(getFirmwareVersion(image.data), (const char*)image.data + 0x200);

  const fw_version_t* desc = getFirmwareVersionDesc(image.data);
  ASSERT_NE(desc, nullptr);
  EXPECT_STREQ(desc->text, "edgetx-x7-pre-3.1.0-PR1234 (abcdef12)");
  EXPECT_STREQ(desc->suffix, "PR1234");
  EXPECT_EQ(desc->major, 3);
  EXPECT_EQ(desc->minor, 1);
}

TEST(FwVersion, legacyString)
{
  // firmware older than the descriptor: only the string
  TestImage image;
  image.putString(0x200, "edgetx-x7-pre-2.11.0 (abcdef12)");
  EXPECT_STREQ(getFirmwareVersion(image.data), "edgetx-x7-pre-2.11.0 (abcdef12)");
  EXPECT_EQ(getFirmwareVersionDesc(image.data), nullptr);

  TestImage opentx;
  opentx.putString(0x100, "opentx-x7-2.3.15");
  EXPECT_STREQ(getFirmwareVersion(opentx.data), "opentx-x7-2.3.15");
  EXPECT_EQ(getFirmwareVersionDesc(opentx.data), nullptr);
}

TEST(FwVersion, invalidDescriptor)
{
  TestImage noVersion;
  EXPECT_EQ(getFirmwareVersion(noVersion.data), nullptr);
  EXPECT_EQ(getFirmwareVersionDesc(noVersion.data), nullptr);

  TestImage badMagic;
  badMagic.putDesc(0x200, "edgetx-x7-pre-3.1.0-main (abcdef12)", "main", 0x12345678);
  EXPECT_NE(getFirmwareVersion(badMagic.data), nullptr);
  EXPECT_EQ(getFirmwareVersionDesc(badMagic.data), nullptr);

  TestImage badVersion;
  badVersion.putDesc(0x200, "edgetx-x7-pre-3.1.0-main (abcdef12)", "main",
                     FW_VERSION_MAGIC, 0);
  EXPECT_EQ(getFirmwareVersionDesc(badVersion.data), nullptr);

  // not 4-byte aligned in the buffer: not read as a descriptor
  TestImage unaligned;
  unaligned.putDesc(0x201, "edgetx-x7-pre-3.1.0-main (abcdef12)", "main");
  EXPECT_EQ(getFirmwareVersion(unaligned.data), (const char*)unaligned.data + 0x201);
  EXPECT_EQ(getFirmwareVersionDesc(unaligned.data), nullptr);
}

TEST(FwVersion, splitFirmwareVersion)
{
  char flavour[12];

  EXPECT_STREQ(splitFirmwareVersion("edgetx-tx16s-pre-3.1.0-main (abcdef12)",
                                    flavour, sizeof(flavour)),
               "pre-3.1.0-main (abcdef12)");
  EXPECT_STREQ(flavour, "tx16s");

  EXPECT_STREQ(splitFirmwareVersion("opentx-x9d+-2.3.15", flavour, sizeof(flavour)),
               "2.3.15");
  EXPECT_STREQ(flavour, "x9d+");

  // flavour too long for the buffer: truncated, version still found
  EXPECT_STREQ(splitFirmwareVersion("edgetx-averyveryverylongflavour-v3.1.0 (abcdef12)",
                                    flavour, sizeof(flavour)),
               "v3.1.0 (abcdef12)");
  EXPECT_STREQ(flavour, "averyveryve");

  // no version after the flavour
  EXPECT_STREQ(splitFirmwareVersion("edgetx-x7", flavour, sizeof(flavour)), "");
  EXPECT_STREQ(flavour, "x7");
}

TEST(FwVersion, formatShortFirmwareVersion)
{
  char buf[25];

  EXPECT_STREQ(formatShortFirmwareVersion(buf, sizeof(buf),
                                          "edgetx-commando8-pre-3.1.0-PR1234 (abcdef12)", "PR1234"),
               "commando8-PR1234");

  // a suffix with a '-' in it ("refactor-fw-")
  EXPECT_STREQ(formatShortFirmwareVersion(buf, sizeof(buf),
                                          "edgetx-x7-pre-3.1.0-refactor-fw- (abcdef12)", "refactor-fw-"),
               "x7-refactor-fw-");

  // release: no suffix
  EXPECT_STREQ(formatShortFirmwareVersion(buf, sizeof(buf),
                                          "edgetx-x7-v3.1.0 (abcdef12)", ""),
               "x7-v3.1.0");

  // older images without a descriptor
  EXPECT_STREQ(formatShortFirmwareVersion(buf, sizeof(buf),
                                          "edgetx-x7-pre-2.11.0 (abcdef12)", nullptr),
               "x7-pre-2.11.0");
  EXPECT_STREQ(formatShortFirmwareVersion(buf, sizeof(buf),
                                          "opentx-x9d+-2.3.15", nullptr),
               "x9d+-2.3.15");

  // no version after the flavour
  EXPECT_STREQ(formatShortFirmwareVersion(buf, sizeof(buf), "edgetx-x7", "PR1234"),
               "x7");

  // truncated to the buffer
  char small[8];
  EXPECT_STREQ(formatShortFirmwareVersion(small, sizeof(small),
                                          "edgetx-commando8-pre-3.1.0-PR1234 (abcdef12)", "PR1234"),
               "command");
  char tiny[11];
  EXPECT_STREQ(formatShortFirmwareVersion(tiny, sizeof(tiny),
                                          "edgetx-x7-pre-3.1.0-PR1234 (abcdef12)", "PR1234"),
               "x7-PR1234");
  char tinier[6];
  EXPECT_STREQ(formatShortFirmwareVersion(tinier, sizeof(tinier),
                                          "edgetx-x7-pre-3.1.0-PR1234 (abcdef12)", "PR1234"),
               "x7-PR");
}
