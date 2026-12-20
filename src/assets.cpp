#include "assets.hpp"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QtEndian>
#include <algorithm>
#include <stdexcept>

#include "asset_detail.hpp"
#include "game_discovery.hpp"
#include "save.hpp"

namespace asset_detail {
QString Resolve(QString path, const QString& relativeTo) {
  if (!path.startsWith('/')) {
    path = QFileInfo(relativeTo).path() + "/" + path;
  }
  return QDir::cleanPath(path).toLower();
}
Json BuilderConfig(const Json& data) {
  const auto builder = data.value("builderConfig", Json::object());
  if (builder.is_array() && !builder.empty()) {
    return builder.front();
  }
  return builder;
}
}  // namespace asset_detail

QByteArray Assets::readEntry(const Entry& entry) const {
  QFile file(entry.file);
  if (!file.open(QIODevice::ReadOnly)) {
    return {};
  }
  if (!entry.packed) {
    return file.readAll();
  }
  if (!file.seek(static_cast<qint64>(entry.offset))) {
    return {};
  }
  return file.read(static_cast<qint64>(entry.length));
}

void Assets::add(const QString& path, const Entry& entry) {
  auto key = path.toLower();
  if (key.endsWith(".patch")) {
    patches[key.chopped(6)].push_back(entry);
  } else {
    entries[key] = entry;
  }
}

void Assets::pack(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    throw std::runtime_error("Cannot open asset pack");
  }
  const auto header = file.read(16);
  if (header.size() != 16 || header.left(8) != "SBAsset6") {
    throw std::runtime_error("Unsupported asset pack header");
  }
  const auto offset = qFromBigEndian<quint64>(header.constData() + 8);
  if (offset < 16 || offset > static_cast<quint64>(file.size()) ||
      !file.seek(static_cast<qint64>(offset))) {
    throw std::runtime_error("Invalid asset index offset");
  }
  const auto bytes = file.readAll();
  Reader reader(bytes);
  if (reader.take(5) != "INDEX") {
    throw std::runtime_error("Missing asset index");
  }
  const auto metadata = reader.map();
  const auto count = reader.vu();
  if (count > static_cast<quint64>(bytes.size()) / 17) {
    throw std::runtime_error("Invalid asset index count");
  }
  QList<QPair<QString, Entry>> indexed;
  indexed.reserve(static_cast<qsizetype>(count));
  for (quint64 i = 0; i < count; ++i) {
    const auto key = QString::fromStdString(reader.string());
    const auto begin = reader.big64();
    const auto size = reader.big64();
    if (begin > offset || size > offset - begin) {
      throw std::runtime_error("Invalid asset position");
    }
    indexed.push_back({key, {path, begin, size, true}});
  }
  for (const auto& entry : indexed) {
    add(entry.first, entry.second);
  }
  auto name = field(metadata, "friendlyName");
  if (name.isEmpty()) {
    name = QFileInfo(path).fileName();
  }
  mods << name + " — " + path;
}

void Assets::folder(const QString& path) {
  QStringList files;
  QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories);
  while (it.hasNext()) {
    files << it.next();
  }
  std::sort(files.begin(), files.end());
  const QDir root(path);
  for (const auto& file : files) {
    if (file.endsWith(".pak", Qt::CaseInsensitive) ||
        file.endsWith(".modpak", Qt::CaseInsensitive)) {
      try {
        pack(file);
      } catch (const std::exception& e) {
        errors << file + ": " + e.what();
      }
    } else {
      add("/" + root.relativeFilePath(file), {file, 0, 0, false});
    }
  }
}

