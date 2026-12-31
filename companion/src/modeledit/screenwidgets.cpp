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

#include "screenwidgets.h"
#include "eeprominterface.h"
#include "filtereditemmodels.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

constexpr unsigned int RGB_COLOR {0x80000000};
constexpr unsigned int OTHER_COLOR {0xFFFFFFFF};

constexpr int FRAME_ALPHA {110};

QString cssColor(const QColor & c, int alpha)
{
  return QString("rgba(%1, %2, %3, %4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha);
}

QIcon colorIcon(QRgb rgb)
{
  QPixmap pixmap(16, 16);
  pixmap.fill(QColor(rgb));
  return QIcon(pixmap);
}

void addColor(QComboBox * combo, const QString & text, QRgb rgb, unsigned int value)
{
  combo->addItem(colorIcon(rgb), text, value);
}

// Keeps a value that isn't in the list
void selectValue(QComboBox * combo, unsigned int value)
{
  int index = combo->findData(value);
  if (index < 0) {
    combo->addItem(QObject::tr("Unknown (%1)").arg(value), value);
    index = combo->count() - 1;
  }
  combo->setCurrentIndex(index);
}

}  // namespace

WidgetDefinition ScreenEditorContext::widget(const std::string & name) const
{
  for (const auto & def : widgets) {
    if (def.name == name)
      return def;
  }
  return WidgetDefinition();
}

QString ScreenEditorContext::title(const std::string & name) const
{
  const WidgetDefinition def = widget(name);
  return def.isValid() ? def.title : QString::fromStdString(name);
}

QRgb ScreenEditorContext::color(unsigned int value) const
{
  if (value & RGB_COLOR)
    return value & 0xFFFFFF;
  return ScreenDefinitions::isFixedColor(value) ? ScreenDefinitions::fixedColor(value) : themeColors.value(value);
}

/*
    ScreenOptionsEditor
*/

ScreenOptionsEditor::ScreenOptionsEditor(QWidget * parent, const ScreenEditorContext & context) :
  QWidget(parent),
  context(context),
  content(nullptr)
{
  QVBoxLayout * layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
}

void ScreenOptionsEditor::clear()
{
  if (content) {
    // may be called from a signal of one of the editors
    content->hide();
    layout()->removeWidget(content);
    content->deleteLater();
    content = nullptr;
  }
}

void ScreenOptionsEditor::setOptions(const QVector<ScreenOption> & options, const ZoneOptionValueTyped * values)
{
  clear();

  content = new QWidget(this);
  QFormLayout * form = new QFormLayout(content);
  form->setContentsMargins(0, 0, 0, 0);
  form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

  for (int i = 0; i < options.size() && i < MAX_WIDGET_OPTIONS; i++) {
    QWidget * editor = createEditor(options.at(i), i, values[i]);
    form->addRow(options.at(i).name, editor);
  }

  layout()->addWidget(content);
}

