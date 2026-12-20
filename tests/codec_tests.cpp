#include <QFileInfo>
#include <cmath>
#include <iostream>
#include <limits>

#include "test_support.hpp"

namespace test {
void codecTests(const QString& directory) {
  auto document = fixture();
  document.tail = QByteArray::fromHex("00ff81");
  const auto bytes = document.encode();
  require(bytes.startsWith(QByteArray::fromHex(
              "5342564a30310c506c61796572456e74697479010000001f07")),
          "incorrect header encoding");
  auto decoded = Save::decode(bytes);
  require(decoded.data == document.data, "data mismatch");
  require(decoded.tail == document.tail, "trailing bytes lost");
  require(decoded.encode() == bytes, "non-identical data round trip");
  require(std::signbit(decoded.data["unknown"]["zero"].get<double>()),
          "negative zero lost");
  auto noVersion = fixture();
  noVersion.version = QByteArray(1, '\0');
  const auto noVersionBytes = noVersion.encode();
  require(Save::decode(noVersionBytes).encode() == noVersionBytes,
          "absent version did not round trip");
  auto badVersion = bytes;
  badVersion[19] = 2;
  rejects([&] { Save::decode(badVersion); }, "invalid version flag accepted");
  auto otherEntity = fixture();
  otherEntity.entityName = "OtherEntity";
  const auto otherBytes = otherEntity.encode();
  rejects([&] { Save::decode(otherBytes); }, "non-player entity accepted");
  auto missingIdentity = fixture();
  missingIdentity.data.erase("identity");
  const auto missingBytes = missingIdentity.encode();
  rejects([&] { Save::decode(missingBytes); }, "missing identity accepted");
  auto badMagic = bytes;
  badMagic[0] = 'X';
  rejects([&] { Save::decode(badMagic); }, "invalid magic accepted");
  rejects([&] { Save::decode(bytes.left(25)); }, "truncated document accepted");
  auto reader = Reader(QByteArray::fromHex("ffffffffffffffffffff"));
  rejects([&] { reader.vu(); }, "overflowing VLQ accepted");
  Reader maxVarint(QByteArray::fromHex("81ffffffffffffffff7f"));
  require(maxVarint.vu() == std::numeric_limits<quint64>::max(),
          "maximum VLQ value failed");
  Reader highVarint(QByteArray::fromHex("82ffffffffffffffff7f"));
  rejects([&] { highVarint.vu(); }, "out-of-range VLQ accepted");
  Reader duplicateMap(QByteArray::fromHex("0702016101016101"));
  rejects([&] { duplicateMap.variant(); }, "duplicate map key accepted");
  Reader unknownVariant(QByteArray::fromHex("09"));
  rejects([&] { unknownVariant.variant(); }, "unknown variant accepted");
  Reader invalidString(QByteArray::fromHex("7f"));
  rejects([&] { invalidString.string(); }, "oversized string accepted");
  QByteArray deep;
  for (int i = 0; i < 260; ++i) {
    deep.append(char(6));
    deep.append(char(1));
  }
  deep.append(char(1));
  Reader deepReader(deep);
  rejects([&] { deepReader.variant(); }, "excessive nesting accepted");
  const auto unicode = readJson(writeJson(document.data));
  require(unicode == document.data, "JSON not lossless for normal values");
  const Json nonFinite = {
      {"nan", std::numeric_limits<double>::quiet_NaN()},
      {"inf", std::numeric_limits<double>::infinity()},
      {"negative", -std::numeric_limits<double>::infinity()},
      {"string", "NaN"}};
  const auto restored = readJson(writeJson(nonFinite));
  require(std::isnan(restored["nan"].get<double>()) &&
              std::isinf(restored["inf"].get<double>()) &&
              restored["negative"].get<double>() < 0 &&
              restored["string"] == "NaN",
          "non-finite JSON round trip failed");
  const auto rawNonFinite = readJson(
      R"({"values":[NaN, Infinity, -Infinity], "nested":{"x":-Infinity}, "text":"NaN"})");
  require(std::isnan(rawNonFinite["values"][0].get<double>()) &&
              std::isinf(rawNonFinite["values"][1].get<double>()) &&
              rawNonFinite["values"][2].get<double>() < 0 &&
              rawNonFinite["nested"]["x"].get<double>() < 0 &&
              rawNonFinite["text"] == "NaN",
          "non-finite JSON import failed");
  rejects([&] { readJson("{not json}"); }, "malformed JSON accepted");
  auto outOfRange = fixture();
  outOfRange.data["unknown"]["big"] = std::numeric_limits<quint64>::max();
  rejects([&] { outOfRange.encode(); }, "out-of-range integer encoded");
  require(field(Json{{"name", "value"}}, "name") == "value" &&
              field(Json::array(), "name").isEmpty() &&
              str(Json(nullptr)).isEmpty() && str(Json(42)) == "42",
          "JSON string helpers failed");
  const auto file = directory + "/test.player";
  document.store(file, false);
  require(Save::load(file).path == file, "loaded save path missing");
  decoded.data["identity"]["name"] = "Edited";
  decoded.store(file, true);
  require(Save::load(file).data["identity"]["name"] == "Edited",
          "edited file not persisted");
  require(readFile(file + ".starsave.bak") == bytes,
          "backup differs from original");
  const auto fresh = directory + "/fresh.player";
  document.store(fresh, true);
  require(!QFileInfo::exists(fresh + ".starsave.bak"),
          "backup created without an original file");
  std::cout << "PASS codec, integer limits, malformed input, backup and JSON\n";
}
}  // namespace test
