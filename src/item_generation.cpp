#include <QRandomGenerator>
#include <QUuid>

#include "asset_detail.hpp"
#include "assets.hpp"
#include "inventory.hpp"

namespace {
using asset_detail::BuilderConfig;
qint64 RandomSeed() {
  return static_cast<qint64>(QRandomGenerator::global()->generate64() &
                             0x7fffffffffffffffULL);
}
}  // namespace

Json Assets::createItem(const QString& name) const {
  auto item = newDescriptor(utf8(name));
  const auto found = items.constFind(name);
  if (found == items.cend()) {
    return item;
  }
  auto& params = item["parameters"];
  const auto builder = BuilderConfig(found->data);
  if (found->data.contains("builder")) {
    params["seed"] = RandomSeed();
    if (builder.is_object() && builder.contains("animationParts") &&
        builder["animationParts"].is_object()) {
      Json variants = Json::object();
      for (auto it = builder["animationParts"].begin();
           it != builder["animationParts"].end(); ++it) {
        if (it.value().is_object() && it.value().contains("variants") &&
            it.value()["variants"].is_number_integer()) {
          const auto count = it.value()["variants"].get<int>();
          if (count > 0) {
            variants[it.key()] = QRandomGenerator::global()->bounded(count) + 1;
          }
        }
      }
      if (!variants.empty()) {
        params["animationPartVariants"] = std::move(variants);
      }
    }
  }
  if (name == "sapling") {
    QList<QPair<QString, QString>> stems;
    QList<QPair<QString, QString>> leaves;
    for (const auto& path : paths()) {
      if (!path.endsWith(".modularstem") && !path.endsWith(".modularfoliage")) {
        continue;
      }
      const auto tree = json(path);
      const auto shape = field(tree, "shape");
      const auto part = field(tree, "name");
      if (shape.isEmpty() || part.isEmpty()) {
        continue;
      }
      if (path.endsWith(".modularstem") && !tree.value("ceiling", false)) {
        stems.push_back({shape, part});
      } else if (path.endsWith(".modularfoliage")) {
        leaves.push_back({shape, part});
      }
    }
    QList<QPair<QString, QString>> combinations;
    for (const auto& stem : stems) {
      for (const auto& leaf : leaves) {
        if (stem.first == leaf.first) {
          combinations.push_back({stem.second, leaf.second});
        }
      }
    }
    if (!combinations.empty()) {
      const auto chosen = combinations[QRandomGenerator::global()->bounded(
          static_cast<int>(combinations.size()))];
      params = {{"stemName", utf8(chosen.first)},
                {"foliageName", utf8(chosen.second)},
                {"stemHueShift", 0.0},
                {"foliageHueShift", 0.0}};
    }
  } else if (name == "filledcapturepod") {
    QStringList candidates;
    for (auto it = monsters.cbegin(); it != monsters.cend(); ++it) {
      const auto base = it->data.value("baseParameters", Json::object());
      if (base.is_object() && base.value("capturable", false)) {
        candidates << it.key();
      }
    }
    if (!candidates.isEmpty()) {
      const auto type = candidates[QRandomGenerator::global()->bounded(
          static_cast<int>(candidates.size()))];
      const auto monster = monsters.constFind(type);
      const auto& data = monster->data;
      const auto seed = RandomSeed();
      auto title = field(data, "shortdescription");
      if (title.isEmpty()) {
        title = type;
      }
      const Json pet = {
          {"name", utf8(title)},
          {"description", utf8(field(data, "description"))},
          {"portrait", Json::array()},
          {"status",
           {{"dead", false},
            {"resources", Json::object()},
            {"resourceMax", Json::object()},
            {"stats", Json::object()},
            {"effects", Json::array()}}},
          {"config",
           {{"type", utf8(type)},
            {"parameters",
             {{"aggressive", true}, {"seed", seed}, {"level", 1}}}}}};
      params = {{"podUuid", utf8(QUuid::createUuid().toString(QUuid::Id128))},
                {"pets", Json::array({pet})},
                {"currentPets", Json::array({pet})},
                {"description", pet["description"]},
                {"tooltipFields", {{"subtitle", pet["name"]}}}};
    }
  }
  return item;
}
