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
#include <stddef.h>
#include <stdint.h>
#include "stamp.h"

// Version descriptor at the start of the firmware and bootloader .text
// (sections .fwversiondata and .bootversiondata).
//
// It has a fixed size, so that the version (e.g. the "PR1234" or "main"
// suffix) does not move the rest of the image. It starts with the version
// string "edgetx-<flavour>-<version> (<git hash>)", which older bootloaders
// and Companion find by searching for "edgetx-". The fields after it are
// only those that cannot be read from the string (splitFirmwareVersion()).
//
// B&W bootloaders have only the string, unpadded (FW_VERSION_PLAIN): their
// 32K slot has no room to spare, nothing reads the fields of a bootloader's
// descriptor, and the firmware ELF pads the bootloader to BOOTLOADER_SIZE,
// so its length moves nothing. Colour bootloaders keep the descriptor.
#define FW_VERSION_MAGIC          0x56585445u  // "ETXV"
#define FW_VERSION_STRUCT_VERSION 1

#define FW_VERSION_TEXT_SIZE      72

// VERSION_SUFFIX_MAX_LENGTH (cmake/Version.cmake) + 1, rounded up
#define FW_VERSION_SUFFIX_SIZE    16

struct fw_version_t {
  char     text[FW_VERSION_TEXT_SIZE];       // "edgetx-tx16s-pre-3.1.0-main (abcdef12)"
  uint32_t magic;                            // FW_VERSION_MAGIC
  uint8_t  struct_version;                   // FW_VERSION_STRUCT_VERSION
  uint8_t  major;
  uint8_t  minor;
  uint8_t  revision;

  char     suffix[FW_VERSION_SUFFIX_SIZE];   // "main", "PR1234", "" if tagged
};

static_assert(offsetof(fw_version_t, magic) == FW_VERSION_TEXT_SIZE,
              "fw_version_t layout changed");
static_assert(sizeof(fw_version_t) == 96, "fw_version_t layout changed");

// Labelled version strings, read by Companion (FW, VERS, DATE, TIME labels).
// They have a fixed size too.
#if defined(COLORLCD)
#define VERS_STAMP_SIZE 64
extern const char fw_stamp[];
extern const char vers_stamp[VERS_STAMP_SIZE];
extern const char date_stamp[];
extern const char time_stamp[];
#else
#define VERS_STAMP_SIZE 120
extern const char vers_stamp[VERS_STAMP_SIZE];
#endif

// Version of the running image
#if defined(BOOT) && !defined(COLORLCD)
#define FW_VERSION_PLAIN
extern const char boot_version[];
#elif defined(BOOT)
extern const fw_version_t boot_version;
#else
extern const fw_version_t firmware_version;
#endif

/**
 * Tries to find the EdgeTX or OpenTX version string in the first 1024 bytes
 * of either firmware/bootloader (the one not running) or the buffer
 * @param buffer If non-null find the firmware version in the buffer instead
 *               (in the simulator, nullptr gives the running image's)
 */
const char * getFirmwareVersion(const uint8_t* buffer = nullptr);

/**
 * Like getFirmwareVersion(), but returns the whole version descriptor.
 * Returns nullptr for images that only have the version string (older
 * than the descriptor) or no version at all, and if the descriptor is not
 * 4-byte aligned in the buffer.
 */
const fw_version_t * getFirmwareVersionDesc(const uint8_t* buffer = nullptr);

/**
 * Splits a version string "edgetx-<flavour>-<version> (<git hash>)" (or
 * "opentx-..."): copies the flavour to flavour[size] and returns the part
 * after it, "<version> (<git hash>)".
 */
const char * splitFirmwareVersion(const char* text, char* flavour, size_t size);

/**
 * Short version for 128 px wide screens, without the git hash, in buf[size]:
 * "<flavour>-<suffix>" ("x7-PR1234"), or "<flavour>-<version>" for releases
 * and images without a version descriptor (suffix nullptr or empty, e.g.
 * "x7-v3.1.0", "x7-pre-2.11.0"). text is the version string
 * "edgetx-<flavour>-<version> (<git hash>)" (or "opentx-..."), as returned
 * by getFirmwareVersion().
 */
const char * formatShortFirmwareVersion(char* buf, size_t size,
                                        const char* text,
                                        const char* suffix);
