#include <QApplication>
#include <QTemporaryDir>
#include <iostream>

#include "game_discovery.hpp"
#include "test_support.hpp"

using namespace test;

int main(int argc, char** argv) {
  QTemporaryDir directory;
  if (!directory.isValid()) return 1;
  qputenv("XDG_CONFIG_HOME", (directory.path() + "/config").toUtf8());
  qputenv("XDG_DATA_HOME", (directory.path() + "/data").toUtf8());
  QApplication app(argc, argv);
  app.setOrganizationName("StarsaveTest");
  app.setApplicationName("StarsaveTest");
  try {
    auto mode = app.arguments().value(1, "all");
    if (mode == "all" || mode == "codec") codecTests(directory.path());
    if (mode == "all" || mode == "inventory") inventoryTests();
    if (mode == "fixtures-generate") {
      writeFixtures(app.arguments().value(2));
      return 0;
    }
    if (mode == "all" || mode == "assets" || mode == "ui" ||
        mode == "fixtures") {
      auto game = mockGame(directory.path());
      if (mode == "all" || mode == "assets") assetTests(game, directory.path());
      if (mode == "all" || mode == "ui") uiTests(game);
      if (mode == "all" || mode == "fixtures")
        fixtureUiTests(game, directory.path());
    }
    if (mode == "all" || mode == "installed")
      installedGameTests(directory.path());
    if (mode == "fixtures-installed") {
      const auto game = discoverGame();
      require(!game.isEmpty(),
              "no installed game available for fixture screenshots");
      fixtureUiTests(game, directory.path());
    }
    if (mode == "all" || mode == "discovery") discoveryTests(directory.path());
  } catch (const std::exception& e) {
    std::cerr << "FAIL: " << e.what() << "\n";
    return 1;
  }
  return 0;
}