void Assets::load(const QString& gamePath) {
  *this = Assets{};
  game = gamePath;
  pack(game + "/assets/packed.pak");
  if (QFileInfo(game + "/assets/user").isDir()) {
    folder(game + "/assets/user");
  }
  const QDir modDir(game + "/mods");
  for (const auto& info : modDir.entryInfoList(
           QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
    try {
      if (info.isDir()) {
        mods << info.absoluteFilePath();
        folder(info.absoluteFilePath());
      } else if (info.suffix() == "pak" || info.suffix() == "modpak") {
        pack(info.absoluteFilePath());
      }
    } catch (const std::exception& e) {
      errors << info.absoluteFilePath() + ": " + e.what();
    }
  }
  for (const auto& library : steamLibraries()) {
    const QDir workshop(library + "/steamapps/workshop/content/211820");
    for (const auto& mod : workshop.entryInfoList(
             QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
      mods << mod.absoluteFilePath();
      folder(mod.absoluteFilePath());
    }
  }
  index();
}

QByteArray Assets::read(const QString& path) const {
  const auto it = entries.constFind(QDir::cleanPath(path).toLower());
  return it == entries.cend() ? QByteArray{} : readEntry(*it);
}

Json Assets::json(const QString& path) const {
  try {
    const auto key = QDir::cleanPath(path).toLower();
    const auto bytes = read(key);
    if (bytes.isEmpty()) {
      return nullptr;
    }
    auto result = readJson(bytes);
    for (const auto& entry : patches.value(key)) {
      try {
        const auto patch = readJson(readEntry(entry));
        if (!patch.is_array()) {
          continue;
        }
        if (!patch.empty() && patch.front().is_array()) {
          for (const auto& group : patch) {
            try {
              result = result.patch(group);
            } catch (...) {
            }
          }
        } else {
          result = result.patch(patch);
        }
      } catch (...) {
      }
    }
    return result;
  } catch (...) {
    return nullptr;
  }
}

QStringList Assets::paths() const {
  auto list = entries.keys();
  list.sort();
  return list;
}

QStringList Assets::images() const {
  QStringList list;
  for (const auto& path : paths()) {
    if (path.endsWith(".png")) {
      list << path;
    }
  }
  return list;
}

void Assets::index() {
  static const QSet<QString> kNonItemExtensions = {
      "png",    "frames",    "lua",      "ogg",   "wav",
      "config", "animation", "particle", "patch", "weaponcolors"};
  for (const auto& path : paths()) {
    const auto ext = QFileInfo(path).suffix();
    bool item = path.startsWith("/items/") || ext == "object" ||
                ext == "material" || ext == "liquid" || ext == "codexitem";
    if (kNonItemExtensions.contains(ext)) {
      item = false;
    }
    if (!item && ext != "species" && ext != "recipe" && ext != "tech" &&
        ext != "monstertype") {
      continue;
    }
    auto data = json(path);
    if (!data.is_object()) {
      continue;
    }
    QString name;
    if (ext == "species") {
      name = field(data, "kind");
      if (!name.isEmpty()) {
        species.insert(name, {path, ext, name, std::move(data)});
      }
    } else if (ext == "monstertype") {
      name = field(data, "type");
      if (!name.isEmpty()) {
        monsters.insert(name, {path, ext, field(data, "shortdescription"),
                               std::move(data)});
      }
    } else if (ext == "tech") {
      name = field(data, "name");
      if (name.isEmpty()) {
        name = QFileInfo(path).baseName();
      }
      techs.insert(name, {path, field(data, "type"),
                          field(data, "shortDescription"), std::move(data)});
    } else if (ext == "recipe") {
      if (!data.contains("output")) {
        continue;
      }
      const auto& output = data["output"];
      name = output.is_string() ? str(output) : field(output, "item");
      if (name.isEmpty()) {
        name = field(output, "name");
      }
      const auto group = data.value("groups", Json::array());
      const auto category =
          group.is_array() && !group.empty() ? str(group[0]) : QString("other");
      if (!name.isEmpty()) {
        recipes.insert(name, {path, category, name, std::move(data)});
      }
    } else {
      name = field(data, "itemName");
      if (name.isEmpty()) {
        name = field(data, "objectName");
      }
      if (name.isEmpty()) {
        name = field(data, "materialName");
      }
      if (name.isEmpty()) {
        name = field(data, "name");
      }
      if (name.isEmpty()) {
        continue;
      }
      items.insert(
          name, {path, ext, field(data, "shortdescription"), std::move(data)});
    }
  }
}
