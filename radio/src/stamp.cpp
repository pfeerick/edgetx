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

#include "definitions.h"
#include "board.h"
#include "fw_version.h"
#include "build_stamp.h"

#include <string.h>

// The strings below have a fixed size (see fw_version.h): a string that does
// not fit is a compile error ("initializer-string ... is too long").

#define TAB "\037\033"

// "edgetx-<flavour>-<version> (<git hash>)"
#define FW_VERSION_TEXT "edgetx-" FLAVOUR "-" VERSION_DISPLAY " (" GIT_STR ")"

#if defined(COLORLCD)
  const char fw_stamp[]     = "FW" TAB ": edgetx-" FLAVOUR;
  #if defined(VERSION_TAG)
    const char vers_stamp[VERS_STAMP_SIZE] = "VERS" TAB ": " VERSION_DISPLAY " \"" CODENAME "\"";
  #else
    const char vers_stamp[VERS_STAMP_SIZE] = "VERS" TAB ": " VERSION_DISPLAY " (" GIT_STR ")";
  #endif
  const char date_stamp[]   = "DATE" TAB ": " DATE;
  const char time_stamp[]   = "TIME" TAB ": " TIME;
#else // B&W / !COLOR_LCD
  #if defined(VERSION_TAG)
    const char vers_stamp[VERS_STAMP_SIZE] = "FW" TAB ": edgetx-" FLAVOUR "\036VERS" TAB ": " VERSION_DISPLAY "\036NAME" ": " CODENAME "\036DATE" TAB ": " DATE " " TIME;
  #else
    const char vers_stamp[VERS_STAMP_SIZE] = "FW" TAB ": edgetx-" FLAVOUR "\036VERS" TAB ": " VERSION_DISPLAY "\036GIT#" TAB ": " GIT_STR "\036DATE" TAB ": " DATE " " TIME;
  #endif
#endif

#if defined(BOOT)
  #define FW_VERSION_SYMBOL  boot_version
  #define FW_VERSION_SECTION ".bootversiondata"
#else
  #define FW_VERSION_SYMBOL  firmware_version
  #define FW_VERSION_SECTION ".fwversiondata"
#endif

#if defined(FW_VERSION_PLAIN)
__SECTION_USED(FW_VERSION_SECTION) const char FW_VERSION_SYMBOL[] = FW_VERSION_TEXT;
  #define FW_VERSION_SYMBOL_TEXT FW_VERSION_SYMBOL
#else
__SECTION_USED(FW_VERSION_SECTION) const fw_version_t FW_VERSION_SYMBOL = {
  FW_VERSION_TEXT,
  FW_VERSION_MAGIC,
  FW_VERSION_STRUCT_VERSION,
  VERSION_MAJOR,
  VERSION_MINOR,
  VERSION_REVISION,
  VERSION_SUFFIX_NAME,
};
  #define FW_VERSION_SYMBOL_TEXT FW_VERSION_SYMBOL.text
#endif

/**
 * Tries to find EdgeTX or OpenTX version in the first 1024 byte of either firmware/bootloader (the one not running) or the buffer
 * @param buffer If non-null find the firmware version in the buffer instead
 */
const char * getFirmwareVersion(const uint8_t* buffer)
{
  if(buffer == nullptr) {
#if defined(STM32) && !defined(SIMU)
  #if defined(BOOT) && !defined(FIRMWARE_QSPI)
    buffer = (const uint8_t *)(FIRMWARE_ADDRESS + BOOTLOADER_SIZE);
  #else
    buffer = (const uint8_t *)FIRMWARE_ADDRESS;
  #endif
#else
    return FW_VERSION_SYMBOL_TEXT;
#endif
  }

  for (int i = 0; i < 1024; i++) {
    if ((memcmp(buffer + i, "edgetx-", 7) == 0)
        || memcmp(buffer + i, "opentx-", 7) == 0) {
      return (const char*)buffer + i;
    }
  }
  return nullptr;
}

const fw_version_t * getFirmwareVersionDesc(const uint8_t* buffer)
{
  const char* text = getFirmwareVersion(buffer);
  if (!text || ((uintptr_t)text & 3) != 0) return nullptr;

  auto desc = (const fw_version_t*)text;
  if (desc->magic != FW_VERSION_MAGIC ||
      desc->struct_version < FW_VERSION_STRUCT_VERSION)
    return nullptr;

  return desc;
}

const char * splitFirmwareVersion(const char* text, char* flavour, size_t size)
{
  text += sizeof("edgetx-") - 1;

  size_t len = 0;
  while (text[len] && text[len] != '-') {
    if (len < size - 1) flavour[len] = text[len];
    len++;
  }
  flavour[len < size - 1 ? len : size - 1] = '\0';

  return text[len] == '-' ? text + len + 1 : text + len;
}

const char * formatShortFirmwareVersion(char* buf, size_t size,
                                        const char* text,
                                        const char* suffix)
{
  // Copy "<flavour>-<version>" up to the space before the git hash. With a
  // suffix, carry on from the suffix after "<flavour>-" instead (a suffix has
  // no spaces). Kept small: B&W bootloaders have a 32K slot.
  char* p = buf;
  char* const end = buf + size - 1;
  bool flavourDone = false;

  text += sizeof("edgetx-") - 1;
  while (p < end && *text && *text != ' ') {
    const char c = *text++;
    *p++ = c;
    if (c == '-' && !flavourDone) {
      flavourDone = true;
      if (suffix && *suffix) text = suffix;
    }
  }
  *p = '\0';
  return buf;
}
