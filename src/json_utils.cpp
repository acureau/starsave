#include "json_utils.hpp"

#include <QFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {
template <class Func>
void VisitValues(Json& value, Func& func) {
  if (value.is_array() || value.is_object()) {
    for (auto& child : value) {
      VisitValues(child, func);
    }
  } else {
    func(value);
  }
}
}  // namespace

QString field(const Json& object, const char* key) {
  return object.is_object() && object.contains(key) ? str(object[key])
                                                    : QString();
}

QString str(const Json& value) {
  if (value.is_string()) {
    return QString::fromStdString(value.get<std::string>());
  }
  if (value.is_null()) {
    return {};
  }
  return QString::fromStdString(value.dump());
}

std::string utf8(const QString& value) { return value.toUtf8().toStdString(); }

Json readJson(const QByteArray& bytes) {
  try {
    return Json::parse(bytes.constBegin(), bytes.constEnd(), nullptr, true,
                       true);
  } catch (const Json::parse_error&) {
    // Recover NaN and Infinity values written by the original Python exporter.
    const auto source = QString::fromUtf8(bytes);
    const auto marker = QUuid::createUuid().toString(QUuid::Id128);
    const auto regex = QRegularExpression(
        R"rx("(?:[^"\\]|\\.)*"|(?<![\w.])(-?Infinity|NaN)(?![\w.]))rx");
    auto matches = regex.globalMatch(source);
    QString replaced;
    qsizetype position = 0;
    while (matches.hasNext()) {
      const auto match = matches.next();
      replaced += source.mid(position, match.capturedStart() - position);
      if (match.captured(1).isEmpty()) {
        replaced += match.captured();
      } else {
        replaced += "\"" + marker + match.captured(1) + "\"";
      }
      position = match.capturedEnd();
    }
    replaced += source.mid(position);
    const auto encoded = replaced.toUtf8();
    auto result = Json::parse(encoded.constBegin(), encoded.constEnd(), nullptr,
                              true, true);
    auto restore = [&](Json& value) {
      if (!value.is_string()) {
        return;
      }
      const auto text = str(value);
      if (!text.startsWith(marker)) {
        return;
      }
      const auto token = text.mid(marker.size());
      if (token == "NaN") {
        value = std::numeric_limits<double>::quiet_NaN();
      } else if (token == "Infinity") {
        value = std::numeric_limits<double>::infinity();
      } else if (token == "-Infinity") {
        value = -std::numeric_limits<double>::infinity();
      }
    };
    VisitValues(result, restore);
    return result;
  }
}

QByteArray writeJson(const Json& value) {
  auto copy = value;
  const auto marker = QUuid::createUuid().toString(QUuid::Id128);
  auto convert = [&](Json& entry) {
    if (!entry.is_number_float()) {
      return;
    }
    const auto number = entry.get<double>();
    if (std::isfinite(number)) {
      return;
    }
    const char* token = std::isnan(number) ? "NaN"
                        : number < 0       ? "-Infinity"
                                           : "Infinity";
    entry = utf8(marker + token);
  };
  VisitValues(copy, convert);
  auto result = QByteArray::fromStdString(copy.dump(2));
  for (const auto& token : QStringList{"NaN", "Infinity", "-Infinity"}) {
    result.replace(("\"" + marker + token + "\"").toUtf8(), token.toUtf8());
  }
  return result;
}

QByteArray readFile(const QString& path) {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly)) {
    throw std::runtime_error(utf8(file.errorString()));
  }
  return file.readAll();
}

void writeFile(const QString& path, const QByteArray& bytes) {
  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() ||
      !file.commit()) {
    throw std::runtime_error(utf8(file.errorString()));
  }
}

const Json* Find(const Json& data, const QString& path) {
  try {
    return &data.at(Pointer(utf8(path)));
  } catch (...) {
    return nullptr;
  }
}

Json Get(const Json& data, const QString& path) {
  const auto* value = Find(data, path);
  return value ? *value : Json(nullptr);
}

QString PointerPart(QString key) {
  return key.replace("~", "~0").replace("/", "~1");
}

QString DecodePointerPart(QString key) {
  return key.replace("~1", "/").replace("~0", "~");
}

bool Representable(const Json& value) {
  if (value.is_number_unsigned()) {
    return value.get<quint64>() <=
           static_cast<quint64>(std::numeric_limits<qint64>::max());
  }
  return !value.is_structured() ||
         std::all_of(value.begin(), value.end(), Representable);
}
