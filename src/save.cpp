#include "save.hpp"

#include <QFileInfo>
#include <QtEndian>
#include <algorithm>
#include <cstring>
#include <limits>
#include <stdexcept>

namespace {
constexpr int kMaxVariantDepth = 256;

template <typename To, typename From>
To BitCast(const From& value) {
  static_assert(sizeof(To) == sizeof(From));
  To result;
  std::memcpy(&result, &value, sizeof(result));
  return result;
}

void PutVu(QByteArray& out, quint64 number) {
  char buffer[10];
  int pos = 10;
  buffer[--pos] = static_cast<char>(number & 127);
  while ((number >>= 7) != 0) {
    buffer[--pos] = static_cast<char>((number & 127) | 128);
  }
  out.append(buffer + pos, 10 - pos);
}

void PutString(QByteArray& out, const std::string& value) {
  PutVu(out, value.size());
  out.append(value.data(), static_cast<qsizetype>(value.size()));
}

void PutVariant(QByteArray& out, const Json& value) {
  if (value.is_null()) {
    out.append(static_cast<char>(1));
  } else if (value.is_boolean()) {
    out.append(static_cast<char>(3));
    out.append(static_cast<char>(value.get<bool>()));
  } else if (value.is_number_float()) {
    out.append(static_cast<char>(2));
    const auto bits = qToBigEndian(BitCast<quint64>(value.get<double>()));
    out.append(reinterpret_cast<const char*>(&bits), 8);
  } else if (value.is_number_integer()) {
    if (value.is_number_unsigned() &&
        value.get<quint64>() >
            static_cast<quint64>(std::numeric_limits<qint64>::max())) {
      throw std::runtime_error(
          "Integer exceeds Starbound's signed 64-bit range");
    }
    const auto number = value.get<qint64>();
    out.append(static_cast<char>(4));
    PutVu(out, number < 0 ? (static_cast<quint64>(-(number + 1)) << 1) | 1
                          : static_cast<quint64>(number) << 1);
  } else if (value.is_string()) {
    out.append(static_cast<char>(5));
    PutString(out, value.get_ref<const std::string&>());
  } else if (value.is_array()) {
    out.append(static_cast<char>(6));
    PutVu(out, value.size());
    for (const auto& element : value) {
      PutVariant(out, element);
    }
  } else if (value.is_object()) {
    out.append(static_cast<char>(7));
    PutVu(out, value.size());
    for (auto it = value.begin(); it != value.end(); ++it) {
      PutString(out, it.key());
      PutVariant(out, it.value());
    }
  } else {
    throw std::runtime_error("Unsupported JSON value");
  }
}
}  // namespace

QByteArray Reader::take(qsizetype length) {
  if (length < 0 || pos > bytes.size() || length > bytes.size() - pos) {
    throw std::runtime_error("Truncated Starbound data");
  }
  const auto result = bytes.mid(pos, length);
  pos += length;
  return result;
}

quint8 Reader::byte() {
  if (pos >= bytes.size()) {
    throw std::runtime_error("Truncated Starbound data");
  }
  return static_cast<quint8>(bytes.at(pos++));
}

quint64 Reader::vu() {
  quint64 result = 0;
  for (int i = 0; i < 10; ++i) {
    const auto next = byte();
    if (result > (std::numeric_limits<quint64>::max() >> 7)) {
      throw std::runtime_error("Invalid variable length integer");
    }
    result = (result << 7) | (next & 127);
    if ((next & 128) == 0) {
      return result;
    }
  }
  throw std::runtime_error("Invalid variable length integer");
}

quint64 Reader::big64() { return qFromBigEndian<quint64>(take(8).constData()); }

std::string Reader::string() {
  const auto size = vu();
  if (size > static_cast<quint64>(bytes.size() - pos)) {
    throw std::runtime_error("Invalid string length");
  }
  return take(static_cast<qsizetype>(size)).toStdString();
}

