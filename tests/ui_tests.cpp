#include "inventory.hpp"
#include "ui_test_support.hpp"

namespace test {
void uiTests(const QString& game) {
  auto filename = game + "/storage/player/test-player.player";
  auto initial = fixture();
  initial.store(filename, false);
  Editor editor(filename, game);
  editor.show();
  QApplication::processEvents();
  require(editor.document().data == initial.data,
          "opening player changed data");
  const auto menus = editor.menuBar()->actions();
  require(menus.size() == 3 && menus[1]->text() == "&Tools" &&
              menus[2]->text() == "&Options",
          "unexpected menu layout");
  const auto tools = menus[1]->menu()->actions();
  const auto options = menus[2]->menu()->actions();
  auto containsAction = [](const QList<QAction*>& actions,
                           const QString& text) {
    return std::any_of(actions.begin(), actions.end(),
                       [&](QAction* action) { return action->text() == text; });
  };
  require(containsAction(tools, "Edit Save Fields…") &&
              !containsAction(tools, "Advanced Edit") &&
              !containsAction(tools, "Options"),
          "save editor or preferences menu placement incorrect");
  require(containsAction(options, "Preferences") &&
              containsAction(options, "About Starsave") &&
              !containsAction(options, "Using Starsave"),
          "options menu contents incorrect");
  for (auto* control : editor.findChildren<QPushButton*>()) {
    require(control->text() != "All save fields…",
            "obsolete save fields button remains");
  }
  auto* name = editor.findChild<QLineEdit*>("name");
  require(name, "name field missing");
  name->setText("Edited Player");
  emit name->textEdited("Edited Player");
  auto* pixels = editor.findChild<QLineEdit*>("pixels");
  pixels->setText("99999999999999999999");
  emit pixels->editingFinished();
  require(editor.document().data["inventory"]["currencies"]["money"] == 100,
          "overflowing currency edit applied");
  pixels->setText("9999999999");
  emit pixels->editingFinished();
  editor.findChild<QSlider*>("health")->setValue(90);
  editor.findChild<QSlider*>("energy")->setValue(91);
  editor.findChild<QComboBox*>("mode")->setCurrentText("hardcore");
  editor.findChild<QTextEdit*>("description")
      ->setPlainText("Changed description");
  require(editor.document().data["identity"]["name"] == "Edited Player",
          "name edit not committed");
  require(editor.document().data["inventory"]["currencies"]["money"] ==
              9999999999LL,
          "large currency edit failed");
  require(
      editor.document().data["statusController"]["resourceValues"]["health"] ==
          90,
      "stat edit failed");
  require(editor.document().data["modeType"] == "hardcore", "mode edit failed");
  auto* table = editor.findChild<QTableWidget*>("mainBag");
  require(table && table->item(0, 0), "main bag missing");
  modal([](QDialog* dialog) {
    require(dialog->windowTitle() == "Edit Item", "unexpected item dialog");
    auto* count = dialog->findChild<QLineEdit*>("itemCount");
    require(count, "item count missing");
    count->setText("17");
  });
  emit table->cellDoubleClicked(0, 0);
  require(descriptor(editor.document().data["inventory"]["itemBags"]["mainBag"]
                                           [0])["count"] == 17,
          "item count edit failed");
  modal([](QDialog* dialog) {
    modal([](QDialog* raw) {
      auto* edit = raw->findChild<QPlainTextEdit*>();
      auto json = readJson(edit->toPlainText().toUtf8());
      json["parameters"]["shortdescription"] = "Custom Item";
      edit->setPlainText(QString::fromUtf8(writeJson(json)));
    });
    findButton(dialog, "Raw JSON")->click();
  });
  emit table->cellDoubleClicked(0, 0);
  require(
      descriptor(editor.document().data["inventory"]["itemBags"]["mainBag"]
                                       [0])["parameters"]["shortdescription"] ==
          "Custom Item",
      "item parameter edit failed");
  QTimer::singleShot(0, [] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    dialog->findChild<QLineEdit*>("itemCount")->setText("100");
    dialog->reject();
  });
  emit table->cellDoubleClicked(0, 0);
  require(descriptor(editor.document().data["inventory"]["itemBags"]["mainBag"]
                                           [0])["count"] == 17,
          "cancel applied item edit");
  modal([](QDialog* dialog) {
    dialog->findChild<QLineEdit*>("itemType")->setText("apple");
    dialog->findChild<QLineEdit*>("itemCount")->setText("5");
  });
  emit table->cellDoubleClicked(0, 1);
  require(
      itemName(editor.document().data["inventory"]["itemBags"]["mainBag"][1]) ==
          "apple",
      "empty slot creation failed");
  modal([](QDialog* dialog) {
    answerQuestion();
    findButton(dialog, "Trash")->click();
  });
  emit table->cellDoubleClicked(0, 1);
  require(
      editor.document().data["inventory"]["itemBags"]["mainBag"][1].is_null(),
      "item trash failed");
  auto itemFile = game + "/exported-item.json";
  modal([&](QDialog* dialog) {
    chooseFile(itemFile);
    findButton(dialog, "Export")->click();
    require(readJson(readFile(itemFile))["count"] == 17, "item export failed");
    writeFile(itemFile, writeJson(newDescriptor("apple", 23)));
    chooseFile(itemFile);
    findButton(dialog, "Import")->click();
  });
  emit table->cellDoubleClicked(0, 0);
  require(
      itemName(editor.document().data["inventory"]["itemBags"]["mainBag"][0]) ==
          "apple",
      "item import failed");
  require(descriptor(editor.document().data["inventory"]["itemBags"]["mainBag"]
                                           [0])["count"] == 23,
          "imported item count incorrect");
  modal([](QDialog* dialog) { findButton(dialog, "Max")->click(); });
  emit table->cellDoubleClicked(0, 0);
  require(descriptor(editor.document().data["inventory"]["itemBags"]["mainBag"]
                                           [0])["count"] == 1000,
          "max count button failed");
  modal([](QDialog* dialog) {
    dialog->findChild<QComboBox*>("personality")->setCurrentText("idle.2");
  });
  findButton(&editor, "Appearance")->click();
  require(editor.document().data["identity"]["personalityIdle"] == "idle.2",
          "appearance edit failed");
  modal([](QDialog* dialog) {
    auto lists = dialog->findChildren<QListWidget*>();
    require(lists.size() >= 2, "blueprint lists missing");
    auto* available = lists[0];
    auto* learned = lists[1];
    require(available->count() == 1 && learned->count() == 0,
            "blueprint lists not initialized");
    available->setCurrentRow(0);
    findButton(dialog, "Add →")->click();
    require(available->count() == 0 && learned->count() == 1,
            "blueprint add failed");
    learned->setCurrentRow(0);
    findButton(dialog, "← Remove")->click();
    require(available->count() == 1 && learned->count() == 0,
            "blueprint remove failed");
    findButton(dialog, "Learn all")->click();
  });
  findButton(&editor, "Blueprints")->click();
  require(editor.document().data["blueprints"]["knownBlueprints"].size() == 1,
          "learn blueprints failed");
  modal([](QDialog* dialog) {
    findButton(dialog, "Unlock all")->click();
    dialog->findChild<QComboBox*>("body")->setCurrentText("dash");
  });
  findButton(&editor, "Techs")->click();
  require(editor.document().data["techs"]["enabledTechs"] ==
              Json::array({"dash", "noname"}),
          "tech unlock failed");
  require(editor.document().data["techs"]["equippedTechs"]["body"] == "dash",
          "equip tech failed");
  require(
      editor.document().data["techController"]["techModules"][0]["module"] ==
          "dash",
      "tech controller was not synchronized");
  modal([](QDialog* dialog) {
    require(dialog->findChild<QListWidget*>()->count() == 1,
            "quest list empty");
    modal([](QDialog* raw) {
      auto* edit = raw->findChild<QPlainTextEdit*>();
      auto quest = readJson(edit->toPlainText().toUtf8());
      quest["content"]["state"] = "Complete";
      edit->setPlainText(QString::fromUtf8(writeJson(quest)));
    });
    findButton(dialog, "Edit")->click();
  });
  findButton(&editor, "Quests")->click();
  require(editor.document().data["quests"]["quests"]["testquest"]["content"]
                                ["state"] == "Complete",
          "quest edit failed");
  modal([](QDialog* dialog) {
    auto* list = dialog->findChild<QListWidget*>();
    require(list && list->count() == 1, "quest list missing");
    list->setCurrentRow(0);
    answerQuestion();
    findButton(dialog, "Trash")->click();
    require(list->count() == 0, "quest trash failed");
  });
  findButton(&editor, "Quests")->click();
  require(editor.document().data["quests"]["quests"].empty(),
          "quest removal not committed");
  modal([&](QDialog* dialog) {
    auto* level = dialog->findChild<QLineEdit*>("shipLevel");
    level->setText("5");
    emit level->editingFinished();
    level->setText("not a number");
    emit level->editingFinished();
    require(level->text() == "5", "invalid ship value was not reverted");
  });
  findButton(&editor, "Ship")->click();
  require(editor.document().data["shipUpgrades"]["shipLevel"] == 5,
          "ship edit failed");
  modal([](QDialog* dialog) {
    require(dialog->findChild<QListWidget*>()->count() > 0,
            "item browser empty");
  });
  findAction(&editor, "Item Browser")->trigger();
  auto exportedImage = game + "/exported-image.png";
  modal([&](QDialog* dialog) {
    auto* list = dialog->findChild<QListWidget*>();
    require(list->count() > 0, "image browser empty");
    list->setCurrentRow(0);
    chooseFile(exportedImage);
    findButton(dialog, "Export image")->click();
  });
  findAction(&editor, "Image Browser")->trigger();
  require(!QImage(exportedImage).isNull(), "image export failed");
  auto exportedMods = game + "/exported-mods.txt";
  modal([&](QDialog* dialog) {
    require(dialog->findChild<QListWidget*>()->count() > 0, "mod list empty");
    chooseFile(exportedMods);
    findButton(dialog, "Export list")->click();
  });
  findAction(&editor, "Mods")->trigger();
  require(readFile(exportedMods).contains("testmod") &&
              readFile(exportedMods).contains("broken.pak"),
          "mod list export failed");
  modal([](QDialog* dialog) {
    require(dialog->findChild<QLineEdit*>() != nullptr, "options missing");
    dialog->findChild<QComboBox*>()->setCurrentText("Light");
  });
  findAction(&editor, "Preferences")->trigger();
  QApplication::processEvents();
  require(editor.palette().color(QPalette::Base).lightness() > 180,
          "light theme failed");
  capture(&editor, "Light theme");
  modal([](QDialog* dialog) {
    dialog->findChild<QComboBox*>()->setCurrentText("Dark");
  });
  findAction(&editor, "Preferences")->trigger();
  QApplication::processEvents();
  require(editor.palette().color(QPalette::Base).lightness() < 70,
          "dark theme failed");
  capture(&editor, "Dark theme");
  modal([](QDialog* dialog) {
    auto* edit = dialog->findChild<QPlainTextEdit*>();
    edit->setPlainText("{invalid");
    require(!dialog->findChild<QDialogButtonBox*>()
                 ->button(QDialogButtonBox::Ok)
                 ->isEnabled(),
            "invalid JSON accepted");
    edit->setPlainText("[]");
  });
  findAction(&editor, "Action bar / held items")->trigger();
  require(editor.document().data["inventory"]["customBar"].empty(),
          "action bar edit failed");
  answerQuestion(QMessageBox::Ok);
  findAction(&editor, "Unpack Game Assets")->trigger();
  answerQuestion(QMessageBox::Ok);
  findAction(&editor, "Run Crashing Weapon Repair Script")->trigger();
  answerQuestion(QMessageBox::Ok);
  findAction(&editor, "About Starsave")->trigger();
  auto* fileMenu = editor.menuBar()->actions().first()->menu();
  QMenu *importMenu = nullptr, *exportMenu = nullptr;
  for (auto* action : fileMenu->actions()) {
    if (action->text() == "Import") importMenu = action->menu();
    if (action->text() == "Export") exportMenu = action->menu();
  }
  require(importMenu && exportMenu, "import/export menus missing");
  auto jsonFile = game + "/exported.json",
       binaryFile = game + "/exported.player";
  chooseFile(jsonFile);
  findAction(exportMenu, "Player JSON…")->trigger();
  require(readJson(readFile(jsonFile)) == editor.document().data,
          "JSON export failed");
  chooseFile(binaryFile);
  findAction(exportMenu, "Player Binary…")->trigger();
  require(Save::load(binaryFile).data == editor.document().data,
          "binary export failed");
  auto imported = Save::load(binaryFile);
  imported.data["identity"]["name"] = "Imported Binary";
  imported.store(binaryFile, false);
  chooseFile(binaryFile);
  findAction(importMenu, "Player Binary…")->trigger();
  require(editor.document().data["identity"]["name"] == "Imported Binary",
          "binary import failed");
  writeFile(jsonFile, R"({"description":"Merged JSON"})");
  chooseFile(jsonFile);
  findAction(importMenu, "Player JSON…")->trigger();
  require(editor.document().data["description"] == "Merged JSON" &&
              editor.document().data["identity"]["name"] == "Imported Binary",
          "partial JSON import failed");
  findAction(&editor, "&Save")->trigger();
  auto saved = Save::load(filename);
  require(saved.data == editor.document().data,
          "disk data does not match the edited document");
  require(saved.data["unknown"] == initial.data["unknown"],
          "unrelated save fields were changed");
  require(saved.data["inventory"]["currencies"]["essence"] == 8,
          "other currency changed");
  require(QFileInfo::exists(filename + ".starsave.bak"),
          "automatic save backup missing");
  require(!editor.isWindowModified(), "save did not clear dirty bit");
  name->setText("Unsaved Name");
  emit name->textEdited("Unsaved Name");
  answerQuestion(QMessageBox::Discard);
  findAction(&editor, "&Reload")->trigger();
  require(editor.document().data == saved.data,
          "reload did not restore saved player");
  modal([&](QDialog* dialog) {
    auto* list = dialog->findChild<QListWidget*>();
    for (int i = 0; i < list->count(); ++i) {
      if (list->item(i)->data(Qt::UserRole).toString() == filename)
        list->setCurrentRow(i);
    }
    findButton(dialog, "Open")->click();
  });
  findAction(&editor, "&Open…")->trigger();
  require(editor.document().data == saved.data,
          "player chooser did not reopen saved player");
  editor.close();
  std::cout
      << "PASS desktop editor identity, stats, currencies, inventory, "
         "appearance, blueprints, techs, quests, ship, browsers and saving\n";
}
}  // namespace test
