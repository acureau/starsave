#include "inventory.hpp"

#include <algorithm>
#include <limits>
#include <numeric>
#include <vector>

namespace {
qint64 ItemCount(const Json& item) {
  const auto content = descriptor(item);
  if (!content.is_object() || !content.contains("count") ||
      !content["count"].is_number_integer()) {
    return 0;
  }
  const auto& count = content["count"];
  if (count.is_number_unsigned() &&
      count.get<quint64>() >
          static_cast<quint64>(std::numeric_limits<qint64>::max())) {
    return std::numeric_limits<qint64>::max();
  }
  return count.get<qint64>();
}

bool LinkLocation(const Json& link, qint64& location) {
  if (!link.is_object() || !link.contains("location") ||
      !link["location"].is_number_integer()) {
    return false;
  }
  const auto& value = link["location"];
  if (value.is_number_unsigned() &&
      value.get<quint64>() >
          static_cast<quint64>(std::numeric_limits<qint64>::max())) {
    return false;
  }
  location = value.get<qint64>();
  return true;
}

void VisitBarLinks(Json& player, const std::function<void(Json&)>& update) {
  if (!player.is_object()) {
    return;
  }
  auto inventory = player.find("inventory");
  if (inventory == player.end() || !inventory->is_object()) {
    return;
  }
  auto bar = inventory->find("customBar");
  if (bar == inventory->end() || !bar->is_array()) {
    return;
  }
  for (auto& group : *bar) {
    if (!group.is_array()) {
      continue;
    }
    for (auto& pair : group) {
      if (!pair.is_array()) {
        continue;
      }
      for (auto& link : pair) {
        update(link);
      }
    }
  }
}

bool LinkMatches(const Json& link, const QString& path) {
  if (!path.startsWith("/inventory/itemBags/") || !link.is_object() ||
      !link.contains("type")) {
    return false;
  }
  qint64 linkLocation = 0;
  if (!LinkLocation(link, linkLocation)) {
    return false;
  }
  const auto bag = DecodePointerPart(path.section('/', 3, 3));
  bool ok = false;
  const auto location = path.section('/', 4, 4).toLongLong(&ok);
  return ok && str(link["type"]) == bag && linkLocation == location;
}

void RedirectLink(Json& link, const QString& destination) {
  if (!destination.startsWith("/inventory/itemBags/")) {
    link = nullptr;
    return;
  }
  const auto bag = DecodePointerPart(destination.section('/', 3, 3));
  link["type"] = utf8(bag);
  link["location"] = destination.section('/', 4, 4).toLongLong();
}

bool NumericalRegion(const Json& region) {
  return region.is_array() && region.size() == 4 &&
         std::all_of(region.begin(), region.end(),
                     [](const Json& value) { return value.is_number(); });
}

int RepairRegions(Json& value) {
  int changes = 0;
  if (NumericalRegion(value)) {
    if (value[0] > value[2]) {
      std::swap(value[0], value[2]);
      ++changes;
    }
    if (value[1] > value[3]) {
      std::swap(value[1], value[3]);
      ++changes;
    }
  } else if (value.is_array() || value.is_object()) {
    for (auto& region : value) {
      changes += RepairRegions(region);
    }
  }
  return changes;
}

int RepairRanges(Json& object) {
  int changes = 0;
  if (object.is_object()) {
    for (auto it = object.begin(); it != object.end(); ++it) {
      if (it.key() == "swooshOffsetRegions") {
        changes += RepairRegions(it.value());
      } else {
        changes += RepairRanges(it.value());
      }
    }
  } else if (object.is_array()) {
    for (auto& value : object) {
      changes += RepairRanges(value);
    }
  }
  return changes;
}
}  // namespace

Json descriptor(const Json& item) {
  if (item.is_object() && item.contains("content")) {
    return item["content"];
  }
  return item;
}

Json itemRecord(const Json& item, int version) {
  if (item.is_null()) {
    return nullptr;
  }
  if (item.is_object() && item.contains("content")) {
    return item;
  }
  return {{"id", "Item"}, {"version", version}, {"content", item}};
}

Json newDescriptor(const std::string& name, qint64 count) {
  return {{"name", name}, {"count", count}, {"parameters", Json::object()}};
}

