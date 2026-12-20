#include <iostream>
#include <limits>

#include "inventory.hpp"
#include "test_support.hpp"

namespace test {
void inventoryTests() {
  auto data = player();
  auto& inventory = data["inventory"];
  swapInventorySlots(data, "/inventory/itemBags/mainBag/0",
                     "/inventory/itemBags/objectBag/1");
  require(inventory["itemBags"]["mainBag"][0].is_null(),
          "slot swap did not clear original");
  require(itemName(inventory["itemBags"]["objectBag"][1]) == "testitem",
          "slot swap did not move item");
  auto& link = inventory["customBar"][0][0][0];
  require(link["type"] == "objectBag" && link["location"] == 1,
          "action bar link lost on swap");
  auto category = [](const Json& item) {
    return itemName(item) == "apple" ? QString("food") : QString("material");
  };
  sortInventoryBag(data, "objectBag", 0, category);
  require(itemName(inventory["itemBags"]["objectBag"][0]) == "apple",
          "sort by name failed");
  require(link["location"] == 2, "action bar link lost on sort");
  sortInventoryBag(data, "objectBag", 2, category);
  require(itemName(inventory["itemBags"]["objectBag"][0]) == "testitem",
          "sort by count failed");
  require(link["location"] == 1, "action bar link lost on count sort");
  removeInventorySlot(data, "/inventory/itemBags/objectBag/1");
  require(link.is_null(), "removed slot left dangling action bar reference");
  auto& held = data["inventory"];
  held["primaryHeldSlot"] = Json{{"location", 0}, {"type", "mainBag"}};
  held["altHeldSlot"] = 5;
  clearHeldItems(data);
  require(inventory["customBar"][0][0][1].is_null(), "clear held items failed");
  require(inventory["primaryHeldSlot"]["type"] == "none" &&
              inventory["primaryHeldSlot"]["location"].is_null() &&
              inventory["altHeldSlot"]["type"] == "none" &&
              inventory["altHeldSlot"]["location"].is_null(),
          "held slots were not cleared");
  auto categorySort = player();
  auto& categoryBag = categorySort["inventory"]["itemBags"]["objectBag"];
  sortInventoryBag(categorySort, "objectBag", 1, [](const Json& item) {
    return itemName(item) == "apple" ? QString("zeta") : QString("alpha");
  });
  require(itemName(categoryBag[0]) == "testitem" &&
              itemName(categoryBag[1]) == "apple" && categoryBag[2].is_null(),
          "sort by category failed");
  auto countSort = player();
  countSort["inventory"]["itemBags"]["mainBag"][0]["content"]["count"] = "many";
  auto& countBag = countSort["inventory"]["itemBags"]["mainBag"];
  sortInventoryBag(countSort, "mainBag", 2, category);
  require(itemName(countBag[0]) == "apple" &&
              itemName(countBag[1]) == "testitem" && countBag[2].is_null(),
          "count sort did not handle non-numeric counts");
  auto escaped = player();
  escaped["inventory"]["itemBags"]["my/bag"] =
      Json::array({itemRecord(newDescriptor("testitem", 1)),
                   itemRecord(newDescriptor("apple", 1))});
  escaped["inventory"]["customBar"] = Json::array({Json::array(
      {Json::array({Json{{"type", "my/bag"}, {"location", 0}}, nullptr})})});
  sortInventoryBag(escaped, "my/bag", 0, category);
  auto& escapedLink = escaped["inventory"]["customBar"][0][0][0];
  require(itemName(escaped["inventory"]["itemBags"]["my/bag"][0]) == "apple" &&
              escapedLink["type"] == "my/bag" && escapedLink["location"] == 1,
          "escaped bag name sort failed");
  auto unchanged = player();
  const auto before = unchanged;
  sortInventoryBag(unchanged, "missingBag", 0, category);
  swapInventorySlots(unchanged, "/inventory/itemBags/mainBag/0",
                     "/inventory/itemBags/mainBag/0");
  swapInventorySlots(unchanged, "/inventory/itemBags/missing/0",
                     "/inventory/itemBags/mainBag/0");
  removeInventorySlot(unchanged, "/inventory/itemBags/missing/0");
  require(unchanged == before, "invalid slot operations changed data");
  unchanged["inventory"]["itemBags"]["invalid"] = 5;
  sortInventoryBag(unchanged, "invalid", 0, category);
  require(unchanged["inventory"]["itemBags"]["invalid"] == 5,
          "non-array bag was modified");
  Json empty = Json::object();
  sortInventoryBag(empty, "mainBag", 0, category);
  swapInventorySlots(empty, "/inventory/itemBags/mainBag/0",
                     "/inventory/itemBags/mainBag/1");
  removeInventorySlot(empty, "/inventory/itemBags/mainBag/0");
  clearHeldItems(empty);
  require(empty.empty(), "operations on empty player mutated data");
  Json nonObject = Json::array({1});
  sortInventoryBag(nonObject, "mainBag", 0, category);
  swapInventorySlots(nonObject, "/inventory/itemBags/mainBag/0",
                     "/inventory/itemBags/mainBag/1");
  removeInventorySlot(nonObject, "/inventory/itemBags/mainBag/0");
  clearHeldItems(nonObject);
  require(nonObject == Json::array({1}),
          "operations on non-object player mutated data");
  const auto wrapped = itemRecord(newDescriptor("wrapped", 2));
  require(descriptor(wrapped)["name"] == "wrapped" &&
              itemRecord(wrapped) == wrapped &&
              itemName(wrapped) == "wrapped" && itemRecord(nullptr).is_null() &&
              itemName(Json::object()).isEmpty(),
          "item record helpers failed");
  Json broken = {
      {"swooshOffsetRegions", Json::array({Json::array({8, 6, 4, 2}),
                                           Json::array({0.75, 0.0, 4.25, 5.0}),
                                           Json::array({1, 2, 3})})},
      {"unrelatedRange", Json::array({9, 1, 3, 2})},
      {"weapon", Json{{"swooshOffsetRegions",
                       Json::array({Json::array({5, 4, 3, 2})})}}}};
  require(repairWeaponRanges(broken) == 4, "weapon repair count incorrect");
  require(broken["swooshOffsetRegions"][0] == Json::array({4, 2, 8, 6}),
          "weapon rectangle not repaired");
  require(
      broken["swooshOffsetRegions"][1] == Json::array({0.75, 0.0, 4.25, 5.0}),
      "valid weapon rectangle was changed");
  require(broken["swooshOffsetRegions"][2] == Json::array({1, 2, 3}),
          "invalid weapon rectangle was changed");
  require(
      broken["weapon"]["swooshOffsetRegions"][0] == Json::array({3, 2, 5, 4}),
      "nested weapon rectangle not repaired");
  require(broken["unrelatedRange"] == Json::array({9, 1, 3, 2}),
          "weapon repair changed unrelated range");
  require(repairWeaponRanges(broken) == 0, "weapon repair is not idempotent");
  std::cout << "PASS slot movement, inventory sorting, hotbar references, "
               "trash and weapon range repair\n";
}
}  // namespace test
