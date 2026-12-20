#pragma once
#include <functional>

#include "json_utils.hpp"

Json descriptor(const Json& item);
Json itemRecord(const Json& item, int version = 8);
Json newDescriptor(const std::string& name, qint64 count = 1);
QString itemName(const Json& record);
bool validItem(const Json& item);
void swapInventorySlots(Json& player, const QString& from, const QString& to);
void removeInventorySlot(Json& player, const QString& path);
void sortInventoryBag(Json& player, const QString& bag, int type,
                      const std::function<QString(const Json&)>& category);
void clearHeldItems(Json& player);
int repairWeaponRanges(Json& inventory);