QWidget * ScreenOptionsEditor::createEditor(const ScreenOption & option, int index, const ZoneOptionValueTyped & value)
{
  if (!option.known)
    return new QLabel(tr("Only the radio can change this"), content);

  const auto addList = [&](const QStringList & texts, unsigned int first) {
    QComboBox * combo = new QComboBox(content);
    for (int i = 0; i < texts.size(); i++)
      combo->addItem(texts.at(i), first + i);
    selectValue(combo, value.value.unsignedValue);
    connect(combo, &QComboBox::activated, this, [=]() {
      ZoneOptionValueTyped changed = value;
      changed.value.unsignedValue = combo->currentData().toUInt();
      emit optionChanged(index, changed);
    });
    return combo;
  };

  switch (option.type) {
    case ZoneOption::Bool: {
      QCheckBox * box = new QCheckBox(content);
      box->setChecked(value.value.boolValue);
      // the Windows 11 style draws a box without text wider than its size hint
      box->setMinimumSize(box->sizeHint() + QSize(4, 2));
      connect(box, &QCheckBox::toggled, this, [=](bool checked) {
        ZoneOptionValueTyped changed = value;
        changed.value.boolValue = checked;
        emit optionChanged(index, changed);
      });
      return box;
    }

    case ZoneOption::Integer:
    case ZoneOption::Slider: {
      const bool isSigned = option.type == ZoneOption::Integer;
      const int current = isSigned ? value.value.signedValue : (int)value.value.unsignedValue;
      QSpinBox * box = new QSpinBox(content);
      box->setRange(std::min(option.min, current), std::max(option.max, current));
      box->setValue(current);
      connect(box, &QSpinBox::valueChanged, this, [=](int number) {
        ZoneOptionValueTyped changed = value;
        if (isSigned)
          changed.value.signedValue = number;
        else
          changed.value.unsignedValue = number;
        emit optionChanged(index, changed);
      });
      return box;
    }

    case ZoneOption::String: {
      QLineEdit * edit = new QLineEdit(QString::fromStdString(value.value.stringValue), content);
      edit->setMinimumWidth(200);
      connect(edit, &QLineEdit::textEdited, this, [=](const QString & text) {
        ZoneOptionValueTyped changed = value;
        changed.value.stringValue = text.toStdString();
        emit optionChanged(index, changed);
      });
      return edit;
    }

    case ZoneOption::File: {
      QComboBox * combo = new QComboBox(content);
      const QString current = QString::fromStdString(value.value.stringValue);
      combo->addItem("");
      if (!context.sdPath.isEmpty())
        combo->addItems(QDir(context.sdPath + "/" + option.path).entryList(QDir::Files, QDir::Name | QDir::IgnoreCase));
      if (combo->findText(current) < 0)
        combo->addItem(current);
      combo->setCurrentIndex(combo->findText(current));
      connect(combo, &QComboBox::activated, this, [=]() {
        ZoneOptionValueTyped changed = value;
        changed.value.stringValue = combo->currentText().toStdString();
        emit optionChanged(index, changed);
      });
      return combo;
    }

    case ZoneOption::Source: {
      QComboBox * combo = new QComboBox(content);
      combo->setModel(context.sources);
      combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
      // shown if it isn't in the list, such as a sensor that was removed
      combo->setPlaceholderText(value.value.sourceValue.toString(context.model, context.generalSettings));
      combo->setCurrentIndex(combo->findData(value.value.sourceValue.toValue()));
      connect(combo, &QComboBox::activated, this, [=]() {
        ZoneOptionValueTyped changed = value;
        changed.value.sourceValue = RawSource(combo->currentData().toInt());
        emit optionChanged(index, changed);
      });
      return combo;
    }

    case ZoneOption::Color:
      return createColorEditor(option, index, value);

    case ZoneOption::TextSize:
      return addList(ScreenDefinitions::textSizes(), 0);

    case ZoneOption::Align:
      return addList(ScreenDefinitions::alignments(), 0);

    case ZoneOption::Choice:
      return addList(option.choices, 1);

    case ZoneOption::Timer: {
      QStringList timers;
      for (int i = 0; i < context.timers; i++)
        timers << RawSource(SOURCE_TYPE_TIMER, i + 1).toString(context.model, context.generalSettings);
      return addList(timers, 0);
    }

    case ZoneOption::Switch: {
      QComboBox * combo = new QComboBox(content);
      const RawSwitch current = ScreenDefinitions::switchNumbered((int)value.value.unsignedValue);
      combo->setModel(context.switches);
      combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
      // shown if it isn't in the list
      combo->setPlaceholderText(current.toString(Board::BOARD_UNKNOWN, context.generalSettings, context.model));
      combo->setCurrentIndex(combo->findData(current.toValue()));
      connect(combo, &QComboBox::activated, this, [=]() {
        ZoneOptionValueTyped changed = value;
        changed.value.unsignedValue = ScreenDefinitions::switchNumber(RawSwitch(combo->currentData().toInt()));
        emit optionChanged(index, changed);
      });
      return combo;
    }

    default:
      return new QLabel(tr("Only the radio can change this"), content);
  }
}

