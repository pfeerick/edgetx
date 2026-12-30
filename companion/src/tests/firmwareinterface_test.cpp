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

#include "storage/firmwareinterface.h"

#include <QtEndian>

// Layout of an EdgeTX UF2 bootloader: vector table, ".version" and
// boot_version at the start of .text, and the UF2 info file further on
static QByteArray bootloaderImage(const QByteArray &bootVersion,
                                  const QByteArray &boardId)
{
  QByteArray data(0x298, '\x5a');
  data.append("BOOT10");
  data.append(bootVersion);
  data.append('\0');
  data.append(QByteArray(0x1000, '\xff'));
  data.append("EDGETX_UF2 FAT16   ");
  data.append('\0');
  if (!boardId.isNull()) {
    data.append("UF2 Bootloader 3.0.0\r\nBoard-ID: " + boardId +
                "\r\nDate: 2026-11-15\r\n");
    data.append('\0');
  }
  return data;
}

TEST(FirmwareInterface, parseBootloaderInfo)
{
  QString flavour, version;

  // both strings present
  EXPECT_TRUE(FirmwareInterface::parseBootloaderInfo(
      bootloaderImage("edgetx-tx15-pre-3.0.0-selfbuild (6e923f58)", "tx15"),
      flavour, version));
  EXPECT_EQ(flavour, "tx15");
  EXPECT_EQ(version, "pre-3.0.0-selfbuild (6e923f58)");

  // boot_version only
  EXPECT_TRUE(FirmwareInterface::parseBootloaderInfo(
      bootloaderImage("edgetx-tx16smk3-3.0.0 (abcdef12)", QByteArray()),
      flavour, version));
  EXPECT_EQ(flavour, "tx16smk3");
  EXPECT_EQ(version, "3.0.0 (abcdef12)");

  // Board-ID only (e.g. a bootloader with a different version string)
  EXPECT_TRUE(FirmwareInterface::parseBootloaderInfo(
      bootloaderImage("Factory bootloader", "gx10"), flavour, version));
  EXPECT_EQ(flavour, "gx10");
  EXPECT_TRUE(version.isEmpty());

  // Board-ID wins, a disagreeing boot_version gives no version
  EXPECT_TRUE(FirmwareInterface::parseBootloaderInfo(
      bootloaderImage("edgetx-t15-3.0.0 (abcdef12)", "t15pro"), flavour,
      version));
  EXPECT_EQ(flavour, "t15pro");
  EXPECT_TRUE(version.isEmpty());

  // no identification (e.g. STM32 ROM area or erased flash)
  EXPECT_FALSE(FirmwareInterface::parseBootloaderInfo(QByteArray(0x10000, '\xff'),
                                                      flavour, version));
  EXPECT_TRUE(flavour.isEmpty());
  EXPECT_TRUE(version.isEmpty());

  // garbage instead of a flavour
  EXPECT_FALSE(FirmwareInterface::parseBootloaderInfo(
      bootloaderImage("edgetx-\x01\x02-x", QByteArray()), flavour, version));
}

// fw_version_t (radio/src/fw_version.h): the version string padded to 72
// bytes, then magic, struct version, major/minor/revision and suffix[16]
static QByteArray versionDescriptor(const QByteArray &text,
                                    const QByteArray &suffix)
{
  const auto padded = [](QByteArray s, int size) {
    s.resize(size, '\0');
    return s;
  };
  QByteArray desc = padded(text, 72);
  desc.append("ETXV");
  desc.append(QByteArray("\x01\x03\x01\x00", 4));

  desc.append(padded(suffix, 16));
  return desc;
}

TEST(FirmwareInterface, parseBootloaderVersionDescriptor)
{
  QString flavour, version;

  const QByteArray desc = versionDescriptor(
      "edgetx-tx16s-pre-3.1.0-PR1234 (abcdef12)", "PR1234");
  ASSERT_EQ(desc.size(), 96);

  EXPECT_TRUE(FirmwareInterface::parseBootloaderInfo(
      bootloaderImage(desc, QByteArray()), flavour, version));
  EXPECT_EQ(flavour, "tx16s");
  EXPECT_EQ(version, "pre-3.1.0-PR1234 (abcdef12)");

  EXPECT_TRUE(FirmwareInterface::parseBootloaderInfo(
      bootloaderImage(desc, "tx16s"), flavour, version));
  EXPECT_EQ(flavour, "tx16s");
  EXPECT_EQ(version, "pre-3.1.0-PR1234 (abcdef12)");
}

