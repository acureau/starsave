#pragma once
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QRect>
#include <QStringList>

#include "json_utils.hpp"

struct AssetInfo {
  QString path;
  QString category;
  QString description;
  Json data;
};
class Assets {
 public:
  QString game;
  QHash<QString, AssetInfo> items, recipes, species, techs, monsters;
  QStringList mods, errors;
  void load(const QString& gamePath);
  QByteArray read(const QString& path) const;
  Json json(const QString& path) const;
  QStringList paths() const;
  QImage image(const QString& path, const QString& relativeTo = {}) const;
  QIcon icon(const Json& record) const;
  Json createItem(const QString& name) const;
  QImage preview(const Json& player, bool armor) const;
  QStringList images() const;
  int count() const { return entries.size(); }

 private:
  struct Entry {
    QString file;
    quint64 offset, length;
    bool packed;
  };
  QHash<QString, Entry> entries;
  QHash<QString, QList<Entry>> patches;
  QByteArray readEntry(const Entry& entry) const;
  void pack(const QString& path);
  void folder(const QString& path);
  void add(const QString& path, const Entry& entry);
  void index();
  QRect frame(const QString& path, QString name) const;
  QImage itemImage(const Json& item) const;
};
QImage recolor(QImage image, const QString& directives);