QComboBox * ScreenOptionsEditor::createColorEditor(const ScreenOption & option, int index, const ZoneOptionValueTyped & value)
{
  QComboBox * combo = new QComboBox(content);
  const QStringList names = ScreenDefinitions::themeColors();
  const unsigned int current = value.value.colorValue;

  for (int i = 0; i < names.size(); i++)
    addColor(combo, names.at(i), context.themeColors.value(i), i);

  if (current & RGB_COLOR)
    addColor(combo, QColor(current & 0xFFFFFF).name().toUpper(), current & 0xFFFFFF, current);
  else if (ScreenDefinitions::isFixedColor(current))
    addColor(combo, QColor(ScreenDefinitions::fixedColor(current)).name().toUpper(), ScreenDefinitions::fixedColor(current), current);

  selectValue(combo, current);
  combo->addItem(tr("Other color..."), OTHER_COLOR);

  connect(combo, &QComboBox::activated, this, [=]() {
    unsigned int chosen = combo->currentData().toUInt();
    if (chosen == OTHER_COLOR) {
      const QColor initial = combo->itemIcon(combo->findData(current)).pixmap(16, 16).toImage().pixelColor(0, 0);
      const QColor color = QColorDialog::getColor(initial, this, option.name);
      if (!color.isValid()) {
        combo->setCurrentIndex(combo->findData(current));
        return;
      }
      chosen = ScreenDefinitions::rgbColor(color.rgb());
    }
    ZoneOptionValueTyped changed = value;
    changed.value.colorValue = chosen;
    emit optionChanged(index, changed);
  });

  return combo;
}

/*
    ScreenZonesView
*/

ScreenZonesView::ScreenZonesView(QWidget * parent, const QSize & size) :
  QWidget(parent),
  group(new QButtonGroup(this))
{
  setFixedSize(size);
  connect(group, &QButtonGroup::idClicked, this, &ScreenZonesView::currentChanged);
}

void ScreenZonesView::setZones(const QVector<QRect> & rects, const ScreenPicture & picture)
{
  this->rects = rects;
  this->picture = picture;

  while (buttons.size() > rects.size()) {
    QPushButton * button = buttons.takeLast();
    group->removeButton(button);
    delete button;
  }

  while (buttons.size() < rects.size()) {
    QPushButton * button = new QPushButton(this);
    button->setCheckable(true);
    button->setAutoDefault(false);
    // or a long name would get the button more space than its zone has
    button->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    group->addButton(button, buttons.size());
    buttons << button;
    button->show();
  }

  if (current() < 0 && !buttons.isEmpty())
    setCurrent(0);

  updateTopBarButtons();
  placeButtons();
  update();
}

void ScreenZonesView::updateTopBarButtons()
{
  const auto & widgets = picture.topBarWidgets;

  while (topBarButtons.size() > widgets.size())
    delete topBarButtons.takeLast();

  while (topBarButtons.size() < widgets.size()) {
    const int index = topBarButtons.size();
    QPushButton * button = new QPushButton(this);
    button->setAutoDefault(false);
    button->setFocusPolicy(Qt::NoFocus);
    button->setCursor(Qt::PointingHandCursor);
    connect(button, &QPushButton::clicked, this, [=]() { emit topBarClicked(index); });
    topBarButtons << button;
    button->show();
  }

  const QColor frame = picture.color(ScreenPicture::COLOR_PRIMARY2);
  for (int i = 0; i < topBarButtons.size(); i++) {
    const QString name = widgets.at(i).second.isEmpty() ? tr("None") : widgets.at(i).second;
    const QString text = tr("Top bar widget %1: %2. Click to edit").arg(i + 1).arg(name);
    topBarButtons.at(i)->setStyleSheet(QString("QPushButton { border: 1px solid %1; background: transparent; }"
                                               "QPushButton:hover { border-color: %2; }")
                                       .arg(cssColor(frame, FRAME_ALPHA), cssColor(frame, 255)));
    topBarButtons.at(i)->setToolTip(text);
    topBarButtons.at(i)->setAccessibleName(text);
  }
}

