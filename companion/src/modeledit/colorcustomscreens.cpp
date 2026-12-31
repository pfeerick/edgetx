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

#include "colorcustomscreens.h"
#include "appdata.h"
#include "compounditemmodels.h"
#include "filtereditemmodels.h"
#include "radiothemes.h"
#include "widgetscripts.h"

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>

namespace {

constexpr int VIEW_WIDTH {480};
constexpr int VIEW_HEIGHT {400};

QSize screenSize(Firmware * firmware)
{
  const Board::Type board = firmware->getBoard();
  const QSize lcd(Boards::getCapability(board, Board::LcdWidth), Boards::getCapability(board, Board::LcdHeight));
  return lcd.scaled(VIEW_WIDTH, VIEW_HEIGHT, Qt::KeepAspectRatio);
}

QSize topBarSize(Firmware * firmware, int zones)
{
  const ScreenGeometry geometry = ScreenGeometry::topBarOnly(firmware->getBoard());
  const int width = std::max(VIEW_WIDTH, (zones + 1) * 100);
  return QSize(width, width * geometry.headerHeight / geometry.lcd.width());
}

ScreenPicture emptyPicture(const ScreenEditorContext & context)
{
  ScreenPicture picture;
  picture.themeColors = context.themeColors;
  picture.background = context.background;
  return picture;
}

}  // namespace

/*
    UserInterfacePanel
*/

UserInterfacePanel::UserInterfacePanel(QWidget * parent, ModelData & model, GeneralSettings & generalSettings, Firmware * firmware,
                                       const ScreenEditorContext & context):
  ModelPanel(parent, model, generalSettings, firmware),
  context(context)
{
  QVBoxLayout * layout = new QVBoxLayout(this);
  layout->addWidget(new QLabel(QString("<b>%1</b>").arg(tr("Top Bar")), this));

  editor = new ScreenWidgetsEditor(this, context, topBarSize(firmware, zones()));
  width = new QComboBox(this);
  editor->addZoneSetting(tr("Width"), width);
  layout->addWidget(editor);

  connect(width, &QComboBox::activated, this, &UserInterfacePanel::onWidthChosen);
  connect(editor, &ScreenWidgetsEditor::currentChanged, this, &UserInterfacePanel::updateWidth);
  connect(editor, &ScreenWidgetsEditor::modified, this, &UserInterfacePanel::modified);
  connect(editor, &ScreenWidgetsEditor::rebuilt, this, [=]() { disableMouseScrolling(); });

  update();
}

int UserInterfacePanel::zones() const
{
  return firmware->getCapability(TopBarZones);
}

QVector<int> UserInterfacePanel::widths() const
{
  QVector<int> list;
  for (int i = 0; i < zones(); i++)
    list << model->topbarWidgetWidth[i];
  return list;
}

void UserInterfacePanel::update()
{
  ScreenPicture picture = emptyPicture(context);
  picture.geometry = ScreenGeometry::topBarOnly(firmware->getBoard());
  picture.topBarOnly = true;

  editor->setZones(model->topBarData.zones, ScreenGeometry::topBarZones(firmware->getBoard(), *model), picture);
  updateWidth();
  disableMouseScrolling();
}

void UserInterfacePanel::selectWidget(int index)
{
  editor->setCurrent(index);
}

void UserInterfacePanel::updateWidth()
{
  const int index = editor->current();
  if (index < 0)
    return;

  int available = zones();
  for (int i = 0; i < index; i++)
    available -= model->topbarWidgetWidth[i];

  width->clear();
  for (int i = 1; i <= available; i++)
    width->addItem(QString::number(i), i);
  width->setCurrentIndex(width->findData(model->topbarWidgetWidth[index]));
}

