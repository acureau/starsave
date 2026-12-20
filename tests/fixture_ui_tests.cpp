#include <QRandomGenerator>

#include "inventory.hpp"
#include "ui_test_support.hpp"

namespace test {
void fixtureUiTests(const QString& game, const QString& directory) {
  QRandomGenerator random(0x5a7e);
  QSettings settings;
  settings.setValue("autoBackup", false);
  for (const auto& entry : playerFixtures()) {
    const auto filename =
        QStringLiteral(STARSAVE_FIXTURE_DIR) + "/" + entry.first + ".player";
    const auto bytes = readFile(filename);
    require(bytes == entry.second.encode(),
            "checked-in fixture differs from generator");
    const auto temporary = directory + "/" + entry.first + ".player";
    writeFile(temporary, bytes);
    Editor editor(temporary, game);
    editor.show();
    QApplication::processEvents();
    auto* tabs = editor.findChild<QTabWidget*>();
    require(tabs && tabs->count(), "fixture inventory missing");
    capture(&editor, entry.first);
    for (int i = 0; i < 60; ++i) {
      const int tab = random.bounded(tabs->count());
      QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier,
                        tabs->tabBar()->tabRect(tab).center());
      auto* table = qobject_cast<QTableWidget*>(tabs->widget(tab));
      const int row = random.bounded(table->rowCount());
      const int column = random.bounded(table->columnCount());
      auto* item = table->item(row, column);
      if (!item) continue;
      table->scrollToItem(item);
      const auto point = table->visualItemRect(item).center();
      QTest::mouseClick(table->viewport(), Qt::LeftButton, Qt::NoModifier,
                        point);
      require(table->currentItem() == item, "slot selection failed");
      if (i % 10 == 0) {
        QTimer::singleShot(0, [] {
          auto* dialog =
              qobject_cast<QDialog*>(QApplication::activeModalWidget());
          if (!dialog) qFatal("No item dialog after double click");
          capture(dialog, "Cancel item edit");
          QTest::keyClick(dialog, Qt::Key_Escape);
        });
        QTest::mouseDClick(table->viewport(), Qt::LeftButton, Qt::NoModifier,
                           point);
      }
      if (i % 15 == 0) {
        QTimer::singleShot(0, [] {
          auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
          if (!menu) qFatal("No inventory context menu");
          capture(menu, "Inventory menu");
          QTest::keyClick(menu, Qt::Key_Escape);
        });
        QContextMenuEvent event(QContextMenuEvent::Mouse, point,
                                table->viewport()->mapToGlobal(point));
        QApplication::sendEvent(table->viewport(), &event);
      }
      QApplication::processEvents();
    }
    for (const auto* field : {"name", "pixels"}) {
      auto* line = editor.findChild<QLineEdit*>(field);
      QTest::mouseClick(line, Qt::LeftButton);
      QTest::keyClick(line, Qt::Key_Tab);
    }
    for (const auto* field : {"mode", "race"}) {
      auto* combo = editor.findChild<QComboBox*>(field);
      QTest::mouseClick(combo, Qt::LeftButton, Qt::NoModifier,
                        QPoint(combo->width() - 8, combo->height() / 2));
      QApplication::processEvents();
      capture(combo->view(), QString("Popup ") + field);
      QTest::keyClick(combo->view(), Qt::Key_Escape);
    }
    for (const auto* action : {"Edit Save Fields…", "Item Browser",
                               "Image Browser", "Mods", "Preferences"}) {
      QTimer::singleShot(0, [] {
        auto* dialog =
            qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) qFatal("Expected dialog");
        capture(dialog, dialog->windowTitle());
        dialog->reject();
      });
      findAction(&editor, action)->trigger();
    }
    for (const auto* label :
         {"Appearance", "Blueprints", "Techs", "Quests", "Ship"}) {
      QTimer::singleShot(0, [] {
        auto* dialog =
            qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) qFatal("Expected manager dialog");
        capture(dialog, dialog->windowTitle());
        dialog->reject();
      });
      QTest::mouseClick(findButton(&editor, label), Qt::LeftButton);
    }
    require(editor.document().encode() == bytes,
            "browsing or cancelling changed fixture");
    require(!editor.isWindowModified(), "browsing marked fixture modified");
    auto repaired = editor.document().data;
    if (repairWeaponRanges(repaired["inventory"]) > 0) {
      answerQuestion();
      findAction(&editor, "Run Crashing Weapon Repair Script")->trigger();
      require(editor.document().data == repaired, "weapon repair UI failed");
    }
    modal([](QDialog* dialog) {
      auto* filter = dialog->findChild<QLineEdit*>();
      filter->setText("unknown");
      auto* tree = dialog->findChild<QTreeWidget*>("saveFields");
      auto entries =
          tree->findItems("unknown", Qt::MatchExactly | Qt::MatchRecursive);
      require(entries.size() == 1, "arbitrary save field missing");
      tree->setCurrentItem(entries.front());
      modal([](QDialog* raw) {
        auto* edit = raw->findChild<QPlainTextEdit*>();
        auto value = readJson(edit->toPlainText().toUtf8());
        value["newField"] = {{"nested", Json::array({1, false, nullptr})}};
        edit->setPlainText(QString::fromUtf8(writeJson(value)));
        require(raw->findChild<QDialogButtonBox*>()
                    ->button(QDialogButtonBox::Ok)
                    ->isEnabled(),
                "valid arbitrary field rejected");
      });
      findButton(dialog, "Edit field…")->click();
    });
    findAction(&editor, "Edit Save Fields…")->trigger();
    require(editor.document().data.at("unknown").contains("newField"),
            "arbitrary save field edit failed");
    modal([](QDialog* dialog) {
      dialog->findChild<QLineEdit*>()->setText("newField");
      auto* tree = dialog->findChild<QTreeWidget*>("saveFields");
      auto matches =
          tree->findItems("nested", Qt::MatchExactly | Qt::MatchRecursive);
      auto it = std::find_if(matches.begin(), matches.end(),
                             [](QTreeWidgetItem* node) {
                               return node->data(0, Qt::UserRole).toString() ==
                                      "/unknown/newField/nested";
                             });
      require(it != matches.end(), "nested field not accessible in tree");
      tree->setCurrentItem(*it);
      modal([](QDialog* raw) {
        raw->findChild<QPlainTextEdit*>()->setPlainText("[2, true, null]");
      });
      findButton(dialog, "Edit field…")->click();
    });
    findAction(&editor, "Edit Save Fields…")->trigger();
    require(editor.document().data.at("unknown").at("newField").at("nested") ==
                Json::array({2, true, nullptr}),
            "nested save field edit failed");
    auto* main = editor.findChild<QTableWidget*>("mainBag");
    if (main && main->item(0, 0) && main->item(0, 1) &&
        (main->item(0, 0)->flags() & Qt::ItemIsDragEnabled)) {
      tabs->setCurrentWidget(main);
      auto* target = editor.findChild<QTableWidget*>("trash");
      const auto start =
          editor.document().data["inventory"]["itemBags"]["mainBag"][0];
      const auto beforeDrop = editor.document().data["inventory"]["trashSlot"];
      QMimeData mime;
      mime.setData("application/x-starsave-slot",
                   main->item(0, 0)->data(Qt::UserRole).toByteArray());
      const auto point = target->visualItemRect(target->item(0, 0)).center();
#if QT_VERSION >= QT_VERSION_CHECK(6, 11, 0)
      const QPointF eventPoint = point;
#else
      const QPoint eventPoint = point;
#endif
      QDragEnterEvent enter(eventPoint, Qt::MoveAction, &mime, Qt::LeftButton,
                            Qt::NoModifier);
      QApplication::sendEvent(target->viewport(), &enter);
      QDragMoveEvent move(eventPoint, Qt::MoveAction, &mime, Qt::LeftButton,
                          Qt::NoModifier);
      QApplication::sendEvent(target->viewport(), &move);
      QDropEvent drop(point, Qt::MoveAction, &mime, Qt::LeftButton,
                      Qt::NoModifier);
      QApplication::sendEvent(target->viewport(), &drop);
      require(drop.isAccepted(), "cross-table drop rejected");
      require(
          editor.document().data["inventory"]["trashSlot"] == start &&
              editor.document().data["inventory"]["itemBags"]["mainBag"][0] ==
                  beforeDrop,
          "drag and drop did not swap the inventory records");
    }
    if (main && main->item(0, 0)) {
      tabs->setCurrentWidget(main);
      auto contextCommand = [&](const QString& label) {
        const auto point = main->visualItemRect(main->item(0, 0)).center();
        QTimer::singleShot(0, [label] {
          auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
          if (!menu) qFatal("Expected context menu");
          auto* action = findAction(menu, label);
          menu->setActiveAction(action);
          QTest::keyClick(menu, Qt::Key_Return);
        });
        QContextMenuEvent event(QContextMenuEvent::Mouse, point,
                                main->viewport()->mapToGlobal(point));
        QApplication::sendEvent(main->viewport(), &event);
      };
      auto expected = editor.document().data;
      sortInventoryBag(expected, "mainBag", 2, {});
      contextCommand("Sort by count");
      require(editor.document().data == expected, "context sort failed");
      clearHeldItems(expected);
      contextCommand("Clear held items / action bar");
      require(editor.document().data == expected, "clear held items failed");
    }
    findAction(&editor, "&Save")->trigger();
    require(Save::load(temporary).encode() == editor.document().encode(),
            "fixture edits did not persist");
    editor.close();
  }
  std::cout << "PASS five player fixtures and 300 seeded UI interactions\n";
}
}  // namespace test