Json Reader::map(int depth) {
  if (depth > kMaxVariantDepth) {
    throw std::runtime_error("Excessive data nesting");
  }
  const auto count = vu();
  if (count > static_cast<quint64>(bytes.size() - pos)) {
    throw std::runtime_error("Invalid map length");
  }
  Json result = Json::object();
  for (quint64 i = 0; i < count; ++i) {
    const auto key = string();
    if (result.contains(key)) {
      throw std::runtime_error("Duplicate map key");
    }
    result[key] = variant(depth + 1);
  }
  return result;
}

Json Reader::variant(int depth) {
  if (depth > kMaxVariantDepth) {
    throw std::runtime_error("Excessive data nesting");
  }
  switch (byte()) {
    case 1:
      return nullptr;
    case 2:
      return BitCast<double>(big64());
    case 3:
      return byte() != 0;
    case 4: {
      const auto number = vu();
      return (number & 1) != 0 ? -static_cast<qint64>(number >> 1) - 1
                               : static_cast<qint64>(number >> 1);
    }
    case 5:
      return string();
    case 6: {
      const auto count = vu();
      if (count > static_cast<quint64>(bytes.size() - pos)) {
        throw std::runtime_error("Invalid array length");
      }
      Json array = Json::array();
      for (quint64 i = 0; i < count; ++i) {
        array.push_back(variant(depth + 1));
      }
      return array;
    }
    case 7:
      return map(depth);
    default:
      throw std::runtime_error("Unknown Starbound variant type");
  }
}

Save Save::decode(const QByteArray& bytes) {
  Reader reader(bytes);
  if (reader.take(6) != "SBVJ01") {
    throw std::runtime_error("Invalid SBVJ01 save header");
  }
  Save save;
  save.entityName = reader.string();
  save.version = reader.take(1);
  if (save.version == QByteArray(1, '\x01')) {
    save.version += reader.take(4);
  } else if (save.version != QByteArray(1, '\x00')) {
    throw std::runtime_error("Invalid save version flag");
  }
  save.data = reader.variant();
  save.tail = bytes.mid(reader.pos);
  if (save.entityName != "PlayerEntity" || !save.data.is_object() ||
      !save.data.contains("identity") || !save.data.contains("inventory")) {
    throw std::runtime_error("File is not a player save");
  }
  return save;
}

Save Save::load(const QString& path) {
  auto save = decode(readFile(path));
  save.path = path;
  return save;
}

QByteArray Save::encode() const {
  QByteArray bytes("SBVJ01");
  PutString(bytes, entityName);
  bytes.append(version);
  PutVariant(bytes, data);
  bytes.append(tail);
  return bytes;
}

void Save::store(const QString& destination, bool backup) const {
  const auto bytes = encode();
  if (backup && QFileInfo::exists(destination)) {
    writeFile(destination + ".starsave.bak", readFile(destination));
  }
  writeFile(destination, bytes);
}
bool validPlayer(const Json& j) {
  if (!j.is_object() || !Representable(j)) return false;
  for (const auto* key : {"identity", "inventory", "statusController"}) {
    if (!j.contains(key) || !j[key].is_object()) return false;
  }
  const auto& inventory = j["inventory"];
  const auto& status = j["statusController"];
  if (!inventory.contains("itemBags") || !inventory["itemBags"].is_object() ||
      !status.contains("resourceValues") ||
      !status["resourceValues"].is_object())
    return false;
  if (inventory.contains("currencies") &&
      !inventory["currencies"].is_object() &&
      !inventory["currencies"].is_null())
    return false;
  for (const auto* key : {"blueprints", "techs", "techController", "quests",
                          "shipUpgrades", "aiState"}) {
    if (j.contains(key) && !j[key].is_object() && !j[key].is_null())
      return false;
  }
  return std::all_of(inventory["itemBags"].begin(), inventory["itemBags"].end(),
                     [](const Json& bag) { return bag.is_array(); });
}