void UserInterfacePanel::onWidthChosen()
{
  const QVector<int> before = widths();
  const QVector<int> after = ScreenOperations::topBarWidths(before, zones(), editor->current(), width->currentData().toInt());
  if (after == before)
    return;

  int lost = 0;
  for (int i = 0; i < after.size(); i++) {
    if (after.at(i) == 0 && !model->topBarData.zones[i].isEmpty())
      lost++;
  }

  if (lost > 0 && QMessageBox::question(this, CPN_STR_APP_NAME, tr("%n widget(s) will be removed as there is no space left. Continue?", nullptr, lost)) != QMessageBox::Yes) {
    updateWidth();
    return;
  }

  ScreenOperations::setTopBarWidths(*model, after);
  update();
  emit modified();
}

/*
    CustomScreenPanel
*/

CustomScreenPanel::CustomScreenPanel(QWidget * parent, ModelData & model, int index, GeneralSettings & generalSettings, Firmware * firmware,
                                     const ScreenEditorContext & context):
  ModelPanel(parent, model, generalSettings, firmware),
  context(context),
  screen(model.customScreens.customScreenData[index])
{
  QHBoxLayout * layout = new QHBoxLayout(this);
  layout->setSpacing(24);

  QVBoxLayout * left = new QVBoxLayout();
  QFormLayout * form = new QFormLayout();

  layoutCombo = new QComboBox(this);
  layoutCombo->setIconSize(QSize(48, 32));
  for (const auto & def : ScreenDefinitions::layouts()) {
    const QString id = QString::fromStdString(def.id);
    layoutCombo->addItem(QIcon(QString(":/layouts/mask_%1.png").arg(id.toLower())), def.name, id);
  }
  form->addRow(tr("Layout"), layoutCombo);
  left->addLayout(form);

  options = new ScreenOptionsEditor(this, context);
  left->addWidget(options);
  left->addStretch();
  layout->addLayout(left);

  QVBoxLayout * right = new QVBoxLayout();
  note = new QLabel(tr("This layout is not known, so its widgets cannot be shown. They are kept."), this);
  right->addWidget(note);
  editor = new ScreenWidgetsEditor(this, context, screenSize(firmware));
  right->addWidget(editor);
  right->addStretch();
  layout->addLayout(right);
  layout->addStretch();

  connect(layoutCombo, &QComboBox::activated, this, &CustomScreenPanel::onLayoutChosen);
  connect(options, &ScreenOptionsEditor::optionChanged, this, &CustomScreenPanel::onOptionChanged);
  connect(editor, &ScreenWidgetsEditor::modified, this, &CustomScreenPanel::modified);
  connect(editor, &ScreenWidgetsEditor::topBarClicked, this, &CustomScreenPanel::topBarClicked);
  connect(editor, &ScreenWidgetsEditor::rebuilt, this, [=]() { disableMouseScrolling(); });

  update();
}

void CustomScreenPanel::update()
{
  const LayoutDefinition def = ScreenDefinitions::layout(screen.layoutId);
  const QString id = QString::fromStdString(screen.layoutId);

  if (layoutCombo->findData(id) < 0)
    layoutCombo->addItem(id, id);
  layoutCombo->setCurrentIndex(layoutCombo->findData(id));

  options->setOptions(def.options, screen.layoutPersistentData.options);
  note->setVisible(!def.isValid());
  editor->setVisible(def.isValid());
  updateZones(def);
  disableMouseScrolling();
}

