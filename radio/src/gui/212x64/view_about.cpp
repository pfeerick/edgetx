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

#include "edgetx.h"
#include "stamp.h"

#define ABOUT_INDENT 6

// fixed size, so that the version suffix does not change the firmware layout
#define ABOUT_VERSION_1_SIZE 48

#if defined(VERSION_TAG)
const char ABOUT_VERSION_1[ABOUT_VERSION_1_SIZE] = "EdgeTX " "\"" CODENAME "\"" " (" VERSION_DISPLAY ")";
#else
const char ABOUT_VERSION_1[ABOUT_VERSION_1_SIZE] = "EdgeTX (" VERSION_DISPLAY ")";
#endif
const char ABOUT_VERSION_2[] = "Copyright (C) " BUILD_YEAR " EdgeTX";
const char ABOUT_VERSION_3[] = "https://edgetx.org";

void menuAboutView(event_t event)
{
  switch(event)
  {
    case EVT_KEY_BREAK(KEY_ENTER):
    case EVT_KEY_BREAK(KEY_EXIT):
      chainMenu(menuMainView);
      break;
  }

  lcdDrawText(2, 2, STR_ABOUTUS, BOLD);
  lcdDrawSolidHorizontalLine(0, 11, 130, GREY_DEFAULT);

  lcdDrawText(ABOUT_INDENT, 22, ABOUT_VERSION_1);
  lcdDrawText(ABOUT_INDENT, 32, ABOUT_VERSION_2, SMLSIZE);
  lcdDrawText(ABOUT_INDENT, 42, ABOUT_VERSION_3);
}
