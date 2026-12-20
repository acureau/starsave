#include <QProcess>

#include "game_discovery.hpp"
#include "inventory.hpp"
#include "ui_test_support.hpp"

namespace test {
void installedGameTests(const QString& directory) {
  auto game = discoverGame();
  if (game.isEmpty()) {
    std::cout << "SKIP installed-game tests: no Steam install discovered\n";
    return;
  }
  Assets assets;
  assets.load(game);
  require(assets.count() > 10000 && assets.items.size() > 1000,
          "installed game index incomplete");
  require(assets.items.contains("torch") && assets.items.contains("beamaxe"),
          "vanilla items absent");
  require(assets.techs.contains("dash"), "vanilla tech absent");
  auto weapon = assets.createItem("commonbroadsword");
  require(weapon["parameters"].contains("seed") &&
              weapon["parameters"].contains("animationPartVariants"),
          "procedural weapon generator failed");
  auto sapling = assets.createItem("sapling");
  require(sapling["parameters"].contains("stemName") &&
              sapling["parameters"].contains("foliageName"),
          "sapling generator failed");
  auto pod = assets.createItem("filledcapturepod");
  require(
      pod["parameters"].contains("pets") && !pod["parameters"]["pets"].empty(),
      "capture pod generator failed");
  const auto fallbackIcon =
      assets.icon(newDescriptor("_unknown_item_for_test_"))
          .pixmap(32, 32)
          .toImage();
  for (const auto* name : {"torch", "mud", "wicker", "slopedrustypanel",
                           "logblock", "copperladder", "nurusspear"}) {
    const auto icon = assets.icon(newDescriptor(name)).pixmap(32, 32).toImage();
    require(!icon.isNull() && icon != fallbackIcon,
            "vanilla item icon not resolved");
  }
  int fallbackCount = 0;
  for (auto it = assets.items.cbegin(); it != assets.items.cend(); ++it) {
    const auto icon =
        assets.icon(newDescriptor(utf8(it.key()))).pixmap(32, 32).toImage();
    if (icon == fallbackIcon || icon.isNull()) ++fallbackCount;
  }
  std::cout << "Asset icon audit: " << fallbackCount
            << " fallback icons out of " << assets.items.size() << " items\n";
  auto unpacker = gameUtility(game, "asset_unpacker");
  if (!unpacker.isEmpty()) {
    auto pack = directory + "/test.pak", destination = directory + "/unpacked";
    makePack(pack);
    require(QDir().mkpath(destination), "cannot create unpack directory");
    QProcess process;
    process.setWorkingDirectory(QFileInfo(unpacker).absolutePath());
    process.start(unpacker, {pack, destination});
    require(process.waitForFinished(10000) && process.exitCode() == 0,
            "native asset unpacker rejected fixture pack");
    require(
        readJson(readFile(destination + "/items/test/test.item"))["itemName"] ==
            "testitem",
        "native unpack output incorrect");
  }
  auto players =
      QDir(game + "/storage/player").entryList({"*.player"}, QDir::Files);
  for (const auto& name : players) {
    auto file = game + "/storage/player/" + name;
    auto bytes = readFile(file);
    auto save = Save::decode(bytes);
    require(save.encode() == bytes,
            "installed player did not round trip byte-for-byte");
    auto copy = directory + "/" + name;
    save.data["inventory"]["currencies"]["money"] = 12345678;
    save.store(copy, false);
    require(
        Save::load(copy).data["inventory"]["currencies"]["money"] == 12345678,
        "installed player edit did not persist");
    auto dump = gameUtility(game, "dump_versioned_json");
    if (!dump.isEmpty()) {
      QProcess process;
      process.setWorkingDirectory(QFileInfo(dump).absolutePath());
      process.start(dump, {copy, copy + ".json"});
      require(process.waitForFinished(10000) && process.exitCode() == 0,
              "Starbound's own save reader rejected edited player");
      auto official = readJson(readFile(copy + ".json"));
      require(official["id"] == "PlayerEntity" && official["version"] == 31,
              "game utility returned unexpected versioned JSON");
      require(
          official["content"]["inventory"]["currencies"]["money"] == 12345678,
          "game utility read wrong edited currency");
    }
    auto preview = assets.preview(save.data, true);
    require(!preview.isNull(), "installed player preview null");
    bool visible = false;
    for (int y = 0; y < preview.height(); y++)
      for (int x = 0; x < preview.width(); x++)
        visible |= qAlpha(preview.pixel(x, y)) > 0;
    require(visible, "installed player preview is transparent");
    if (qEnvironmentVariableIsSet("STARCHEAT_TEST_SCREENSHOT")) {
      Editor editor(file, game);
      editor.show();
      QApplication::processEvents();
      editor.grab().save(qEnvironmentVariable("STARCHEAT_TEST_SCREENSHOT"));
      auto* tabs = editor.findChild<QTabWidget*>();
      for (int i = 0; i < tabs->count(); ++i) {
        tabs->setCurrentIndex(i);
        auto* table = qobject_cast<QTableWidget*>(tabs->currentWidget());
        if (table->item(0, 0)) table->setCurrentCell(0, 0);
        QApplication::processEvents();
        capture(&editor, "Installed " + tabs->tabText(i));
      }
      editor.close();
    }
  }
  std::cout << "PASS discovered Steam install, real assets, " << players.size()
            << " installed player round trips and game utility validation\n";
}
}  // namespace test
