#include <QMessageBox>

#include "editor.hpp"
#include "inventory.hpp"
#include "ui/dialogs.hpp"
#include "ui/inventory_panel.hpp"

void Editor::moveSlot(const QString& from, const QString& to) {
  if (!loaded || from == to || from.isEmpty() || to.isEmpty()) return;
  try {
    if (!inventory->containsSlot(from) || !inventory->containsSlot(to) ||
        !Find(save.data, from))
      return;
    if (!Find(save.data, to)) save.data[Pointer(utf8(to))] = nullptr;
    swapInventorySlots(save.data, from, to);
    changed();
    inventory->refreshSlots();
  } catch (const std::exception& e) {
    error(e.what());
  }
}
void Editor::sortBag(const QString& bag, int type) {
  try {
    sortInventoryBag(save.data, bag, type, [this](const Json& item) {
      const auto found = assets.items.constFind(itemName(item));
      return found != assets.items.cend() ? found->category : QString();
    });
    changed();
    inventory->refreshSlots();
  } catch (const std::exception& e) {
    error(e.what());
  }
}
void Editor::clearBar() {
  if (!loaded) return;
  clearHeldItems(save.data);
  changed();
}
void Editor::editSlot(const QString& path, bool raw, bool importing) {
  if (!loaded || path.isEmpty()) return;
  const auto original = Get(save.data, path);
  auto item = descriptor(original);
  if (!item.is_object()) item = newDescriptor("");
  if (!ui::editItem(this, assets, item, raw, importing)) return;
  if (item.is_null() || itemName(item).isEmpty()) {
    removeInventorySlot(save.data, path);
  } else {
    auto record = original.is_object() && original.contains("content")
                      ? original
                      : itemRecord(item);
    if (item.contains("content"))
      record = item;
    else
      record["content"] = item;
    save.data[Pointer(utf8(path))] = record;
  }
  changed();
  inventory->refreshSlots();
}

void Editor::trashSlot(const QString& path) {
  if (!loaded || path.isEmpty()) return;
  removeInventorySlot(save.data, path);
  changed();
  inventory->refreshSlots();
}
void Editor::repair() {
  if (!loaded) return;
  auto copy = save.data;
  auto count = repairWeaponRanges(copy["inventory"]);
  if (!count) {
    QMessageBox::information(this, "Weapon repair",
                             "No invalid swoosh offset ranges found.");
    return;
  }
  if (QMessageBox::question(
          this, "Weapon repair",
          QString("Repair %1 reversed weapon ranges?").arg(count)) ==
      QMessageBox::Yes) {
    save.data = std::move(copy);
    changed();
    refresh();
  }
}
