#include "ui/dialogs.hpp"

#include <QtWidgets>

#include "inventory.hpp"

namespace ui {
QString displayName(const Assets& assets, const Json& item) {
  auto name = itemName(item);
  auto content = descriptor(item);
  auto desc = content.is_object()
                  ? field(content.value("parameters", Json::object()),
                          "shortdescription")
                  : QString();
  if (desc.isEmpty()) {
    const auto found = assets.items.constFind(name);
    if (found != assets.items.cend()) {
      desc = found->description;
    }
  }
  return desc.isEmpty() ? name : desc + " (" + name + ")";
}
void errorDialog(QWidget* parent, const QString& message) {
  QMessageBox::critical(parent, "Starsave", message);
}
QPushButton* button(const QString& label, QLayout* layout,
                    const std::function<void()>& fn) {
  auto* b = new QPushButton(label);
  layout->addWidget(b);
  QObject::connect(b, &QPushButton::clicked, b, fn);
  return b;
}
void buttons(QDialog& dialog, QVBoxLayout* layout) {
  auto* box =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addWidget(box);
  QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
}
bool editJson(QWidget* parent, const QString& title, Json& value,
              std::function<bool(const Json&)> validate) {
  QDialog dialog(parent);
  dialog.setWindowTitle(title);
  dialog.resize(700, 490);
  auto* layout = new QVBoxLayout(&dialog);
  auto* edit = new QPlainTextEdit(QString::fromUtf8(writeJson(value)));
  edit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  layout->addWidget(edit);
  auto* status = new QLabel;
  layout->addWidget(status);
  auto* box =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  layout->addWidget(box);
  auto parse = [&] {
    try {
      auto candidate = readJson(edit->toPlainText().toUtf8());
      if (validate && !validate(candidate))
        throw std::runtime_error("Unexpected JSON structure");
      status->setText("Valid JSON");
      box->button(QDialogButtonBox::Ok)->setEnabled(true);
    } catch (const std::exception& e) {
      status->setText(QString::fromUtf8(e.what()).left(250));
      box->button(QDialogButtonBox::Ok)->setEnabled(false);
    }
  };
  QObject::connect(edit, &QPlainTextEdit::textChanged, &dialog, parse);
  QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  parse();
  if (!dialog.exec()) return false;
  value = readJson(edit->toPlainText().toUtf8());
  return true;
}
bool editList(QWidget* parent, const QString& title, Json& result) {
  if (!result.is_array()) return editJson(parent, title, result);
  auto value = result;
  QDialog dialog(parent);
  dialog.setWindowTitle(title);
  dialog.resize(470, 350);
  auto* layout = new QVBoxLayout(&dialog);
  auto* list = new QListWidget;
  layout->addWidget(list);
  auto* row = new QHBoxLayout;
  layout->addLayout(row);
  auto populate = [&] {
    list->clear();
    for (const auto& entry : value) list->addItem(str(entry));
  };
  button("Add", row, [&] {
    bool ok = false;
    auto text = QInputDialog::getText(&dialog, title, "Value",
                                      QLineEdit::Normal, {}, &ok);
    if (ok && !text.isEmpty()) {
      value.push_back(utf8(text));
      populate();
    }
  });
  button("Edit", row, [&] {
    auto index = list->currentRow();
    if (index < 0) return;
    auto entry = value[size_t(index)];
    if (editJson(&dialog, title, entry)) {
      value[size_t(index)] = entry;
      populate();
    }
  });
  button("Remove", row, [&] {
    auto index = list->currentRow();
    if (index < 0) return;
    value.erase(value.begin() + index);
    populate();
  });
  button("Raw JSON", row, [&] {
    if (editJson(&dialog, title, value,
                 [](const Json& j) { return j.is_array(); }))
      populate();
  });
  buttons(dialog, layout);
  populate();
  if (dialog.exec() != QDialog::Accepted) return false;
  result = std::move(value);
  return true;
}
QStringList jsonNames(const Json& list) {
  QStringList result;
  if (list.is_array())
    for (const auto& entry : list)
      result << (entry.is_string() ? str(entry) : itemName(entry));
  return result;
}
}  // namespace ui