void CustomScreenPanel::updateZones(const LayoutDefinition & layout)
{
  const Board::Type board = firmware->getBoard();
  ScreenPicture picture = emptyPicture(context);
  ScreenGeometry & geometry = picture.geometry;
  geometry = ScreenGeometry::mainView(board, layout, screen.layoutPersistentData, *model, generalSettings);

  const QString name = QString(model->flightModeData[0].name).trimmed();
  picture.flightMode = name.isEmpty() ? tr("(flight mode)") : name;

  if (geometry.topBar) {
    const QVector<QRect> rects = ScreenGeometry::topBarZones(board, *model);
    for (int i = 0; i < rects.size(); i++)
      picture.topBarWidgets << qMakePair(rects.at(i), context.title(model->topBarData.zones[i].widgetName));
  }

  // each panel is a switch and a color, they share the width
  const int first = LAYOUT_OPTION_LAST_DEFAULT + 1;
  const int panels = std::max(0, (int)layout.options.size() - first) / 2;
  for (int i = 0; i < panels; i++) {
    const int width = geometry.widgets.width() / panels;
    const ZoneOptionValueTyped * options = &screen.layoutPersistentData.options[first + 2 * i];
    if (options[0].value.boolValue) {
      const QRect rect(geometry.widgets.x() + i * width, geometry.widgets.y(), width, geometry.widgets.height());
      picture.panels << qMakePair(rect, context.color(options[1].value.colorValue));
    }
  }

  editor->setZones(screen.layoutPersistentData.zones, geometry.zones, picture);
}

void CustomScreenPanel::showEvent(QShowEvent * event)
{
  ModelPanel::showEvent(event);
  // the top bar, trims and pots are edited elsewhere
  updateZones(ScreenDefinitions::layout(screen.layoutId));
}

void CustomScreenPanel::onLayoutChosen()
{
  const std::string id = layoutCombo->currentData().toString().toStdString();
  const LayoutDefinition def = ScreenDefinitions::layout(id);
  if (id == screen.layoutId || !def.isValid())
    return;

  const int lost = ScreenOperations::widgetsLost(screen, def);
  if (lost > 0 && QMessageBox::question(this, CPN_STR_APP_NAME, tr("%n widget(s) will be removed as this layout has fewer zones. Continue?", nullptr, lost)) != QMessageBox::Yes) {
    layoutCombo->setCurrentIndex(layoutCombo->findData(QString::fromStdString(screen.layoutId)));
    return;
  }

  ScreenOperations::setLayout(screen, def);
  update();
  emit modified();
}

void CustomScreenPanel::onOptionChanged(int index, const ZoneOptionValueTyped & value)
{
  ZoneOptionValueTyped & option = screen.layoutPersistentData.options[index];
  option = value;

  if (value.type == ZOV_Color)
    update();  // a new color has to be added to the list
  else
    updateZones(ScreenDefinitions::layout(screen.layoutId));
  emit modified();
}

/*
    ColorCustomScreensPanel
*/

ColorCustomScreensPanel::ColorCustomScreensPanel(QWidget * parent, ModelData & model, GeneralSettings & generalSettings, Firmware * firmware,
                                                 CompoundItemModelFactory * sharedItemModels):
  ModelPanel(parent, model, generalSettings, firmware)
{
  context.model = &model;
  context.generalSettings = &generalSettings;
  // the radio doesn't offer inverted sources here
  context.sources = new FilteredItemModel(sharedItemModels->getItemModel(AbstractItemModel::IMID_RawSource),
                                          RawSource::NoneGroup | RawSource::PositiveGroup);
  context.switches = new FilteredItemModel(sharedItemModels->getItemModel(AbstractItemModel::IMID_RawSwitch),
                                           RawSwitch::AllSwitchContexts);
  context.sdPath = g.profile[g.id()].sdPath().trimmed();
  context.widgets = ScreenDefinitions::builtInWidgets(firmware);
  WidgetScripts::add(context.sdPath, context.widgets);
  const RadioTheme theme = RadioTheme::selected(RadioTheme::list(context.sdPath), generalSettings.selectedTheme);
  context.themeColors = theme.colors;
  context.background = QPixmap(theme.background(context.sdPath, ScreenGeometry::topBarOnly(firmware->getBoard()).lcd));
  context.timers = firmware->getCapability(Timers);

  QVBoxLayout * layout = new QVBoxLayout(this);
  QHBoxLayout * buttons = new QHBoxLayout();
  const auto addAction = [&](const QString & text) {
    QPushButton * button = new QPushButton(text, this);
    button->setAutoDefault(false);
    buttons->addWidget(button);
    return button;
  };
  addButton = addAction(tr("Add view"));
  leftButton = addAction(tr("Move left"));
  rightButton = addAction(tr("Move right"));
  removeButton = addAction(tr("Remove view"));
  buttons->addStretch();
  layout->addLayout(buttons);

  tabWidget = new QTabWidget(this);
  layout->addWidget(tabWidget);
  userInterface = new UserInterfacePanel(tabWidget, model, generalSettings, firmware, context);
  addPanel(userInterface, tr("User Interface"));
  rebuildScreens(-1);

  connect(tabWidget, &QTabWidget::currentChanged, this, &ColorCustomScreensPanel::updateButtons);
  connect(addButton, &QPushButton::clicked, this, [=]() {
    if (ScreenOperations::addScreen(*this->model)) {
      rebuildScreens(ScreenOperations::screenCount(*this->model) - 1);
      emit modified();
    }
  });
  connect(leftButton, &QPushButton::clicked, this, [=]() { moveScreen(-1); });
  connect(rightButton, &QPushButton::clicked, this, [=]() { moveScreen(1); });
  connect(removeButton, &QPushButton::clicked, this, &ColorCustomScreensPanel::removeScreen);
  // the lists lose what is selected when the model changes
  connect(context.sources, &FilteredItemModel::updateComplete, this, &ColorCustomScreensPanel::update);
  connect(context.switches, &FilteredItemModel::updateComplete, this, &ColorCustomScreensPanel::update);
}

