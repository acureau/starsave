#include <QBuffer>
#include <QDir>
#include <QImage>
#include <QtEndian>

#include "test_support.hpp"

namespace test {
namespace {
void append64(QByteArray& out, quint64 value) {
  auto encoded = qToBigEndian(value);
  out.append(reinterpret_cast<const char*>(&encoded), 8);
}
void appendVu(QByteArray& out, quint64 value) {
  QByteArray encoded;
  encoded.prepend(char(value & 127));
  while ((value >>= 7)) encoded.prepend(char(128 | (value & 127)));
  out += encoded;
}
}  // namespace
void makePack(const QString& path) {
  QImage image(16, 16, QImage::Format_ARGB32);
  image.fill(qRgb(255, 0, 0));
  QByteArray png;
  QBuffer buffer(&png);
  buffer.open(QIODevice::WriteOnly);
  image.save(&buffer, "PNG");
  QImage shortImage(16, 8, QImage::Format_ARGB32);
  shortImage.fill(qRgb(0, 0, 255));
  QByteArray shortPng;
  QBuffer shortBuffer(&shortPng);
  shortBuffer.open(QIODevice::WriteOnly);
  shortImage.save(&shortBuffer, "PNG");
  QImage humanoid(86, 43, QImage::Format_ARGB32);
  humanoid.fill(Qt::transparent);
  for (int y = 5; y < 30; y++)
    for (int x = 60; x < 70; x++) humanoid.setPixel(x, y, qRgb(255, 0, 0));
  QByteArray sprite;
  QBuffer spriteBuffer(&sprite);
  spriteBuffer.open(QIODevice::WriteOnly);
  humanoid.save(&spriteBuffer, "PNG");
  QList<QPair<QString, QByteArray>> entries = {
      {"/items/test/test.item",
       R"({"itemName":"testitem","shortdescription":"Test Item","inventoryIcon":"icon.png","maxStack":99})"},
      {"/items/test/apple.item",
       R"({"itemName":"apple","shortdescription":"Apple","inventoryIcon":"icon.png","maxStack":1000})"},
      {"/items/test/broken.item",
       R"({"itemName":"broken","shortdescription":"Broken","inventoryIcon":"icon.png"})"},
      {"/items/test/sapling.item",
       R"({"itemName":"sapling","shortdescription":"Sapling","inventoryIcon":"icon.png"})"},
      {"/items/test/filledcapturepod.item",
       R"({"itemName":"filledcapturepod","shortdescription":"Pod","inventoryIcon":"icon.png"})"},
      {"/items/test/framed.item",
       R"({"itemName":"framed","shortdescription":"Framed","inventoryIcon":"framed.png:a"})"},
      {"/items/test/framed.frames",
       R"({"aliases":{"a":"frame1"},"frameList":{"frame1":[2,1,4,3]}})"},
      {"/tiles/materials/test.material",
       R"({"materialName":"testblock","renderTemplate":"/tiles/testtemplate.config","renderParameters":{"texture":"block.png"}})"},
      {"/tiles/testtemplate.config",
       R"({"representativePiece":"base","pieces":{"base":{"texturePosition":[2,1],"textureSize":[4,4]}}})"},
      {"/tiles/materials/block.png", shortPng},
      {"/items/test/colors.weaponcolors", R"({"name":"notanitem","swaps":[]})"},
      {"/items/test/badframes.frames", R"({"frameList":{"bad":"invalid"}})"},
      {"/items/test/icon.png", png},
      {"/items/test/framed.png", png},
      {"/items/test/badframes.png", png},
      {"/items/test/short.png", shortPng},
      {"/interface/inventory/x.png", png},
      {"/recipes/test.recipe",
       R"({"input":[],"output":{"item":"testitem","count":1},"groups":["plain"]})"},
      {"/species/human.species", R"({"kind":"human"})"},
      {"/objects/test/chair.object",
       R"({"objectName":"chair","shortdescription":"Chair","inventoryIcon":"icon.png"})"},
      {"/tech/test.tech",
       R"({"name":"dash","type":"body","shortDescription":"Dash","description":"Test dash"})"},
      {"/tech/noname.tech", R"({"type":"head","description":"Nameless"})"},
      {"/monsters/test.monstertype",
       R"({"type":"critter","shortdescription":"Critter","description":"A critter","baseParameters":{"capturable":true}})"},
      {"/modularstem/test.modularstem", R"({"shape":"round","name":"stem"})"},
      {"/modularfoliage/test.modularfoliage",
       R"({"shape":"round","name":"leaf"})"},
      {"/humanoid/human/malehead.png", sprite},
      {"/humanoid/human/malebody.png", sprite},
      {"/humanoid/human/frontarm.png", sprite},
      {"/humanoid/human/backarm.png", sprite}};
  QByteArray data("SBAsset6");
  data.append(QByteArray(8, '\0'));
  QByteArray index("INDEX");
  index.append(char(0));
  appendVu(index, entries.size());
  for (const auto& entry : entries) {
    auto name = entry.first.toUtf8();
    appendVu(index, name.size());
    index += name;
    append64(index, data.size());
    append64(index, entry.second.size());
    data += entry.second;
  }
  qToBigEndian<quint64>(data.size(), data.data() + 8);
  data += index;
  writeFile(path, data);
}
QString mockGame(const QString& directory) {
  auto game = directory + "/Starbound";
  require(QDir().mkpath(game + "/assets"), "mkdir assets");
  require(QDir().mkpath(game + "/mods/testmod/items/test"), "mkdir mods");
  require(QDir().mkpath(game + "/storage/player"), "mkdir players");
  makePack(game + "/assets/packed.pak");
  writeFile(game + "/mods/testmod/items/test/test.item.patch",
            R"([{"op":"replace","path":"/maxStack","value":123}])");
  writeFile(game + "/mods/testmod/items/test/apple.item.patch",
            R"([[{"op":"add","path":"/custom","value":true}]])");
  writeFile(game + "/mods/testmod/items/test/broken.item.patch", "{bad json");
  writeFile(game + "/mods/broken.pak", "not an asset pack");
  return game;
}
}  // namespace test