TEST(FirmwareInterface, fixedSizeVersionStamps)
{
  // version descriptor at the start of .text, then the labelled stamps,
  // NUL padded to a fixed size (radio/src/stamp.cpp)
  const auto padded = [](QByteArray s, int size) {
    s.resize(size, '\0');
    return s;
  };

  QByteArray colour(0x200, '\x5a');
  colour.append(versionDescriptor("edgetx-tx16s-pre-3.1.0-main (abcdef12)", "main"));
  colour.append(QByteArray(0x100, '\x5a'));
  colour.append("FW\037\033: edgetx-tx16s");
  colour.append('\0');
  colour.append(padded("VERS\037\033: pre-3.1.0-main (abcdef12)", 64));
  colour.append("DATE\037\033: 2026-12-10");
  colour.append('\0');
  colour.append("TIME\037\033: 12:34:56");
  colour.append('\0');
  colour.append(QByteArray(0x100, '\x5a'));

  FirmwareInterface fwColour(colour);
  EXPECT_TRUE(fwColour.isValid());
  EXPECT_EQ(fwColour.getFlavour(), "tx16s");
  EXPECT_EQ(fwColour.getVersion(), "pre-3.1.0-main (abcdef12)");
  EXPECT_EQ(fwColour.getDate(), "2026-12-10");
  EXPECT_EQ(fwColour.getTime(), "12:34:56");

  QByteArray bw(0x200, '\x5a');
  bw.append(versionDescriptor("edgetx-x7-pre-3.1.0-PR1234 (abcdef12)", "PR1234"));
  bw.append(QByteArray(0x100, '\x5a'));
  bw.append(padded("FW\037\033: edgetx-x7\036VERS\037\033: pre-3.1.0-PR1234"
                   "\036GIT#\037\033: abcdef12"
                   "\036DATE\037\033: 2026-12-10 12:34:56",
                   120));
  bw.append(QByteArray(0x100, '\x5a'));

  FirmwareInterface fwBw(bw);
  EXPECT_TRUE(fwBw.isValid());
  EXPECT_EQ(fwBw.getFlavour(), "x7");
  EXPECT_EQ(fwBw.getVersion(), "pre-3.1.0-PR1234");
}

TEST(FirmwareInterface, encodeUF2RoundTrip)
{
  constexpr uint32_t blAddr = 0x08000000;
  constexpr uint32_t rebootAddr = 0x2001fffc;
  constexpr uint32_t fwAddr = 0x90000000;

  // full layout as in CURRENT.UF2: bootloader, reboot block, firmware
  FirmwareInterface::UF2Range bootloader;
  bootloader.addr = blAddr;
  bootloader.payload = QByteArray(64 * 1024, '\x11');

  FirmwareInterface::UF2Range reboot;
  reboot.addr = rebootAddr;
  reboot.payload = "BDFU";
  reboot.reboot = true;
  reboot.rebootAddress = blAddr;

  // labelled version stamps, as in a colour LCD firmware
  FirmwareInterface::UF2Range firmware;
  firmware.addr = fwAddr;
  firmware.payload = QByteArray(1000, '\0');
  firmware.payload.append("FW\037\033: edgetx-tx15");
  firmware.payload.append('\0');
  firmware.payload.append("VERS\037\033: 3.0.0 (abcdef12)");
  firmware.payload.append('\0');
  firmware.payload.append(QByteArray(301, '\x42'));  // not a multiple of 256

  const QByteArray uf2 = FirmwareInterface::encodeUF2({bootloader, reboot, firmware});
  const qsizetype fwBlocks = (firmware.payload.size() + 255) / 256;
  const qsizetype blocks = 256 + 1 + fwBlocks;
  ASSERT_EQ(uf2.size(), blocks * 512);

  const auto field = [&uf2](qsizetype block, int offset) {
    return qFromLittleEndian<uint32_t>(uf2.constData() + block * 512 + offset);
  };

  for (qsizetype i = 0; i < blocks; i++) {
    EXPECT_EQ(field(i, 20), uint32_t(i));       // blockNo
    EXPECT_EQ(field(i, 24), uint32_t(blocks));  // numBlocks
  }

  // the UF2 bootloader expects the reboot block right after 64 KB of
  // bootloader (radio/src/drivers/uf2_ghostfat.cpp)
  EXPECT_EQ(field(0, 12), blAddr);
  EXPECT_EQ(field(255, 12), blAddr + 255 * 256);
  EXPECT_EQ(field(256, 8), 0x00008001u);  // not main flash, extension tags
  EXPECT_EQ(field(256, 12), rebootAddr);
  EXPECT_EQ(field(256, 16), 4u);
  EXPECT_EQ(uf2.mid(256 * 512 + 32, 4), QByteArray("BDFU"));
  EXPECT_EQ(field(256, 36), (0xE60835u << 8) | 8);
  EXPECT_EQ(field(256, 40), blAddr);
  EXPECT_EQ(field(257, 12), fwAddr);
  EXPECT_EQ(field(blocks - 1, 12), fwAddr + uint32_t(fwBlocks - 1) * 256);
  EXPECT_EQ(field(blocks - 1, 16), uint32_t(firmware.payload.size() % 256));

  FirmwareInterface fw(uf2);
  EXPECT_TRUE(fw.isUF2());
  EXPECT_TRUE(fw.isValid());
  EXPECT_EQ(fw.getFlavour(), "tx15");
  EXPECT_EQ(fw.getVersion(), "3.0.0 (abcdef12)");
  EXPECT_EQ(fw.typeFileExtn(), "uf2");
}
