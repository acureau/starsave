#include <QDir>
#include <QHash>
#include <limits>

#include "inventory.hpp"
#include "test_support.hpp"

namespace test {
Json player() {
  Json item = itemRecord(newDescriptor("testitem", 4));
  auto bags = Json::object();
  for (const auto* name :
       {"mainBag", "materialBag", "objectBag", "reagentBag", "foodBag"})
    bags[name] =
        Json::array({item, nullptr, itemRecord(newDescriptor("apple", 2))});
  return {
      {"uuid", "test-player"},
      {"identity",
       {{"name", "Test Player"},
        {"species", "human"},
        {"gender", "male"},
        {"personalityIdle", "idle.1"},
        {"color", Json::array({1, 2, 3, 255})}}},
      {"modeType", "survival"},
      {"description", "Test description"},
      {"inventory",
       {{"currencies", {{"money", 100}, {"essence", 8}}},
        {"itemBags", bags},
        {"headSlot", nullptr},
        {"headCosmeticSlot", nullptr},
        {"chestSlot", nullptr},
        {"chestCosmeticSlot", nullptr},
        {"legsSlot", nullptr},
        {"legsCosmeticSlot", nullptr},
        {"backSlot", nullptr},
        {"backCosmeticSlot", nullptr},
        {"swapSlot", nullptr},
        {"trashSlot", nullptr},
        {"beamAxe", item},
        {"wireTool", nullptr},
        {"paintTool", nullptr},
        {"inspectionTool", nullptr},
        {"customBar",
         Json::array({Json::array({Json::array(
             {Json{{"type", "mainBag"}, {"location", 0}}, nullptr})})})}}},
      {"statusController",
       {{"resourceValues", {{"health", 50.0}, {"energy", 75.0}}}}},
      {"blueprints",
       {{"knownBlueprints", Json::array()}, {"newBlueprints", Json::array()}}},
      {"quests",
       {{"currentQuest", nullptr},
        {"quests",
         {{"testquest",
           {{"id", "Quest"},
            {"version", 3},
            {"content", {{"state", "Active"}, {"title", "Test quest"}}}}}}}}},
      {"techs",
       {{"availableTechs", Json::array()},
        {"enabledTechs", Json::array()},
        {"equippedTechs", Json::object()}}},
      {"techController", {{"techModules", Json::array()}}},
      {"shipUpgrades",
       {{"shipLevel", 1},
        {"maxFuel", 1000},
        {"crewSize", 2},
        {"capabilities", Json::array({"teleport"})}}},
      {"aiState",
       {{"availableMissions", Json::array()},
        {"completedMissions", Json::array()}}},
      {"unknown",
       {{"min", std::numeric_limits<qint64>::min()},
        {"max", std::numeric_limits<qint64>::max()},
        {"float", 0.125},
        {"zero", -0.0},
        {"bool", true},
        {"unicode", "操作🌟"},
        {"empty", ""},
        {"nil", nullptr}}}};
}
Save fixture() {
  Save save;
  save.entityName = "PlayerEntity";
  save.version = QByteArray::fromHex("010000001f");
  save.data = player();
  return save;
}
// Synthetic saves exercise unusual structures without using personal game data.
QList<QPair<QString, Save>> playerFixtures() {
  QList<QPair<QString, Save>> result;
  auto fresh = fixture();
  fresh.data["uuid"] = "00000000000000000000000000000001";
  fresh.data["identity"]["name"] = "New Explorer";
  fresh.data["modeType"] = "casual";
  auto& freshInventory = fresh.data["inventory"];
  for (auto& bag : freshInventory["itemBags"]) bag = Json::array();
  for (auto& bag : freshInventory["itemBags"]) {
    for (int i = 0; i < 40; ++i) bag.push_back(nullptr);
  }
  freshInventory["currencies"]["money"] = 0;
  freshInventory["beamAxe"] = nullptr;
  freshInventory["customBar"] = Json::array();
  fresh.data["quests"]["quests"] = Json::object();
  result.append({"new-explorer", fresh});

  auto stocked = fixture();
  stocked.data["uuid"] = "00000000000000000000000000000002";
  stocked.data["identity"]["name"] = "Stocked Engineer";
  auto& inventory = stocked.data["inventory"];
  const QHash<QString, QStringList> contents = {
      {"mainBag", {"torch", "bandage", "flashlight"}},
      {"materialBag", {"mud", "wicker", "slopedrustypanel", "logblock"}},
      {"objectBag", {"torch", "woodenchair", "woodencrate1"}},
      {"reagentBag", {"ironore", "copperore", "goldore"}},
      {"foodBag", {"carrot", "rice", "tomato"}}};
  for (auto it = inventory["itemBags"].begin();
       it != inventory["itemBags"].end(); ++it) {
    const auto names = contents.value(QString::fromStdString(it.key()));
    auto& bag = it.value();
    bag = Json::array();
    for (int i = 0; i < 40; ++i) {
      bag.push_back(i % 4 == 1 ? Json()
                               : itemRecord(newDescriptor(
                                     utf8(names.at(i % names.size())), i + 1)));
    }
  }
  const QHash<QString, QString> equipment = {
      {"headSlot", "spacesuithead"},
      {"headCosmeticSlot", "spacesuithead"},
      {"chestSlot", "protectoratechest"},
      {"chestCosmeticSlot", "spacesuitchest"},
      {"legsSlot", "protectoratepants"},
      {"legsCosmeticSlot", "spacesuitlegs"},
      {"backSlot", "spacesuitback"},
      {"backCosmeticSlot", "spacesuitback"},
      {"beamAxe", "beamaxe"},
      {"wireTool", "wiretool"},
      {"paintTool", "painttool"},
      {"inspectionTool", "scanmode"},
      {"swapSlot", "torch"},
      {"trashSlot", "carrot"}};
  for (auto it = equipment.cbegin(); it != equipment.cend(); ++it) {
    inventory[utf8(it.key())] = itemRecord(newDescriptor(utf8(it.value())));
  }
  stocked.data["blueprints"]["knownBlueprints"].push_back(
      newDescriptor("torch"));
  stocked.data["techs"] = {{"availableTechs", Json::array({"dash"})},
                           {"enabledTechs", Json::array({"dash"})},
                           {"equippedTechs", {{"body", "dash"}}}};
  stocked.data["techController"]["techModules"] =
      Json::array({{{"module", "dash"}, {"scriptData", {{"counter", 12}}}}});
  stocked.data["shipUpgrades"]["shipSpeed"] = 1.5;
  stocked.data["shipUpgrades"]["fuelEfficiency"] = 2.0;
  stocked.data["aiState"]["availableMissions"] = Json::array({"mission1"});
  stocked.data["aiState"]["completedMissions"] = Json::array({"mission2"});
  stocked.data["statusController"]["resourceValues"]["food"] = 80.5;
  stocked.data["statusController"]["persistentEffectCategories"] =
      Json::object();
  stocked.data["genericScriptStorage"] = {{"bounty", Json::object()},
                                          {"stealing", Json::object()}};
  stocked.data["deployment"] = {{"scriptStorage", Json::object()}};
  stocked.data["universeMap"] = Json::object();
  stocked.data["codexes"] = {{"protectorate1", true}};
  stocked.data["companions"] = {{"scriptStorage", Json::object()},
                                {"companions", Json::array()}};
  stocked.data["genericProperties"] = {{"mechUnlocked", true}};
  stocked.data["team"] = {{"type", "friendly"}, {"team", 0}};
  stocked.data["log"] = {{"playTime", 12345.25},
                         {"deathCount", 7},
                         {"collections", Json::object()},
                         {"scannedObjects", Json::array({"chair"})},
                         {"introComplete", true}};
  stocked.data["movementController"] = {{"position", Json::array({10.5, 20.0})},
                                        {"velocity", Json::array({0.0, 0.0})},
                                        {"rotation", 0.0}};
  result.append({"stocked-engineer", stocked});

  auto modded = stocked;
  modded.data["uuid"] = "00000000000000000000000000000003";
  modded.data["identity"]["name"] = "星の探検者 🌟";
  modded.data["identity"]["species"] = "customspecies";
  modded.data["identity"]["gender"] = "female";
  modded.data["modeType"] = "custommode";
  auto custom =
      newDescriptor("missing_mod_item", std::numeric_limits<qint64>::max());
  custom["parameters"] = {{"shortdescription", "Custom <item>"},
                          {"inventoryIcon", "/missing.png"},
                          {"arbitrary", Json::array({true, nullptr, 3.5})}};
  modded.data["inventory"]["itemBags"]["mod/bag~1"] =
      Json::array({custom, nullptr, itemRecord(newDescriptor("carrot", 4))});
  modded.data["inventory"]["currencies"]["money"] =
      std::numeric_limits<qint64>::max();
  modded.data["inventory"]["currencies"]["modCurrency"] = 123456789;
  modded.data["genericProperties"]["modState"] = {
      {"nested", {{"key/with~symbols", "value"}}}};
  result.append({"modded-unicode", modded});

  auto sparse = fixture();
  sparse.data["uuid"] = "00000000000000000000000000000004";
  sparse.data["identity"]["name"] = "Sparse Legacy Player";
  sparse.data["inventory"]["itemBags"] = {
      {"mainBag", Json::array({newDescriptor("torch"), nullptr})},
      {"tinyBag", Json::array()}};
  for (const auto* key : {"blueprints", "techs", "techController", "quests",
                          "shipUpgrades", "aiState"})
    sparse.data.erase(key);
  sparse.data["statusController"]["resourceValues"] = {{"health", 0.0},
                                                       {"energy", 999999.0}};
  result.append({"sparse-legacy", sparse});
  auto oversized = stocked;
  oversized.data["uuid"] = "00000000000000000000000000000005";
  oversized.data["identity"]["name"] = "Large Inventory";
  oversized.data["identity"]["species"] = "glitch";
  oversized.data["modeType"] = "hardcore";
  auto& largeBag = oversized.data["inventory"]["itemBags"]["expandedBag"];
  largeBag = Json::array();
  for (int i = 0; i < 157; ++i) {
    largeBag.push_back(
        i % 2 ? Json() : itemRecord(newDescriptor("ironore", 10000000 + i)));
  }
  auto customWeapon = newDescriptor("commonbroadsword");
  customWeapon["parameters"] = {
      {"seed", 123456789},
      {"level", 6.0},
      {"animationPartVariants", {{"blade", 1}, {"handle", 1}}},
      {"shortdescription", "Custom Broadsword"}};
  customWeapon["parameters"]["swooshOffsetRegions"] =
      Json::array({Json::array({8, 6, 4, 2})});
  largeBag[0] = itemRecord(customWeapon);
  oversized.data["statusController"]["resourceValues"]["health"] = 240.75;
  result.append({"expanded-inventory", oversized});
  return result;
}
void writeFixtures(const QString& directory) {
  require(QDir().mkpath(directory), "fixture directory unavailable");
  for (const auto& entry : playerFixtures()) {
    entry.second.store(directory + "/" + entry.first + ".player", false);
  }
}
}  // namespace test
