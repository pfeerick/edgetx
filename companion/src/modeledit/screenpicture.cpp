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

#include "screenpicture.h"

#include <QPainter>

// based on sliders.cpp, trims.cpp and theme_manager.cpp in radio/src/gui/colorlcd

namespace {

// Black is what gets the color in the pictures of the radio
QPixmap tinted(const QString & file, const QColor & color)
{
  QImage image = QImage(file).convertToFormat(QImage::Format_ARGB32);
  for (int y = 0; y < image.height(); y++) {
    QRgb * line = reinterpret_cast<QRgb *>(image.scanLine(y));
    for (int x = 0; x < image.width(); x++)
      line[x] = qRgba(color.red(), color.green(), color.blue(), 255 - qGray(line[x]));
  }
  return QPixmap::fromImage(image);
}

}  // namespace

QSize ScreenPicture::size() const
{
  return topBarOnly ? QSize(geometry.lcd.width(), geometry.headerHeight) : geometry.lcd;
}

QColor ScreenPicture::color(int index) const
{
  return QColor(themeColors.value(index));
}

void ScreenPicture::paint(QPainter & painter) const
{
  painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);

  if (!topBarOnly) {
    painter.fillRect(QRect(QPoint(0, 0), geometry.lcd), color(COLOR_SECONDARY3));
    if (!background.isNull())
      painter.drawPixmap(QRect(QPoint(0, 0), background.size()), background);

    for (const auto & panel : panels)
      painter.fillRect(panel.first, QColor(panel.second));
    for (const auto & item : geometry.items)
      paintItem(painter, item);
  }

  paintTopBar(painter);
}

void ScreenPicture::paintTopBar(QPainter & painter) const
{
  const int height = geometry.headerHeight;

  if (geometry.topBar) {
    painter.fillRect(QRect(0, 0, geometry.lcd.width(), height), color(COLOR_SECONDARY1));
    painter.setPen(color(COLOR_PRIMARY2));
    QFont font = painter.font();
    font.setPixelSize(std::max(1, geometry.fontHeight * 6 / 10));
    painter.setFont(font);
    for (const auto & widget : topBarWidgets)
      painter.drawText(widget.first, Qt::AlignCenter, QFontMetrics(font).elidedText(widget.second, Qt::ElideRight, widget.first.width() - 4));
  }

  if (geometry.logo) {
    painter.drawPixmap(QRect(0, 0, height, height), tinted(":/colorlcd/mask_topbar_left.png", color(COLOR_FOCUS)));
    const int icon = height * 2 / 3;
    painter.drawPixmap(QRect((height - ScreenGeometry::scaled(geometry.lcd, 4) - icon) / 2, (height - icon) / 2, icon, icon),
                       tinted(":/colorlcd/mask_icon_edgetx.png", color(COLOR_PRIMARY2)));
  }
}

void ScreenPicture::paintKnob(QPainter & painter, const QPoint & pos, bool trim, bool vertical) const
{
  const int size = geometry.iconSize - 2;
  const int radius = ScreenGeometry::scaled(geometry.lcd, 3);

  QColor shadow = color(COLOR_PRIMARY1);
  shadow.setAlphaF(0.4f);
  painter.setPen(Qt::NoPen);
  painter.setBrush(shadow);
  painter.drawRoundedRect(QRect(pos + QPoint(2, 2), QSize(size, size)), radius, radius);
  painter.setBrush(color(COLOR_FOCUS));
  painter.drawRoundedRect(QRect(pos + QPoint(1, 1), QSize(size, size)), radius, radius);

  if (trim) {
    const int line = size > 15 ? 2 : 1;
    const int from = size / 5 + 1;
    const int length = geometry.iconSize - 2 * from;
    const int first = (size - 2 * line) / 3 + 1;
    for (int at : {first, size + 2 - first - line}) {
      const QRect bar = vertical ? QRect(from, at, length, line) : QRect(at, from, line, length);
      painter.fillRect(bar.translated(pos), Qt::white);
    }
  }
}

void ScreenPicture::paintItem(QPainter & painter, const ScreenGeometry::Item & item) const
{
  const QRect & r = item.rect;
  const int icon = geometry.iconSize;
  const QColor lines = color(COLOR_SECONDARY1);
  const int length = (item.vertical ? r.height() : r.width()) - icon;
  const QPoint middle = r.topLeft() + (item.vertical ? QPoint(0, length / 2) : QPoint(length / 2, 0));

  switch (item.type) {
    case ScreenGeometry::Slider: {
      const int step = geometry.lcd.width() == 320 ? 3 : geometry.lcd.width() == 800 ? 5 : 4;
      const int count = length / step;
      const int inset = ScreenGeometry::scaled(geometry.lcd, 2);
      for (int i = 0; i <= count; i++) {
        const int from = i == 0 || i == count / 2 || i == count ? 0 : inset;
        const int width = icon - 4 - 2 * from;
        const QRect tick = item.vertical ? QRect(2 + from, icon / 2 + i * step, width, 1) : QRect(icon / 2 + i * step, 2 + from, 1, width);
        painter.fillRect(tick.translated(r.topLeft()), lines);
      }
      paintKnob(painter, middle, false, item.vertical);
      break;
    }

    case ScreenGeometry::Trim: {
      const int width = icon - 2 - 2 * ScreenGeometry::scaled(geometry.lcd, 4);
      const int side = (icon - width) / 2;
      const QRect bar = item.vertical ? QRect(side, icon / 2, width, length + 1) : QRect(icon / 2, side, length + 1, width);
      painter.setPen(Qt::NoPen);
      painter.setBrush(lines);
      painter.drawRoundedRect(bar.translated(r.topLeft()), width / 2.0, width / 2.0);
      paintKnob(painter, middle, true, item.vertical);
      break;
    }

    case ScreenGeometry::MultiPos: {
      const int step = ScreenGeometry::scaled(geometry.lcd, 12);
      QFont font = painter.font();
      font.setPixelSize(step);
      painter.setFont(font);
      paintKnob(painter, r.topLeft() + QPoint(step / 4 - 1, 0), false, false);
      for (int i = 0; i < 6; i++) {
        painter.setPen(i == 0 ? color(COLOR_PRIMARY2) : lines);
        painter.drawText(QRect(r.x() + step / 4 - 1 + i * step, r.y(), icon, icon), Qt::AlignCenter, QString::number(i + 1));
      }
      break;
    }

    case ScreenGeometry::FlightMode: {
      QFont font = painter.font();
      font.setPixelSize(geometry.fontHeight * 3 / 4);
      painter.setFont(font);
      painter.setPen(lines);
      painter.drawText(r, Qt::AlignCenter, flightMode);
      break;
    }
  }
}
