#include "editor.hpp"

#include <QDesktopServices>
#include <QtWidgets>

#include "game_discovery.hpp"
#include "ui/character_panel.hpp"
#include "ui/dialogs.hpp"
#include "ui/inventory_panel.hpp"
#include "ui/widgets.hpp"

Editor::Editor(const QString& file, const QString& game) {
  ui::ApplyTheme(settings.value("theme", "Dark").toString());
  setup();
  menus();
  gamePath = game.isEmpty() ? settings.value("gamePath").toString() : game;
  if (!QFileInfo::exists(gamePath + "/assets/packed.pak"))
    gamePath = discoverGame();
  if (!gamePath.isEmpty())
    loadAssets(gamePath);
  else
    statusBar()->showMessage(
        "Starbound was not found. Set the installation "
        "folder in Options → Preferences.");
  if (!file.isEmpty())
    open(file);
  else
    QTimer::singleShot(0, this, &Editor::choosePlayer);
}
Editor::~Editor() {
  // Destroy panels while their references to the document and assets are valid.
  delete takeCentralWidget();
}
void Editor::error(const QString& message) { ui::errorDialog(this, message); }

void Editor::setup() {
  setWindowTitle("Starsave[*]");
  resize(845, 620);
  setWindowIcon(QIcon(":/icons/starsave.png"));
  panel = new QWidget;
  setCentralWidget(panel);
  auto* root = new QHBoxLayout(panel);
  inventory = new ui::InventoryPanel(
      save.data, assets,
      settings.value("previewBackground", QColor("#444c57")).value<QColor>(),
      panel);
  character = new ui::CharacterPanel(save, assets, panel);
  root->addWidget(inventory, 5);
  auto* line = new QFrame;
  line->setFrameShape(QFrame::VLine);
  root->addWidget(line);
  root->addWidget(character, 4);
  connect(inventory, &ui::InventoryPanel::editRequested, this,
          &Editor::editSlot);
  connect(inventory, &ui::InventoryPanel::moveRequested, this,
          &Editor::moveSlot);
  connect(inventory, &ui::InventoryPanel::sortRequested, this,
          &Editor::sortBag);
  connect(inventory, &ui::InventoryPanel::trashRequested, this,
          &Editor::trashSlot);
  connect(inventory, &ui::InventoryPanel::clearBarRequested, this,
          &Editor::clearBar);
  connect(inventory, &ui::InventoryPanel::backgroundChanged, this,
          [this](const QColor& color) {
            settings.setValue("previewBackground", color);
          });
  connect(character, &ui::CharacterPanel::edited, this, &Editor::changed);
  connect(character, &ui::CharacterPanel::appearanceChanged, inventory,
          &ui::InventoryPanel::refreshPreview);
  connect(character, &ui::CharacterPanel::appearanceRequested, this, [this] {
    if (loaded &&
        ui::editAppearance(this, assets, save.data, inventory->showsArmor(),
                           inventory->previewBackground())) {
      changed();
      refresh();
    }
  });
  connect(character, &ui::CharacterPanel::blueprintsRequested, this, [this] {
    if (loaded && ui::editBlueprints(this, assets, save.data)) changed();
  });
  connect(character, &ui::CharacterPanel::techsRequested, this, [this] {
    if (loaded && ui::editTechs(this, assets, save.data)) changed();
  });
  connect(character, &ui::CharacterPanel::questsRequested, this, [this] {
    if (loaded && ui::editQuests(this, save.data)) changed();
  });
  connect(character, &ui::CharacterPanel::shipRequested, this, [this] {
    if (loaded && ui::editShip(this, save.data)) changed();
  });
  panel->setEnabled(false);
}
void Editor::menus() {
  auto addAction = [this](QMenu* menu, const QString& label, auto callback,
                          const QKeySequence& shortcut = {}) {
    auto* action = menu->addAction(label);
    action->setShortcut(shortcut);
    connect(action, &QAction::triggered, this, callback);
  };
  auto* file = menuBar()->addMenu("&File");
  addAction(file, "&Open…", &Editor::choosePlayer, QKeySequence::Open);
  addAction(file, "&Save", &Editor::saveCurrent, QKeySequence::Save);
  addAction(
      file, "&Reload",
      [this] {
        if (loaded && confirmUnsaved()) open(save.path);
      },
      QKeySequence("Ctrl+R"));
  auto* import = file->addMenu("Import");
  addAction(import, "Player Binary…", [this] { importPlayer(false); });
  addAction(import, "Player JSON…", [this] { importPlayer(true); });
  auto* exportMenu = file->addMenu("Export");
  addAction(exportMenu, "Player Binary…", [this] { exportPlayer(false); });
  addAction(exportMenu, "Player JSON…", [this] { exportPlayer(true); });
  file->addSeparator();
  addAction(file, "Make backup", [this] {
    if (loaded) try {
        backupPlayer(save.path);
        statusBar()->showMessage("Backup created", 5000);
      } catch (const std::exception& e) {
        error(e.what());
      }
  });
  addAction(file, "Quit", &QWidget::close, QKeySequence::Quit);
  auto* tools = menuBar()->addMenu("&Tools");
  addAction(tools, "Item Browser", [this] {
    ui::chooseAsset(this, assets.items, assets, "Item Browser", true);
  });
  addAction(tools, "Image Browser", [this] { ui::browseImages(this, assets); });
  addAction(tools, "Mods", [this] { ui::showMods(this, assets); });
  addAction(tools, "Edit Save Fields…", &Editor::editSaveFields);
  addAction(tools, "Action bar / held items", [this] {
    if (!loaded) return;
    auto bar = save.data["inventory"].value("customBar", Json::array());
    if (ui::editJson(this, "Action Bar", bar,
                     [](const Json& j) { return j.is_array(); })) {
      save.data["inventory"]["customBar"] = bar;
      changed();
    }
  });
  addAction(tools, "Unpack Game Assets", &Editor::unpack);
  addAction(tools, "Run Crashing Weapon Repair Script", &Editor::repair);
  tools->addSeparator();
  addAction(
      tools, "Launch SB",
      [] { QDesktopServices::openUrl(QUrl("steam://run/211820")); },
      QKeySequence("Ctrl+L"));
  addAction(
      tools, "Open SB Folder",
      [this] {
        if (!gamePath.isEmpty())
          QDesktopServices::openUrl(QUrl::fromLocalFile(gamePath));
      },
      QKeySequence("Ctrl+K"));
  addAction(
      tools, "Open Backups Folder",
      [this] {
        QDir().mkpath(backupFolder());
        QDesktopServices::openUrl(QUrl::fromLocalFile(backupFolder()));
      },
      QKeySequence("Ctrl+B"));
  auto* options = menuBar()->addMenu("&Options");
  addAction(options, "Preferences", &Editor::preferences);
  options->addSeparator();
  addAction(options, "About Starsave", [this] {
    QMessageBox::about(
        this, "Starsave",
        "Native Starbound 1.4.4 player save editor (C++ / Qt 6)\n\n"
        "Original Starcheat project: wizzomafizzo (Callan Barrett) "
        "and contributors\nCompatibility reference: gen3vra");
  });
}
void Editor::changed() {
  setWindowModified(true);
  setWindowTitle("Starsave — " + field(save.data["identity"], "name") + "[*]");
}

void Editor::refresh() {
  if (!loaded) return;
  character->refresh();
  inventory->refresh();
  setWindowTitle("Starsave — " + field(save.data["identity"], "name") + "[*]");
}
void Editor::editSaveFields() {
  if (loaded && ui::editSaveFields(this, save.data)) {
    changed();
    refresh();
  }
}