ColorCustomScreensPanel::~ColorCustomScreensPanel()
{
  // the editors use the lists until they are gone
  tabWidget->disconnect(this);
  delete tabWidget;
  delete context.sources;
  delete context.switches;
}

void ColorCustomScreensPanel::addPanel(GenericPanel * panel, const QString & title)
{
  tabWidget->addTab(panel, title);
  connect(panel, &GenericPanel::modified, this, &ColorCustomScreensPanel::modified);
}

void ColorCustomScreensPanel::rebuildScreens(int current)
{
  while (tabWidget->count() > 1)
    delete tabWidget->widget(1);

  const int count = ScreenOperations::screenCount(*model);
  for (int i = 0; i < count; i++) {
    CustomScreenPanel * panel = new CustomScreenPanel(tabWidget, *model, i, generalSettings, firmware, context);
    connect(panel, &CustomScreenPanel::topBarClicked, this, [=](int index) {
      tabWidget->setCurrentWidget(userInterface);
      userInterface->selectWidget(index);
    });
    addPanel(panel, tr("Main View %1").arg(i + 1));
  }

  tabWidget->setCurrentIndex(current + 1);
  updateButtons();
}

void ColorCustomScreensPanel::update()
{
  for (int i = 0; i < tabWidget->count(); i++)
    static_cast<GenericPanel *>(tabWidget->widget(i))->update();
}

int ColorCustomScreensPanel::currentScreen() const
{
  return tabWidget->currentIndex() - 1;
}

void ColorCustomScreensPanel::updateButtons()
{
  const int count = ScreenOperations::screenCount(*model);
  const int current = currentScreen();
  addButton->setEnabled(count < MAX_CUSTOM_SCREENS);
  leftButton->setEnabled(current > 0);
  rightButton->setEnabled(current >= 0 && current < count - 1);
  removeButton->setEnabled(current >= 0 && count > 1);
}

void ColorCustomScreensPanel::moveScreen(int step)
{
  const int current = currentScreen();
  if (ScreenOperations::moveScreen(*model, current, current + step)) {
    rebuildScreens(current + step);
    emit modified();
  }
}

void ColorCustomScreensPanel::removeScreen()
{
  const int current = currentScreen();
  if (QMessageBox::question(this, CPN_STR_APP_NAME, tr("Remove main view %1 and its widgets?").arg(current + 1)) != QMessageBox::Yes)
    return;

  if (ScreenOperations::removeScreen(*model, current)) {
    rebuildScreens(std::min(current, ScreenOperations::screenCount(*model) - 1));
    emit modified();
  }
}
