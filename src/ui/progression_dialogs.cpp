#include <QtWidgets>
#include <algorithm>

#include "inventory.hpp"
#include "ui/dialogs.hpp"

namespace ui {
bool editBlueprints(QWidget* parent, const Assets& assets, Json& player) {
  auto data = Get(player, "/blueprints");
  if (data.is_null()) data = Json::object();
  const auto initialData = data;
  if (!data.contains("newBlueprints")) data["newBlueprints"] = Json::array();
  auto& known = data["knownBlueprints"];
  if (!known.is_array()) known = Json::array();
  QDialog dialog(parent);
  dialog.setWindowTitle("Blueprint Library");
  dialog.resize(800, 520);
  auto* layout = new QVBoxLayout(&dialog);
  auto* filter = new QLineEdit;
  filter->setPlaceholderText("Filter blueprints");
  layout->addWidget(filter);
  auto* category = new QComboBox;
  category->addItem("<all>");
  QSet<QString> cats;
  for (const auto& entry : assets.recipes) cats.insert(entry.category);
  auto names = cats.values();
  names.sort();
  category->addItems(names);
  layout->addWidget(category);
  auto* body = new QHBoxLayout;
  layout->addLayout(body, 1);
  auto* left = new QVBoxLayout;
  left->addWidget(new QLabel("Available blueprints"));
  auto* available = new QListWidget;
  left->addWidget(available);
  body->addLayout(left, 1);
  auto* middle = new QVBoxLayout;
  body->addLayout(middle);
  auto* right = new QVBoxLayout;
  right->addWidget(new QLabel("Known blueprints"));
  auto* learned = new QListWidget;
  right->addWidget(learned);
  body->addLayout(right, 1);
  auto* info = new QPlainTextEdit;
  info->setReadOnly(true);
  info->setMaximumHeight(130);
  layout->addWidget(info);
  auto populate = [&] {
    auto knownNames = jsonNames(known);
    knownNames.sort();
    QSet<QString> knownSet;
    for (const auto& name : knownNames) {
      knownSet.insert(name);
    }
    learned->clear();
    learned->addItems(knownNames);
    available->clear();
    auto all = assets.recipes.keys();
    all.sort();
    for (const auto& name : all) {
      const auto entry = assets.recipes.constFind(name);
      if (!knownSet.contains(name) && entry != assets.recipes.cend() &&
          name.contains(filter->text(), Qt::CaseInsensitive) &&
          (category->currentIndex() == 0 ||
           entry->category == category->currentText())) {
        available->addItem(name);
      }
    }
  };
  auto add = [&] {
    if (auto* selected = available->currentItem()) {
      known.push_back(newDescriptor(utf8(selected->text())));
      populate();
    }
  };
  auto remove = [&] {
    if (auto* selected = learned->currentItem()) {
      const auto selectedName = selected->text();
      std::erase_if(known.get_ref<Json::array_t&>(), [&](const Json& entry) {
        return (entry.is_string() ? str(entry) : itemName(entry)) ==
               selectedName;
      });
      populate();
    }
  };
  button("Add →", middle, add);
  button("← Remove", middle, remove);
  button("Learn all", middle, [&] {
    QSet<QString> existing;
    for (const auto& name : jsonNames(known)) {
      existing.insert(name);
    }
    auto names = assets.recipes.keys();
    names.sort();
    for (const auto& name : names) {
      if (!existing.contains(name)) {
        known.push_back(newDescriptor(utf8(name)));
      }
    }
    populate();
  });
  button("Clear new", middle, [&] { data["newBlueprints"] = Json::array(); });
  QObject::connect(filter, &QLineEdit::textChanged, &dialog, populate);
  QObject::connect(category, &QComboBox::currentTextChanged, &dialog, populate);
  QObject::connect(available, &QListWidget::itemDoubleClicked, &dialog,
                   [&] { add(); });
  QObject::connect(learned, &QListWidget::itemDoubleClicked, &dialog,
                   [&] { remove(); });
  auto showInfo = [&](QListWidgetItem* selected) {
    if (!selected) {
      return;
    }
    const auto entry = assets.recipes.constFind(selected->text());
    info->setPlainText(entry != assets.recipes.cend()
                           ? QString::fromUtf8(writeJson(entry->data))
                           : QString());
  };
  QObject::connect(available, &QListWidget::currentItemChanged, &dialog,
                   showInfo);
  QObject::connect(learned, &QListWidget::currentItemChanged, &dialog,
                   showInfo);
  buttons(dialog, layout);
  populate();
  if (dialog.exec() && data != initialData) {
    player["blueprints"] = data;
    return true;
  }
  return false;
}
bool editTechs(QWidget* parent, const Assets& assets, Json& player) {
  auto data = Get(player, "/techs");
  if (data.is_null()) data = Json::object();
  const auto initialData = data;
  for (const auto& key : {"availableTechs", "enabledTechs"})
    if (!data.contains(key) || !data[key].is_array()) data[key] = Json::array();
  if (!data.contains("equippedTechs") || !data["equippedTechs"].is_object())
    data["equippedTechs"] = Json::object();
  const auto originalEquipment = data["equippedTechs"];
  QDialog dialog(parent);
  dialog.setWindowTitle("Manage Techs");
  dialog.resize(760, 500);
  auto* layout = new QVBoxLayout(&dialog);
  auto* row = new QHBoxLayout;
  layout->addLayout(row, 1);
  auto* left = new QVBoxLayout;
  left->addWidget(new QLabel("Available techs"));
  auto* available = new QListWidget;
  left->addWidget(available);
  row->addLayout(left, 1);
  auto* middle = new QVBoxLayout;
  row->addLayout(middle);
  auto* right = new QVBoxLayout;
  right->addWidget(new QLabel("Known techs"));
  auto* known = new QListWidget;
  right->addWidget(known);
  row->addLayout(right, 1);
  auto* info = new QLabel;
  info->setTextFormat(Qt::PlainText);
  info->setWordWrap(true);
  layout->addWidget(info);
  QString selected;
  QHash<QString, QComboBox*> equippedControls;
  auto populate = [&] {
    for (auto it = equippedControls.cbegin(); it != equippedControls.cend();
         ++it) {
      QSignalBlocker block(it.value());
      it.value()->setCurrentText(
          field(data["equippedTechs"], utf8(it.key()).c_str()));
    }
    auto visible = jsonNames(data["availableTechs"]);
    QSet<QString> visibleSet;
    for (const auto& name : visible) {
      visibleSet.insert(name);
    }
    QSet<QString> enabled;
    for (const auto& name : jsonNames(data["enabledTechs"])) {
      enabled.insert(name);
    }
    available->clear();
    known->clear();
    auto names = assets.techs.keys();
    names.sort();
    for (const auto& name : names) {
      if (!visibleSet.contains(name)) {
        available->addItem(name);
      }
    }
    visible.sort();
    for (const auto& name : visible) {
      auto* item = new QListWidgetItem(name, known);
      if (enabled.contains(name)) {
        item->setText(name + " (enabled)");
        item->setData(Qt::UserRole, name);
      }
    }
  };
  auto hasName = [](const Json& array, const QString& name) {
    return array.is_array() &&
           std::any_of(array.begin(), array.end(), [&](const Json& entry) {
             return (entry.is_string() ? str(entry) : itemName(entry)) == name;
           });
  };
  auto append = [&](const char* key, const QString& name) {
    if (!name.isEmpty() && !hasName(data[key], name)) {
      data[key].push_back(utf8(name));
    }
  };
  auto remove = [&](const char* key, const QString& name) {
    std::erase_if(data[key].get_ref<Json::array_t&>(), [&](const auto& j) {
      return (j.is_string() ? str(j) : itemName(j)) == name;
    });
  };
  auto unequip = [&](const QString& name) {
    auto& equipment = data["equippedTechs"];
    for (auto it = equipment.begin(); it != equipment.end();) {
      if (str(it.value()) == name)
        it = equipment.erase(it);
      else
        ++it;
    }
  };
  button("Add →", middle, [&] {
    append("availableTechs", selected);
    populate();
  });
  button("← Remove", middle, [&] {
    remove("availableTechs", selected);
    remove("enabledTechs", selected);
    unequip(selected);
    populate();
  });
  button("Toggle enabled", middle, [&] {
    if (hasName(data["enabledTechs"], selected)) {
      remove("enabledTechs", selected);
      unequip(selected);
    } else {
      append("availableTechs", selected);
      append("enabledTechs", selected);
    }
    populate();
  });
  button("Unlock all", middle, [&] {
    auto names = assets.techs.keys();
    names.sort();
    for (const auto& name : names) {
      append("availableTechs", name);
      append("enabledTechs", name);
    }
    populate();
  });
  auto* form = new QFormLayout;
  layout->addLayout(form);
  for (const auto& slot : QStringList{"head", "body", "legs"}) {
    auto* combo = new QComboBox;
    combo->setObjectName(slot);
    combo->addItem("");
    auto names = assets.techs.keys();
    names.sort();
    for (const auto& name : names) {
      const auto entry = assets.techs.constFind(name);
      if (entry != assets.techs.cend() && entry->category == slot) {
        combo->addItem(name);
      }
    }
    auto current = field(data["equippedTechs"], utf8(slot).c_str());
    if (combo->findText(current) < 0) combo->addItem(current);
    combo->setCurrentText(current);
    form->addRow(slot, combo);
    equippedControls.insert(slot, combo);
    QObject::connect(combo, &QComboBox::currentTextChanged, &dialog,
                     [&, slot](const QString& v) {
                       if (v.isEmpty())
                         data["equippedTechs"].erase(utf8(slot));
                       else {
                         data["equippedTechs"][utf8(slot)] = utf8(v);
                         append("availableTechs", v);
                         append("enabledTechs", v);
                       }
                       populate();
                     });
  }
  auto select = [&](QListWidgetItem* entry) {
    if (!entry) {
      return;
    }
    selected = entry->data(Qt::UserRole).isValid()
                   ? entry->data(Qt::UserRole).toString()
                   : entry->text();
    const auto found = assets.techs.constFind(selected);
    const auto description = found != assets.techs.cend()
                                 ? field(found->data, "description")
                                 : QString();
    info->setText(selected + " — " + description);
  };
  QObject::connect(available, &QListWidget::currentItemChanged, &dialog,
                   select);
  QObject::connect(known, &QListWidget::currentItemChanged, &dialog, select);
  QObject::connect(available, &QListWidget::itemDoubleClicked, &dialog, [&] {
    append("availableTechs", selected);
    populate();
  });
  buttons(dialog, layout);
  populate();
  if (dialog.exec() && data != initialData) {
    if (originalEquipment != data["equippedTechs"]) {
      // The current game keeps both the PlayerTech map and the controller's
      // loaded modules. Keep any existing per-module script state.
      const auto previous = Get(player, "/techController/techModules");
      Json modules = Json::array();
      for (const auto& equipped : data["equippedTechs"]) {
        if (!equipped.is_string() || equipped.get<std::string>().empty())
          continue;
        Json module = {{"module", equipped}, {"scriptData", Json::object()}};
        if (previous.is_array())
          for (const auto& old : previous) {
            if (old.is_object() && old.contains("module") &&
                old["module"] == equipped) {
              module = old;
              break;
            }
          }
        modules.push_back(std::move(module));
      }
      player["techController"]["techModules"] = std::move(modules);
    }
    player["techs"] = data;
    return true;
  }
  return false;
}
}  // namespace ui
