#include <QApplication>
#include <QFileInfo>
#include <QPainter>
#include <QRegularExpression>
#include <QStyle>
#include <algorithm>
#include <cmath>

#include "asset_detail.hpp"
#include "assets.hpp"
#include "inventory.hpp"

namespace {
using asset_detail::BuilderConfig;
using asset_detail::Resolve;
QRect Rect(const Json& value) {
  if (!value.is_array() || value.size() != 4) {
    return {};
  }
  for (const auto& coordinate : value) {
    if (!coordinate.is_number()) {
      return {};
    }
  }
  const double x = value[0].get<double>();
  const double y = value[1].get<double>();
  const double maxX = value[2].get<double>();
  const double maxY = value[3].get<double>();
  if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(maxX) ||
      !std::isfinite(maxY)) {
    return {};
  }
  return QRect(static_cast<int>(x), static_cast<int>(y),
               static_cast<int>(maxX - x), static_cast<int>(maxY - y));
}
QRgb ParseColor(QString value) {
  if (value.size() == 6) {
    value += "ff";
  }
  return qRgba(
      value.mid(0, 2).toInt(nullptr, 16), value.mid(2, 2).toInt(nullptr, 16),
      value.mid(4, 2).toInt(nullptr, 16), value.mid(6, 2).toInt(nullptr, 16));
}
}  // namespace

QRect Assets::frame(const QString& path, QString name) const {
  const auto info = QFileInfo(path);
  auto frames = json(info.path() + "/" + info.completeBaseName() + ".frames");
  if (!frames.is_object()) {
    frames = json(info.path() + "/default.frames");
  }
  if (!frames.is_object() && path.startsWith("/humanoid/")) {
    frames = json("/humanoid/" + info.completeBaseName() + ".frames");
  }
  if (!frames.is_object() && path.startsWith("/items/")) {
    frames = json("/items/armors/" + info.completeBaseName() + ".frames");
  }
  if (!frames.is_object()) {
    return {};
  }
  const auto aliases = frames.value("aliases", Json::object());
  for (int i = 0; i < 10 && aliases.contains(utf8(name)); ++i) {
    name = str(aliases[utf8(name)]);
  }
  const auto list = frames.value("frameList", Json::object());
  if (list.contains(utf8(name))) {
    return Rect(list[utf8(name)]);
  }
  const auto grid = frames.value("frameGrid", Json::object());
  if (!grid.is_object() || !grid.contains("size") || !grid.contains("names")) {
    return {};
  }
  const auto size = grid["size"];
  const auto names = grid["names"];
  if (!size.is_array() || size.size() < 2 || !names.is_array() ||
      !size[0].is_number_integer() || !size[1].is_number_integer()) {
    return {};
  }
  const auto width = size[0].get<int>();
  const auto height = size[1].get<int>();
  if (width <= 0 || height <= 0) {
    return {};
  }
  for (size_t y = 0; y < names.size(); ++y) {
    if (!names[y].is_array()) {
      continue;
    }
    for (size_t x = 0; x < names[y].size(); ++x) {
      if (str(names[y][x]) == name) {
        return QRect(static_cast<int>(x) * width, static_cast<int>(y) * height,
                     width, height);
      }
    }
  }
  return {};
}

QImage recolor(QImage image, const QString& directives) {
  if (image.isNull()) {
    return image;
  }
  image = image.convertToFormat(QImage::Format_ARGB32);
  for (const auto& directive : directives.split('?')) {
    if (!directive.startsWith("replace")) {
      continue;
    }
    QHash<QRgb, QRgb> replacements;
    auto matches =
        QRegularExpression(
            R"((?<![a-fA-F0-9])([a-fA-F0-9]{6}(?:[a-fA-F0-9]{2})?)=([a-fA-F0-9]{6}(?:[a-fA-F0-9]{2})?)(?![a-fA-F0-9]))")
            .globalMatch(directive);
    while (matches.hasNext()) {
      const auto match = matches.next();
      replacements[ParseColor(match.captured(1))] =
          ParseColor(match.captured(2));
    }
    if (replacements.isEmpty()) {
      continue;
    }
    for (int y = 0; y < image.height(); ++y) {
      auto* pixels = reinterpret_cast<QRgb*>(image.scanLine(y));
      for (int x = 0; x < image.width(); ++x) {
        const auto it = replacements.constFind(pixels[x]);
        if (it != replacements.constEnd()) {
          pixels[x] = it.value();
        }
      }
    }
  }
  return image;
}

