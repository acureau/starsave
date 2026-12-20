#include "game_discovery.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#ifdef Q_OS_WIN
#include <QSettings>
#endif

QStringList steamLibraries() {
  QStringList roots = {
      QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) +
      "/Steam"};
#ifdef Q_OS_WIN
  const QSettings steam("HKEY_CURRENT_USER\\Software\\Valve\\Steam",
                        QSettings::NativeFormat);
  const auto configuredPath = steam.value("SteamPath").toString();
  if (!configuredPath.isEmpty())
    roots.prepend(QDir::fromNativeSeparators(configuredPath));
  for (const auto* variable : {"ProgramFiles(x86)", "ProgramFiles"}) {
    const auto folder = qEnvironmentVariable(variable);
    if (!folder.isEmpty())
      roots << QDir::fromNativeSeparators(folder) + "/Steam";
  }
#elif defined(Q_OS_MACOS)
  const auto home = QDir::homePath();
  roots << home + "/Library/Application Support/Steam";
#else
  const auto home = QDir::homePath();
  roots << home + "/.steam/steam" << home + "/.steam/root"
        << home + "/.var/app/com.valvesoftware.Steam/data/Steam"
        << home + "/.var/app/com.valvesoftware.Steam/.local/share/Steam";
#endif
  QStringList libraries;
  for (const auto& root : roots) {
    if (!QFileInfo(root).isDir()) {
      continue;
    }
    libraries << QFileInfo(root).canonicalFilePath();
    QFile file(root + "/steamapps/libraryfolders.vdf");
    if (!file.open(QIODevice::ReadOnly)) {
      continue;
    }
    const auto content = QString::fromUtf8(file.readAll());
    auto matches = QRegularExpression(R"vdf("(?:path|\d+)"\s+"([^"]+)")vdf")
                       .globalMatch(content);
    while (matches.hasNext()) {
      auto path = matches.next().captured(1);
      path.replace("\\\\", "\\");
      if (QFileInfo(path).isDir()) {
        libraries << QFileInfo(path).canonicalFilePath();
      }
    }
  }
  libraries.removeDuplicates();
  return libraries;
}

QString discoverGame() {
  for (const auto& library : steamLibraries()) {
    auto game = library + "/steamapps/common/Starbound";
    if (QFileInfo::exists(game + "/assets/packed.pak")) {
      return game;
    }
    QFile manifest(library + "/steamapps/appmanifest_211820.acf");
    if (manifest.open(QIODevice::ReadOnly)) {
      const auto match = QRegularExpression(R"vdf("installdir"\s+"([^"]+)")vdf")
                             .match(QString::fromUtf8(manifest.readAll()));
      if (!match.hasMatch()) {
        continue;
      }
      game = library + "/steamapps/common/" + match.captured(1);
      if (QFileInfo::exists(game + "/assets/packed.pak")) {
        return game;
      }
    }
  }
  return {};
}

QString gameUtility(const QString& game, const QString& name) {
#ifdef Q_OS_WIN
  const QStringList candidates = {"/win64/" + name + ".exe",
                                  "/win32/" + name + ".exe"};
#elif defined(Q_OS_MACOS)
  const QStringList candidates = {"/osx/" + name,
                                  "/osx/Starbound.app/Contents/MacOS/" + name};
#else
  const QStringList candidates = {"/linux/" + name};
#endif
  for (const auto& suffix : candidates) {
    const QFileInfo executable(game + suffix);
    if (executable.isFile() && executable.isExecutable())
      return executable.absoluteFilePath();
  }
  return {};
}