void ScreenZonesView::styleButton(QPushButton * button, bool used)
{
  const auto css = [&](int index, int alpha) { return cssColor(picture.color(index), alpha); };
  // on the bar as the radio writes there, on a view so that it can be read on any background
  const bool bar = picture.topBarOnly;
  const int text = bar ? ScreenPicture::COLOR_PRIMARY2 : ScreenPicture::COLOR_PRIMARY1;
  const int fill = bar ? ScreenPicture::COLOR_SECONDARY1 : ScreenPicture::COLOR_SECONDARY3;
  const int chosen = bar ? ScreenPicture::COLOR_PRIMARY2 : ScreenPicture::COLOR_FOCUS;
  button->setStyleSheet(QString("QPushButton { border: 1px solid %1; background: %2; color: %3; }"
                                "QPushButton:checked { border: 3px solid %4; font-weight: bold; }"
                                "QPushButton:focus { background: %5; }")
                        .arg(css(text, FRAME_ALPHA), css(fill, used ? 190 : 0), css(text, 255), css(chosen, 255), css(fill, used ? 230 : 60)));
}

void ScreenZonesView::setText(int index, const QString & text)
{
  QPushButton * button = buttons.value(index);
  if (!button)
    return;
  button->setText(button->fontMetrics().elidedText(text, Qt::ElideRight, button->width() - 8).replace("&", "&&"));
  styleButton(button, !text.isEmpty());
  button->setToolTip(text);
  button->setAccessibleName(tr("Zone %1: %2").arg(index + 1).arg(text));
}

int ScreenZonesView::current() const
{
  return group->checkedId();
}

void ScreenZonesView::setCurrent(int index)
{
  if (QAbstractButton * button = group->button(index))
    button->setChecked(true);
}

void ScreenZonesView::paintEvent(QPaintEvent *)
{
  const QSize size = picture.size();
  if (size.isEmpty())
    return;
  QPainter painter(this);
  painter.scale(qreal(width()) / size.width(), qreal(height()) / size.height());
  painter.setClipRect(QRect(QPoint(0, 0), size));
  picture.paint(painter);
}

void ScreenZonesView::resizeEvent(QResizeEvent * event)
{
  QWidget::resizeEvent(event);
  placeButtons();
}

void ScreenZonesView::placeButtons()
{
  for (int i = 0; i < buttons.size(); i++)
    buttons.at(i)->setGeometry(scaled(rects.at(i)));
  for (int i = 0; i < topBarButtons.size(); i++)
    topBarButtons.at(i)->setGeometry(scaled(picture.topBarWidgets.at(i).first));
}

QRect ScreenZonesView::scaled(const QRect & r) const
{
  const QSize extent = picture.size();
  // from the edges, so that no gaps are left by rounding
  const int x1 = r.x() * width() / extent.width();
  const int y1 = r.y() * height() / extent.height();
  const int x2 = (r.x() + r.width()) * width() / extent.width();
  const int y2 = (r.y() + r.height()) * height() / extent.height();
  return QRect(x1, y1, x2 - x1, y2 - y1);
}

/*
    ScreenWidgetsEditor
*/