QString itemName(const Json& record) {
  const auto item = descriptor(record);
  return item.is_object() && item.contains("name") ? str(item["name"])
                                                   : QString();
}
bool validItem(const Json& j) {
  if (j.is_null()) return true;
  const auto item = descriptor(j);
  return item.is_object() && Representable(item) && item.contains("name") &&
         item["name"].is_string() && item.contains("count") &&
         item["count"].is_number_integer() && item["count"] > 0 &&
         (!item.contains("parameters") || item["parameters"].is_object());
}
void swapInventorySlots(Json& player, const QString& from, const QString& to) {
  if (!player.is_object() || from == to || from.isEmpty() || to.isEmpty()) {
    return;
  }
  const auto fromPointer = Pointer(utf8(from));
  const auto toPointer = Pointer(utf8(to));
  if (!player.contains(fromPointer) || !player.contains(toPointer)) {
    return;
  }
  auto& a = player.at(fromPointer);
  auto& b = player.at(toPointer);
  std::swap(a, b);
  VisitBarLinks(player, [&](Json& link) {
    if (LinkMatches(link, from)) {
      RedirectLink(link, to);
    } else if (LinkMatches(link, to)) {
      RedirectLink(link, from);
    }
  });
}

void removeInventorySlot(Json& player, const QString& path) {
  if (!player.is_object()) {
    return;
  }
  const auto pointer = Pointer(utf8(path));
  if (player.contains(pointer)) {
    player.at(pointer) = nullptr;
  }
  VisitBarLinks(player, [&](Json& link) {
    if (LinkMatches(link, path)) {
      link = nullptr;
    }
  });
}

void sortInventoryBag(Json& player, const QString& bag, int type,
                      const std::function<QString(const Json&)>& category) {
  if (!player.is_object()) {
    return;
  }
  auto inventory = player.find("inventory");
  if (inventory == player.end() || !inventory->is_object()) {
    return;
  }
  auto bags = inventory->find("itemBags");
  if (bags == inventory->end() || !bags->is_object()) {
    return;
  }
  auto entry = bags->find(utf8(bag));
  if (entry == bags->end() || !entry->is_array()) {
    return;
  }
  auto& original = *entry;
  const auto size = original.size();
  std::vector<size_t> indexes(size);
  std::iota(indexes.begin(), indexes.end(), 0);

  std::vector<QString> names(size);
  std::vector<QString> categories(size);
  std::vector<qint64> counts(size);
  for (size_t i = 0; i < size; ++i) {
    if (original[i].is_null()) {
      continue;
    }
    names[i] = itemName(original[i]);
    if (type == 1) {
      categories[i] = category(original[i]);
    } else if (type == 2) {
      counts[i] = ItemCount(original[i]);
    }
  }

  std::stable_sort(indexes.begin(), indexes.end(), [&](size_t a, size_t b) {
    const auto& lhs = original[a];
    const auto& rhs = original[b];
    if (lhs.is_null() != rhs.is_null()) {
      return !lhs.is_null();
    }
    if (lhs.is_null()) {
      return false;
    }
    if (type == 2 && counts[a] != counts[b]) {
      return counts[a] > counts[b];
    }
    if (type == 1 && categories[a] != categories[b]) {
      return categories[a] < categories[b];
    }
    return names[a].compare(names[b], Qt::CaseInsensitive) < 0;
  });

  Json sorted = Json::array();
  std::vector<size_t> locations(size);
  for (size_t i = 0; i < size; ++i) {
    sorted.push_back(std::move(original[indexes[i]]));
    locations[indexes[i]] = i;
  }
  original = std::move(sorted);
  VisitBarLinks(player, [&](Json& link) {
    if (!link.is_object() || !link.contains("type") ||
        str(link["type"]) != bag) {
      return;
    }
    qint64 index = 0;
    if (LinkLocation(link, index) && index >= 0 &&
        static_cast<size_t>(index) < locations.size()) {
      link["location"] = locations[static_cast<size_t>(index)];
    }
  });
}

void clearHeldItems(Json& player) {
  VisitBarLinks(player, [](Json& link) { link = nullptr; });
  if (!player.is_object()) {
    return;
  }
  auto inventory = player.find("inventory");
  if (inventory == player.end() || !inventory->is_object()) {
    return;
  }
  for (const auto* key : {"primaryHeldSlot", "altHeldSlot"}) {
    if (inventory->contains(key)) {
      (*inventory)[key] = {{"location", nullptr}, {"type", "none"}};
    }
  }
}

int repairWeaponRanges(Json& inventory) { return RepairRanges(inventory); }
