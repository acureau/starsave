#include <QtWidgets>

#include "inventory.hpp"
#include "ui/dialogs.hpp"
#include "ui/widgets.hpp"

namespace ui {
bool editItem(QWidget* parent, const Assets& assets, Json& result, bool raw,
              bool importing) {
  auto item = result;
  auto importItem = [&](QWidget* parent) -> bool {
    auto filename = QFileDialog::getOpenFileName(
        parent, "Import Item File", {}, "JSON (*.json);;All files (*)");
    if (filename.isEmpty()) return false;
    try {
      auto candidate = descriptor(readJson(readFile(filename)));
      if (!validItem(candidate))
        throw std::runtime_error("Invalid item descriptor");
      item = candidate.is_null() ? newDescriptor("") : candidate;
      return true;
    } catch (const std::exception& e) {
      errorDialog(parent, e.what());
      return false;
    }
  };
  if (importing && !importItem(parent)) return false;
  if (raw) {
    if (!editJson(parent, "Edit Item JSON", item, validItem)) return false;
    result = std::move(item);
    return true;
  }
  QDialog dialog(parent);
  dialog.setWindowTitle("Edit Item");
  dialog.resize(660, 520);
  auto* layout = new QVBoxLayout(&dialog);
  auto* summary = new QHBoxLayout;
  auto* icon = new QLabel;
  icon->setFixedSize(70, 70);
  auto* info = new QLabel;
  info->setTextFormat(Qt::PlainText);
  info->setWordWrap(true);
  summary->addWidget(icon);
  summary->addWidget(info, 1);
  layout->addLayout(summary);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* nameRow = new QHBoxLayout;
  auto* itemType = new QLineEdit;
  itemType->setObjectName("itemType");
  nameRow->addWidget(itemType, 1);
  auto* countRow = new QHBoxLayout;
  auto* count = new QLineEdit;
  count->setObjectName("itemCount");
  count->setValidator(new QRegularExpressionValidator(
      QRegularExpression("[0-9]{1,19}"), count));
  countRow->addWidget(count);
  auto* params = new QTableWidget(0, 2);
  params->setHorizontalHeaderLabels({"Parameter", "Value"});
  params->horizontalHeader()->setStretchLastSection(true);
  params->setSelectionBehavior(QAbstractItemView::SelectRows);
  params->setSelectionMode(QAbstractItemView::SingleSelection);
  params->setEditTriggers(QAbstractItemView::NoEditTriggers);
  auto saveFields = [&] {
    item["name"] = utf8(itemType->text());
    bool ok = false;
    auto n = count->text().toLongLong(&ok);
    if (ok && n > 0)
      item["count"] = n;
    else
      item["count"] = 0;
  };
  auto populateParams = [&] {
    if (!item.contains("parameters") || !item["parameters"].is_object())
      item["parameters"] = Json::object();
    params->setRowCount(int(item["parameters"].size()));
    int row = 0;
    for (auto it = item["parameters"].begin(); it != item["parameters"].end();
         ++it) {
      params->setItem(row, 0,
                      new QTableWidgetItem(QString::fromStdString(it.key())));
      params->setItem(row, 1, new QTableWidgetItem(str(it.value())));
      ++row;
    }
    icon->setPixmap(assets.icon(item).pixmap(64, 64));
    const auto found = assets.items.constFind(itemName(item));
    const auto description = found != assets.items.cend()
                                 ? field(found->data, "description")
                                 : QString();
    info->setText(displayName(assets, item) + "\n" + description);
  };
  auto populate = [&] {
    itemType->setText(itemName(item));
    count->setText(str(item.value("count", Json(1))));
    populateParams();
  };
  button("Browse…", nameRow, [&] {
    auto chosen = chooseAsset(&dialog, assets.items, assets, "Item Browser");
    if (chosen.isEmpty()) return;
    item = assets.createItem(chosen);
    populate();
  });
  form->addRow("Item type", nameRow);
  button("Max", countRow, [&] {
    saveFields();
    const auto found = assets.items.constFind(itemName(item));
    auto max = Get(item, "/parameters/maxStack");
    if (!max.is_number_integer()) {
      max = found != assets.items.cend() && found->data.is_object()
                ? found->data.value("maxStack", Json(1000))
                : Json(1000);
    }
    count->setText(str(max));
  });
  form->addRow("Count", countRow);
  layout->addWidget(params, 1);
  auto* controls = new QHBoxLayout;
  layout->addLayout(controls);
  auto editParameter = [&](bool add, bool raw = false) {
    saveFields();
    QString key;
    if (add) {
      bool ok = false;
      key = QInputDialog::getText(&dialog, "New Parameter", "Name",
                                  QLineEdit::Normal, {}, &ok);
      if (!ok || key.isEmpty()) return;
    } else if (params->currentRow() >= 0)
      key = params->item(params->currentRow(), 0)->text();
    else
      return;
    auto value = item["parameters"].value(utf8(key), Json());
    if (!raw &&
        QStringList{"inventoryIcon", "image", "largeImage"}.contains(key)) {
      auto path = chooseImage(&dialog, assets, str(value));
      if (!path.isEmpty()) {
        item["parameters"][utf8(key)] = utf8(path);
        populateParams();
      }
    } else if (editJson(&dialog, "Edit Parameter — " + key, value)) {
      item["parameters"][utf8(key)] = value;
      populateParams();
    }
  };
  auto removeParameter = [&] {
    const int row = params->currentRow();
    if (row < 0) {
      return;
    }
    saveFields();
    item["parameters"].erase(utf8(params->item(row, 0)->text()));
    populateParams();
  };
  button("Add", controls, [&] { editParameter(true); });
  button("Edit", controls, [&] { editParameter(false); });
  button("Remove", controls, removeParameter);
  button("Raw JSON", controls, [&] {
    saveFields();
    if (editJson(&dialog, "Item JSON", item, validItem)) {
      if (item.is_null()) item = newDescriptor("");
      populate();
    }
  });
  button("Generate", controls, [&] {
    saveFields();
    auto generated = assets.createItem(itemName(item));
    if (generated["parameters"].empty()) return;
    item["parameters"] = generated["parameters"];
    populateParams();
  });
  button("Load defaults", controls, [&] {
    saveFields();
    const auto found = assets.items.constFind(itemName(item));
    if (found != assets.items.cend() && found->data.is_object()) {
      item["parameters"] = found->data;
      populateParams();
    }
  });
  QObject::connect(params, &QTableWidget::cellDoubleClicked, &dialog,
                   [&](int, int) { editParameter(false); });
  params->setContextMenuPolicy(Qt::CustomContextMenu);
  QObject::connect(params, &QTableWidget::customContextMenuRequested, &dialog,
                   [&](QPoint point) {
                     if (auto* item = params->itemAt(point))
                       params->setCurrentItem(item);
                     ContextMenu menu(params);
                     menu.addCommand("Edit…", [&] { editParameter(false); });
                     menu.addCommand("Edit Raw JSON…",
                                     [&] { editParameter(false, true); });
                     menu.addCommand("Remove", removeParameter);
                     menu.addCommand("Remove All", [&] {
                       saveFields();
                       item["parameters"] = Json::object();
                       populateParams();
                     });
                     menu.run(params->viewport()->mapToGlobal(point));
                   });
  auto* files = new QHBoxLayout;
  layout->addLayout(files);
  button("Import", files, [&] {
    if (importItem(&dialog)) populate();
  });
  button("Export", files, [&] {
    saveFields();
    auto file = QFileDialog::getSaveFileName(
        &dialog, "Export Item", itemName(item) + ".json", "JSON (*.json)");
    if (!file.isEmpty()) try {
        writeFile(file, writeJson(item));
      } catch (const std::exception& e) {
        errorDialog(&dialog, e.what());
      }
  });
  button("Trash", files, [&] {
    if (QMessageBox::question(&dialog, "Trash item", "Remove this item?") ==
        QMessageBox::Yes) {
      item = nullptr;
      dialog.accept();
    }
  });
  auto* box =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addWidget(box);
  QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  QObject::connect(box, &QDialogButtonBox::accepted, &dialog, [&] {
    saveFields();
    if (itemType->text().isEmpty() || !validItem(item)) {
      errorDialog(&dialog,
                  "Enter an item name and a positive whole-number count, or "
                  "use Trash to clear the slot.");
      return;
    }
    dialog.accept();
  });
  QObject::connect(itemType, &QLineEdit::editingFinished, &dialog, [&] {
    saveFields();
    populateParams();
  });
  populate();
  if (!dialog.exec()) return false;
  if (!item.is_null()) saveFields();
  if (validItem(item)) {
    result = std::move(item);
    return true;
  }
  errorDialog(parent, "Invalid item name, count or parameters.");
  return false;
}
}  // namespace ui
