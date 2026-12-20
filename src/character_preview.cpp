#include <QPainter>
#include <cmath>

#include "asset_detail.hpp"
#include "assets.hpp"
#include "inventory.hpp"

using asset_detail::Resolve;

QImage Assets::preview(const Json& player, bool armor) const {
  QImage canvas(43, 43, QImage::Format_ARGB32);
  canvas.fill(Qt::transparent);
  try {
    const auto& identity = player.at("identity");
    const auto& inventory = player.at("inventory");
    const auto race = field(identity, "species");
    const auto gender = field(identity, "gender");
    const auto stance = field(identity, "personalityIdle");
    const auto base = "/humanoid/" + race + "/";
    const auto bodyDir = field(identity, "bodyDirectives");
    const int index = stance.section('.', -1).toInt();
    QPainter painter(&canvas);
    auto draw = [&](const QString& path, const QString& pose,
                    const QString& dir, bool head = false) {
      auto sprite = image(path);
      if (sprite.isNull()) {
        return;
      }
      auto box = frame(path, pose);
      if (!box.isValid()) {
        box = QRect((head ? 1 : index) * 43, 0, 43, 43);
      }
      if (sprite.rect().contains(box)) {
        sprite = sprite.copy(box);
      } else if (sprite.width() > 43 || sprite.height() > 43) {
        sprite = sprite.copy(0, 0, 43, 43);
      }
      painter.drawImage(0, 0, recolor(sprite, dir));
    };
    auto cosmetic = [&](const QString& part, const QString& subpart,
                        const QString& pose) {
      if (!armor) {
        return;
      }
      auto slot = inventory.value(utf8(part + "CosmeticSlot"), Json());
      if (slot.is_null()) {
        slot = inventory.value(utf8(part + "Slot"), Json());
      }
      const auto item = descriptor(slot);
      const auto found = items.constFind(itemName(item));
      if (found == items.cend()) {
        return;
      }
      const auto frames = found->data.value(utf8(gender + "Frames"), Json());
      const auto path = frames.is_string()
                            ? str(frames)
                            : field(frames, utf8(subpart).c_str());
      if (path.isEmpty()) {
        return;
      }
      const auto params = item.value("parameters", Json::object());
      auto directives = field(params, "directives");
      if (directives.isEmpty() && found->data.contains("colorOptions")) {
        const auto& options = found->data["colorOptions"];
        const auto color = params.value("colorIndex", Json(0));
        if (options.is_array() && !options.empty() && color.is_number()) {
          const double raw = color.get<double>();
          if (std::isfinite(raw) && raw >= 0) {
            const auto index = static_cast<size_t>(std::fmod(
                                   raw, static_cast<double>(options.size()))) %
                               options.size();
            const auto& replacement = options[index];
            if (replacement.is_object()) {
              directives = "?replace";
              for (auto it = replacement.begin(); it != replacement.end();
                   ++it) {
                directives += ";" + QString::fromStdString(it.key()) + "=" +
                              str(it.value());
              }
            }
          }
        }
      }
      draw(Resolve(path, found->path), pose, directives, part == "head");
    };
    auto hair = [&](const QString& prefix) {
      const auto group = field(identity, utf8(prefix + "Group").c_str());
      const auto type = field(identity, utf8(prefix + "Type").c_str());
      if (!group.isEmpty() && !type.isEmpty()) {
        draw(base + group + "/" + type + ".png", "normal",
             field(identity, utf8(prefix + "Directives").c_str()), true);
      }
    };
    draw(base + "backarm.png", stance, bodyDir);
    cosmetic("chest", "backSleeve", stance);
    cosmetic("back", {}, stance);
    draw(base + gender + "head.png", "normal", bodyDir, true);
    hair("hair");
    draw(base + gender + "body.png", stance, bodyDir);
    cosmetic("legs", {}, stance);
    cosmetic("chest", "body", stance);
    draw(base + "frontarm.png", stance, bodyDir);
    cosmetic("chest", "frontSleeve", stance);
    hair("facialMask");
    hair("facialHair");
    cosmetic("head", {}, "normal");
  } catch (...) {
  }
  return canvas.scaled(129, 129, Qt::KeepAspectRatio, Qt::FastTransformation);
}
