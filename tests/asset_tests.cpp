#include <QDir>
#include <QStandardPaths>
#include <algorithm>
#include <iostream>

#include "assets.hpp"
#include "game_discovery.hpp"
#include "inventory.hpp"
#include "test_support.hpp"

namespace test {
void discoveryTests(const QString& directory) {
  auto root =
      QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
      "/Steam";
  auto library = directory + "/Secondary Steam Library";
  auto game = library + "/steamapps/common/Custom Starbound";
  require(QDir().mkpath(root + "/steamapps"), "create Steam root");
  require(QDir().mkpath(game + "/assets"),
          "create alternate Starbound installation");
  writeFile(game + "/assets/packed.pak", QByteArray("test"));
  const auto missingLibrary = directory + "/Missing Library";
  writeFile(
      root + "/steamapps/libraryfolders.vdf",
      QStringLiteral(
          R"vdf("libraryfolders" { "1" { "path" "%1" } "2" { "path" "%1" } "3" { "path" "%2" } })vdf")
          .arg(library, missingLibrary)
          .toUtf8());
  writeFile(library + "/steamapps/appmanifest_211820.acf",
            R"vdf("AppState" { "installdir" "Custom Starbound" })vdf");
  const auto libraries = steamLibraries();
  require(libraries.contains(library) && libraries.count(library) == 1,
          "secondary Steam library not discovered or deduplicated");
  require(!libraries.contains(missingLibrary),
          "missing Steam library directory included");
  require(discoverGame() == game,
          "app manifest installation path not discovered");
  std::cout
      << "PASS Steam library folders and alternate installation manifest\n";
}
void assetTests(const QString& game, const QString& directory) {
  Assets assets;
  assets.load(game);
  require(assets.items.contains("testitem") && assets.items.contains("apple") &&
              assets.items.contains("broken") &&
              assets.items.contains("framed"),
          "item index incomplete");
  require(assets.items["testitem"].data["maxStack"] == 123,
          "mod patch not applied");
  require(assets.items["apple"].data["custom"] == true,
          "nested patch group not applied");
  require(!assets.items["broken"].data.contains("custom"),
          "malformed patch changed item");
  require(assets.recipes.contains("testitem"), "recipe missing");
  require(assets.species.contains("human"), "species missing");
  require(assets.items.contains("chair"), "object item missing");
  require(assets.techs.contains("dash") && assets.techs.contains("noname"),
          "tech missing or fallback name absent");
  require(assets.monsters.contains("critter"), "monster missing");
  require(assets.mods.join("\n").contains("testmod"), "mod list incomplete");
  require(assets.errors.join("\n").contains("broken.pak"),
          "corrupt mod pack error missing");
  require(!assets.read("/items/test/icon.png").isEmpty() &&
              assets.read("/missing").isEmpty() &&
              assets.json("/missing").is_null(),
          "asset reads failed");
  const auto paths = assets.paths();
  auto sortedPaths = paths;
  std::sort(sortedPaths.begin(), sortedPaths.end());
  require(paths == sortedPaths, "asset paths not sorted");
  const auto images = assets.images();
  require(images.contains("/items/test/icon.png"), "image index missing");
  require(std::is_sorted(images.begin(), images.end()),
          "image index not sorted");
  require(!assets.icon(newDescriptor("testitem")).isNull(),
          "item icon missing");
  require(assets.icon(Json(nullptr)).isNull(), "null item icon not empty");
  const auto tile =
      assets.icon(newDescriptor("testblock")).pixmap(32, 32).toImage();
  require(tile.pixelColor(16, 16) == QColor(Qt::blue),
          "material representative icon was not rendered");
  require(!assets.items.contains("notanitem"),
          "weapon color config indexed as an item");
  require(!assets.preview(player(), false).isNull() &&
              !assets.preview(player(), true).isNull() &&
              !assets.preview(Json::object(), true).isNull(),
          "preview missing");
  const auto image = assets.image("/items/test/icon.png?replace;ff0000=00ff00");
  require(image.pixelColor(0, 0) == QColor(Qt::green),
          "color replacement failed");
  require(assets.image("/items/test/icon.png?replace;ff0000=0000ff80")
                  .pixelColor(0, 0) == QColor(0, 0, 255, 128),
          "alpha color replacement failed");
  require(assets.image("/items/test/icon.png?replace;ff0000=00ff000")
                  .pixelColor(0, 0) == QColor(Qt::red),
          "invalid color length was replaced");
  require(assets.image("/items/test/"
                       "icon.png?replace;ff0000=00ff00?replace;00ff00=0000ff")
                  .pixelColor(0, 0) == QColor(Qt::blue),
          "multiple color directives failed");
  require(assets.image("/items/test/framed.png:a").size() == QSize(2, 2),
          "frame alias crop failed");
  require(assets.image("/items/test/badframes.png:bad").size() == QSize(16, 16),
          "malformed frame crop failed");
  require(assets.image("/items/test/short.png:head").size() == QSize(16, 8),
          "short sprite crop failed");
  require(assets.image("/items/test/missing.png").isNull(),
          "missing image not null");
  const auto fallback = assets.createItem("unknownitem");
  require(itemName(fallback) == "unknownitem" && fallback["count"] == 1 &&
              fallback["parameters"].is_object(),
          "unknown item generation failed");
  const auto sapling = assets.createItem("sapling");
  require(sapling["parameters"]["stemName"] == "stem" &&
              sapling["parameters"]["foliageName"] == "leaf",
          "sapling generator failed");
  const auto pod = assets.createItem("filledcapturepod");
  require(
      pod["parameters"].contains("pets") && !pod["parameters"]["pets"].empty(),
      "capture pod generator failed");
  const auto badGame = directory + "/BadGame";
  require(QDir().mkpath(badGame + "/assets"), "create bad game");
  writeFile(badGame + "/assets/packed.pak", "broken");
  Assets bad;
  rejects([&] { bad.load(badGame); }, "corrupt asset pack accepted");
  Assets missing;
  rejects([&] { missing.load(directory + "/NoGame"); },
          "missing asset pack accepted");
  std::cout << "PASS packed assets, item icons, recipes, species, tech, mod "
               "patch, color directives\n";
}
}  // namespace test
