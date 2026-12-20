#include <QApplication>
#include <QCommandLineParser>
#include <QSettings>
#include <iostream>

#include "editor.hpp"
#include "game_discovery.hpp"

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  QCoreApplication::setOrganizationName("Starsave");
  QCoreApplication::setApplicationName("Starsave");
  QCoreApplication::setApplicationVersion("1.0");
  QCommandLineParser parser;
  parser.setApplicationDescription("Native Starbound player save editor");
  parser.addHelpOption();
  parser.addVersionOption();
  QCommandLineOption game({"g", "game"}, "Starbound installation directory",
                          "directory");
  QCommandLineOption roundtrip(
      "roundtrip", "Verify lossless binary save decoding and encoding",
      "player");
  QCommandLineOption audit("audit-assets",
                           "Index game assets and print catalog counts");
  parser.addOption(game);
  parser.addOption(roundtrip);
  parser.addOption(audit);
  parser.addPositionalArgument("player", "Optional player file to open");
  parser.process(app);
  try {
    if (parser.isSet(roundtrip)) {
      const auto path = parser.value(roundtrip);
      const auto bytes = readFile(path);
      const auto save = Save::decode(bytes);
      if (save.encode() != bytes) {
        std::cerr << "Round-trip bytes differ\n";
        return 1;
      }
      std::cout << "Byte-identical save round trip\n";
      return 0;
    }
    if (parser.isSet(audit)) {
      Assets assets;
      assets.load(parser.value(game).isEmpty() ? discoverGame()
                                               : parser.value(game));
      std::cout << "Assets: " << assets.count()
                << " Items: " << assets.items.size()
                << " Recipes: " << assets.recipes.size()
                << " Species: " << assets.species.size()
                << " Techs: " << assets.techs.size() << "\n";
      return 0;
    }
    QSettings settings;
    if (!settings.contains("gamePath")) {
      QSettings previous("Starcheat", "Starcheat Linux");
      for (const auto& key : previous.allKeys()) {
        if (!settings.contains(key))
          settings.setValue(key, previous.value(key));
      }
    }
    Editor editor(parser.positionalArguments().value(0), parser.value(game));
    editor.show();
    return app.exec();
  } catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
  }
}