ScreenWidgetsEditor::ScreenWidgetsEditor(QWidget * parent, const ScreenEditorContext & context, const QSize & viewSize) :
  QWidget(parent),
  context(context)
{
  QVBoxLayout * layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);

  view = new ScreenZonesView(this, viewSize);
  layout->addWidget(view);

  details = new QWidget(this);
  form = new QFormLayout(details);
  form->setContentsMargins(0, 0, 0, 0);
  form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);

  widgetCombo = new QComboBox(details);
  widgetCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
  form->addRow(tr("Widget"), widgetCombo);
  layout->addWidget(details);

  note = new QLabel(this);
  note->setWordWrap(true);
  layout->addWidget(note);

  options = new ScreenOptionsEditor(this, context);
  layout->addWidget(options);
  layout->addStretch();

  connect(view, &ScreenZonesView::currentChanged, this, [=](int index) {
    updateZone();
    emit currentChanged(index);
  });
  connect(view, &ScreenZonesView::topBarClicked, this, &ScreenWidgetsEditor::topBarClicked);
  connect(widgetCombo, &QComboBox::activated, this, &ScreenWidgetsEditor::onWidgetChosen);
  connect(options, &ScreenOptionsEditor::optionChanged, this, &ScreenWidgetsEditor::onOptionChanged);
}

void ScreenWidgetsEditor::addZoneSetting(const QString & label, QWidget * editor)
{
  form->insertRow(0, label, editor);
}

void ScreenWidgetsEditor::setZones(ZonePersistentData * zones, const QVector<QRect> & rects, const ScreenPicture & picture)
{
  this->zones = zones;
  count = rects.size();
  view->setZones(rects, picture);
  for (int i = 0; i < count; i++)
    view->setText(i, context.title(zones[i].widgetName));
  updateZone();
}

int ScreenWidgetsEditor::current() const
{
  return view->current();
}

void ScreenWidgetsEditor::setCurrent(int index)
{
  view->setCurrent(index);
  updateZone();
  emit currentChanged(current());
}

ZonePersistentData * ScreenWidgetsEditor::zone() const
{
  const int index = current();
  return zones && index >= 0 && index < count ? &zones[index] : nullptr;
}

void ScreenWidgetsEditor::updateZone()
{
  const ZonePersistentData * data = zone();

  details->setVisible(data);
  options->clear();
  note->hide();
  if (!data)
    return;

  const QString name = QString::fromStdString(data->widgetName);
  const WidgetDefinition def = context.widget(data->widgetName);

  widgetCombo->clear();
  widgetCombo->addItem(tr("None"), QString());
  for (const auto & widget : context.widgets)
    widgetCombo->addItem(widget.title, QString::fromStdString(widget.name));
  if (!data->isEmpty() && !def.isValid())
    widgetCombo->addItem(name, name);
  widgetCombo->setCurrentIndex(widgetCombo->findData(name));

  if (data->isEmpty())
    return;

  if (!def.isValid()) {
    note->setText(tr("This widget is not part of the radio, and could not be read from the SD card folder of the radio profile. Its settings are kept."));
    note->show();
  }
  else if (!def.optionsKnown) {
    note->setText(tr("The settings of this widget cannot be read from its script. They are kept, use the radio to change them."));
    note->show();
  }
  else {
    // shows what the radio would make of it, the model only changes when something is edited
    ZonePersistentData shown = *data;
    ScreenOperations::completeOptions(shown, def);
    options->setOptions(def.options, shown.widgetData.options);
    emit rebuilt();
  }
}

void ScreenWidgetsEditor::onWidgetChosen()
{
  ZonePersistentData * data = zone();
  const std::string name = widgetCombo->currentData().toString().toStdString();
  if (!data || name == data->widgetName)
    return;

  const WidgetDefinition def = context.widget(name);
  if (def.isValid())
    ScreenOperations::setWidget(*data, def);
  else
    data->clear();

  view->setText(current(), context.title(data->widgetName));
  updateZone();
  emit modified();
}

void ScreenWidgetsEditor::onOptionChanged(int index, const ZoneOptionValueTyped & value)
{
  ZonePersistentData * data = zone();
  if (!data)
    return;

  // the radio needs those before it too
  ScreenOperations::completeOptions(*data, context.widget(data->widgetName));
  const bool refresh = value.type == ZOV_Color;
  data->widgetData.options[index] = value;
  if (refresh)
    updateZone();  // a new color has to be added to the list
  emit modified();
}