QImage Assets::image(const QString& input, const QString& relativeTo) const {
  try {
    const auto spec = input.section('?', 0, 0);
    const auto path = Resolve(spec.section(':', 0, 0), relativeTo);
    QImage image = QImage::fromData(read(path));
    if (image.isNull()) {
      return image;
    }
    if (spec.contains(':')) {
      const auto name = spec.section(':', 1);
      const auto crop = frame(path, name);
      if (crop.isValid() && image.rect().contains(crop)) {
        image = image.copy(crop);
      } else if (name.startsWith("head") || name.startsWith("chest") ||
                 name.startsWith("pants") || name.startsWith("back")) {
        int x = 0;
        if (name.startsWith("chest")) {
          x = 16;
        } else if (name.startsWith("pants")) {
          x = 32;
        } else if (name.startsWith("back")) {
          x = 48;
        }
        if (image.width() >= x + 16 && image.height() >= 16) {
          image = image.copy(x, 0, 16, 16);
        }
      }
    }
    return recolor(image, input.mid(spec.size()));
  } catch (...) {
    return {};
  }
}
QImage Assets::itemImage(const Json& record) const {
  try {
    const auto item = descriptor(record);
    if (!item.is_object()) {
      return {};
    }
    const auto found = items.constFind(itemName(item));
    Json data = found != items.cend() ? found->data : Json::object();
    const auto relative = found != items.cend() ? found->path : QString("/");
    const auto params = item.value("parameters", Json::object());
    if (params.is_object()) {
      for (auto it = params.begin(); it != params.end(); ++it) {
        data[it.key()] = it.value();
      }
    }
    auto iconData = data.value("inventoryIcon", Json());
    if (iconData.is_null()) {
      iconData = data.value("image", Json());
    }
    QImage result;
    if (iconData.is_string()) {
      result = image(str(iconData), relative);
    } else if (iconData.is_array()) {
      QList<QPair<QImage, QPoint>> layers;
      QRect bounds;
      for (const auto& layer : iconData) {
        const auto pic = image(
            layer.is_string() ? str(layer) : field(layer, "image"), relative);
        if (pic.isNull()) {
          continue;
        }
        const auto position = layer.is_object()
                                  ? layer.value("position", Json::array())
                                  : Json::array();
        QPoint point(-pic.width() / 2, -pic.height() / 2);
        if (position.is_array() && position.size() >= 2 &&
            position[0].is_number() && position[1].is_number()) {
          point += QPoint(static_cast<int>(position[0].get<double>()),
                          -static_cast<int>(position[1].get<double>()));
        }
        bounds = bounds.united(QRect(point, pic.size()));
        layers.push_back({pic, point});
      }
      if (bounds.isValid() && bounds.width() > 0 && bounds.height() > 0 &&
          bounds.width() < 4096 && bounds.height() < 4096) {
        result = QImage(bounds.size(), QImage::Format_ARGB32);
        result.fill(Qt::transparent);
        QPainter painter(&result);
        for (const auto& layer : layers) {
          painter.drawImage(layer.second - bounds.topLeft(), layer.first);
        }
      }
    }
    if (result.isNull() && found != items.cend() &&
        found->category == "material") {
      // Material sprites are tile sheets. The rendering template identifies
      // the representative piece used by the game for inventory icons.
      const auto render = data.value("renderParameters", Json::object());
      const auto definition =
          json(Resolve(field(data, "renderTemplate"), relative));
      const auto pieces = definition.is_object()
                              ? definition.value("pieces", Json::object())
                              : Json::object();
      const auto piece = pieces.value(
          utf8(field(definition, "representativePiece")), Json::object());
      const auto position = piece.value("texturePosition", Json::array());
      const auto size = piece.value("textureSize", Json::array());
      auto texture = field(piece, "texture");
      if (texture.isEmpty()) texture = field(render, "texture");
      const auto sheet = image(texture, relative);
      if (position.is_array() && position.size() == 2 && size.is_array() &&
          size.size() == 2 && position[0].is_number_integer() &&
          position[1].is_number_integer() && size[0].is_number_integer() &&
          size[1].is_number_integer()) {
        const QRect rect(position[0].get<int>(), position[1].get<int>(),
                         size[0].get<int>(), size[1].get<int>());
        if (rect.isValid() && sheet.rect().contains(rect)) {
          result = sheet.copy(rect);
        }
      }
      if (result.isNull()) {
        // Older platform definitions store their sprite directly.
        result = image(field(data, "platformImage"), relative);
      }
    }
    if (result.isNull() && found != items.cend() &&
        found->category == "liquid") {
      const auto drop = items.constFind(field(data, "itemDrop"));
      if (drop != items.cend()) {
        result = image(field(drop->data, "inventoryIcon"), drop->path);
      }
      if (result.isNull()) result = image(field(data, "texture"), relative);
    }
    if (result.isNull()) {
      const auto parts = data.value("animationParts", Json::object());
      if (parts.is_object() && parts.size() == 1 &&
          parts.begin()->is_string()) {
        result = image(str(*parts.begin()), relative);
      }
    }
    if (result.isNull()) {
      const auto builder = BuilderConfig(data);
      const auto parts = builder.is_object()
                             ? builder.value("animationParts", Json::object())
                             : Json::object();
      const auto variants = data.value("animationPartVariants", Json::object());
      const auto order = builder.is_object()
                             ? builder.value("iconDrawables", Json::array())
                             : Json::array();
      const auto gunParts = builder.is_object()
                                ? builder.value("gunParts", Json::array())
                                : Json::array();
      if (parts.is_object() && order.is_array() && !order.empty()) {
        QList<QImage> layers;
        int width = 0;
        int height = 0;
        const auto& drawables = gunParts.empty() ? order : gunParts;
        for (const auto& part : drawables) {
          if (!part.is_string() || !parts.contains(part.get<std::string>())) {
            continue;
          }
          const auto& definition = parts[part.get<std::string>()];
          auto path = definition.is_string() ? str(definition)
                                             : field(definition, "path");
          Json variant = 1;
          if (variants.is_object()) {
            variant = variants.value(part.get<std::string>(), Json(1));
          }
          if (!variant.is_number_integer()) {
            continue;
          }
          path.replace("<variant>", QString::number(variant.get<int>()));
          const auto pic = image(path, relative);
          if (pic.isNull()) {
            continue;
          }
          layers << pic;
          width = gunParts.empty() ? std::max(width, pic.width())
                                   : width + pic.width();
          height = std::max(height, pic.height());
        }
        if (width > 0 && height > 0) {
          result = QImage(width, height, QImage::Format_ARGB32);
          result.fill(Qt::transparent);
          QPainter painter(&result);
          int x = 0;
          for (const auto& pic : layers) {
            painter.drawImage(gunParts.empty() ? (width - pic.width()) / 2 : x,
                              (height - pic.height()) / 2, pic);
            x += pic.width();
          }
        }
      }
    }
    return recolor(result, field(data, "directives"));
  } catch (...) {
    return {};
  }
}

QIcon Assets::icon(const Json& record) const {
  if (record.is_null() || itemName(record).isEmpty()) {
    return {};
  }
  auto image = itemImage(record);
  if (image.isNull()) {
    image = this->image("/interface/inventory/x.png");
  }
  if (image.isNull()) {
    return QApplication::style()->standardIcon(QStyle::SP_MessageBoxQuestion);
  }
  return QIcon(QPixmap::fromImage(
      image.scaled(32, 32, Qt::KeepAspectRatio, Qt::FastTransformation)));
}
