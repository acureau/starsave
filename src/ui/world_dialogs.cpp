#include <QtWidgets>

#include "inventory.hpp"
#include "ui/dialogs.hpp"

namespace ui {
bool editQuests(QWidget* parent, Json& player) {
  auto data = Get(player, "/quests");
  if (data.is_null()) data = Json::object();
  const auto initialData = data;
  if (!data.contains("quests") || !data["quests"].is_object()) {
    data["quests"] = Json::object();
  }
  if (!data.contains("currentQuest")) data["currentQuest"] = nullptr;
  auto& records = data["quests"];
  QDialog dialog(parent);
  dialog.setWindowTitle("Manage Quests");
  dialog.resize(750, 480);
  auto* layout = new QVBoxLayout(&dialog);
  auto* filter = new QComboBox;
  layout->addWidget(filter);
  auto* row = new QHBoxLayout;
  layout->addLayout(row, 1);
  auto* list = new QListWidget;
  row->addWidget(list, 1);
  auto* info = new QPlainTextEdit;
  info->setReadOnly(true);
  row->addWidget(info, 2);
  auto state = [](const Json& record) {
    auto content = descriptor(record);
    auto status = field(content, "state");
    return status.isEmpty() ? field(content, "status") : status;
  };
  QSet<QString> states;
  for (const auto& record : records) states.insert(state(record));
  filter->addItem("<all>");
  auto values = states.values();
  values.sort();
  filter->addItems(values);
  auto populate = [&] {
    list->clear();
    for (auto it = records.begin(); it != records.end(); ++it)
      if (filter->currentIndex() == 0 ||
          state(it.value()) == filter->currentText())
        list->addItem(QString::fromStdString(it.key()));
    if (list->count()) list->setCurrentRow(0);
  };
  auto selection = [&] {
    return list->currentItem() ? list->currentItem()->text() : QString();
  };
  auto show = [&] {
    auto key = selection();
    info->setPlainText(key.isEmpty()
                           ? QString()
                           : QString::fromUtf8(writeJson(records[utf8(key)])));
  };
  QObject::connect(filter, &QComboBox::currentTextChanged, &dialog, populate);
  QObject::connect(list, &QListWidget::currentItemChanged, &dialog, show);
  auto* controls = new QHBoxLayout;
  layout->addLayout(controls);
  button("Edit", controls, [&] {
    auto key = selection();
    if (key.isEmpty()) return;
    auto value = records[utf8(key)];
    if (editJson(&dialog, "Quest " + key, value,
                 [](const Json& j) { return j.is_object(); })) {
      records[utf8(key)] = value;
      show();
    }
  });
  button("Trash", controls, [&] {
    auto key = selection();
    if (!key.isEmpty() &&
        QMessageBox::question(&dialog, "Trash Quest", "Remove " + key + "?") ==
            QMessageBox::Yes) {
      records.erase(utf8(key));
      if (field(data, "currentQuest") == key) data["currentQuest"] = nullptr;
      populate();
    }
  });
  buttons(dialog, layout);
  populate();
  if (dialog.exec() && data != initialData) {
    player["quests"] = data;
    return true;
  }
  return false;
}
bool editShip(QWidget* parent, Json& player) {
  auto upgrades = Get(player, "/shipUpgrades"), ai = Get(player, "/aiState");
  if (upgrades.is_null()) upgrades = Json::object();
  if (ai.is_null()) ai = Json::object();
  const auto initialUpgrades = upgrades;
  const auto initialAi = ai;
  QDialog dialog(parent);
  dialog.setWindowTitle("Manage Ship and AI");
  dialog.resize(540, 410);
  auto* layout = new QVBoxLayout(&dialog);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto numeric = [&](Json& data, const char* key, const QString& label) {
    if (!data.contains(key)) return;
    auto* input = new QLineEdit(str(data[key]));
    input->setObjectName(key);
    form->addRow(label, input);
    QObject::connect(input, &QLineEdit::editingFinished, &dialog,
                     [&, key, input] {
                       try {
                         auto val = readJson(input->text().toUtf8());
                         if (val.is_number())
                           data[key] = val;
                         else
                           throw std::runtime_error("Expected a number");
                       } catch (...) {
                         input->setText(str(data[key]));
                       }
                     });
  };
  numeric(upgrades, "shipLevel", "Upgrade level");
  numeric(upgrades, "maxFuel", "Max fuel");
  numeric(upgrades, "crewSize", "Crew size");
  numeric(upgrades, "shipSpeed", "Ship speed");
  numeric(upgrades, "fuelEfficiency", "Fuel efficiency");
  numeric(ai, "commandLevel", "Command level");
  auto list = [&](Json& data, const char* key, const QString& label) {
    if (!data.contains(key)) return;
    auto* row = new QHBoxLayout;
    auto* summary = new QLabel(jsonNames(data[key]).join(", "));
    summary->setWordWrap(true);
    row->addWidget(summary, 1);
    button("Edit…", row, [&, key, summary] {
      auto value = data[key];
      if (editList(&dialog, QString::fromUtf8(key), value)) {
        data[key] = value;
        summary->setText(jsonNames(value).join(", "));
      }
    });
    form->addRow(label, row);
  };
  list(upgrades, "capabilities", "Capabilities");
  list(ai, "availableMissions", "Available missions");
  list(ai, "completedMissions", "Completed missions");
  list(ai, "enabledCommands", "Enabled commands");
  button("Raw ship JSON", layout, [&] {
    editJson(&dialog, "Ship Upgrades", upgrades,
             [](const Json& j) { return j.is_object(); });
  });
  button("Raw AI JSON", layout, [&] {
    editJson(&dialog, "AI State", ai,
             [](const Json& j) { return j.is_object(); });
  });
  buttons(dialog, layout);
  if (dialog.exec() && (upgrades != initialUpgrades || ai != initialAi)) {
    if (upgrades != initialUpgrades) player["shipUpgrades"] = upgrades;
    if (ai != initialAi) player["aiState"] = ai;
    return true;
  }
  return false;
}
}  // namespace ui
