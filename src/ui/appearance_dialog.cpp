#include <QtWidgets>
#include <cmath>

#include "ui/dialogs.hpp"
#include "ui/widgets.hpp"

namespace ui {
namespace {
bool editColors(QWidget* parent, QString& directives) {
  QDialog dialog(parent);
  dialog.setWindowTitle("Color Directives");
  dialog.resize(520, 380);
  auto* layout = new QVBoxLayout(&dialog);
  auto* input = new QLineEdit(directives);
  layout->addWidget(input);
  auto* table = new QTableWidget(0, 2);
  table->setHorizontalHeaderLabels({"Original color", "Replacement color"});
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  layout->addWidget(table);
  auto populate = [&] {
    table->setRowCount(0);
    auto matcher =
        QRegularExpression(
            R"((?<![a-fA-F0-9])([a-fA-F0-9]{6}(?:[a-fA-F0-9]{2})?)=([a-fA-F0-9]{6}(?:[a-fA-F0-9]{2})?)(?![a-fA-F0-9]))")
            .globalMatch(input->text());
    while (matcher.hasNext()) {
      auto m = matcher.next();
      int row = table->rowCount();
      table->insertRow(row);
      for (int c = 0; c < 2; ++c) {
        auto hex = m.captured(c + 1);
        auto* cell = new QTableWidgetItem(hex);
        cell->setBackground(QColor("#" + hex.left(6)));
        table->setItem(row, c, cell);
      }
    }
  };
  populate();
  auto* row = new QHBoxLayout;
  layout->addLayout(row);
  button("Add color mapping", row, [&] {
    auto from = QColorDialog::getColor(Qt::white, &dialog, "Original color");
    if (!from.isValid()) return;
    auto to = QColorDialog::getColor(from, &dialog, "Replacement color");
    if (!to.isValid()) return;
    input->setText(input->text() + "?replace;" + from.name().mid(1) + "=" +
                   to.name().mid(1));
    populate();
  });
  button("Remove mapping", row, [&] {
    if (table->currentRow() < 0) return;
    auto r = table->currentRow();
    auto from = table->item(r, 0)->text(), to = table->item(r, 1)->text();
    auto text = input->text();
    text.replace(";" + from + "=" + to, "");
    text.replace(QRegularExpression("\\?replace(?=\\?|$)"), "");
    input->setText(text);
    populate();
  });
  QObject::connect(
      table, &QTableWidget::cellDoubleClicked, &dialog, [&](int r, int c) {
        auto hex = table->item(r, c)->text();
        auto color = QColorDialog::getColor(QColor("#" + hex.left(6)), &dialog);
        if (!color.isValid()) return;
        auto from = table->item(r, 0)->text(), to = table->item(r, 1)->text();
        auto newFrom = c == 0 ? color.name().mid(1) : from,
             newTo = c == 1 ? color.name().mid(1) : to;
        auto text = input->text();
        text.replace(from + "=" + to, newFrom + "=" + newTo);
        input->setText(text);
        populate();
      });
  QObject::connect(input, &QLineEdit::editingFinished, &dialog, populate);
  buttons(dialog, layout);
  if (!dialog.exec()) return false;
  directives = input->text();
  return true;
}
}  // namespace
bool editAppearance(QWidget* parent, const Assets& assets, Json& player,
                    bool armor, const QColor& background) {
  auto identity = player["identity"];
  QDialog dialog(parent);
  dialog.setWindowTitle("Appearance");
  dialog.resize(620, 440);
  auto* layout = new QVBoxLayout(&dialog);
  auto* body = new QHBoxLayout;
  layout->addLayout(body);
  auto* pic = new QLabel;
  pic->setFixedSize(150, 190);
  pic->setAlignment(Qt::AlignCenter);
  SetPreviewBackground(pic, background);
  body->addWidget(pic);
  auto* form = new QFormLayout;
  body->addLayout(form, 1);
  auto previewPlayer = player;
  auto update = [&] {
    previewPlayer["identity"] = identity;
    pic->setPixmap(QPixmap::fromImage(assets.preview(previewPlayer, armor)));
  };
  auto* personality = new QComboBox;
  personality->setObjectName("personality");
  personality->setEditable(true);
  personality->addItems({"idle.1", "idle.2", "idle.3", "idle.4", "idle.5"});
  personality->setCurrentText(field(identity, "personalityIdle"));
  form->addRow("Personality", personality);
  QObject::connect(personality, &QComboBox::currentTextChanged, &dialog,
                   [&](const QString& v) {
                     identity["personalityIdle"] = utf8(v);
                     identity["personalityArmIdle"] = utf8(v);
                     update();
                   });
  const auto prefix = "/humanoid/" + field(identity, "species") + "/";
  const auto images = assets.images();
  QSet<QString> groups;
  QHash<QString, QStringList> typesByGroup;
  for (const auto& path : images) {
    if (!path.startsWith(prefix)) {
      continue;
    }
    const auto relative = path.mid(prefix.size());
    if (!relative.contains('/')) {
      continue;
    }
    const auto groupName = relative.section('/', 0, 0);
    groups.insert(groupName);
    typesByGroup[groupName] << QFileInfo(path).baseName();
  }
  auto names = groups.values();
  names.sort();
  for (auto& list : typesByGroup) {
    list.removeDuplicates();
  }
  for (const auto& pair :
       QList<QPair<QString, QString>>{{"hair", "Hair"},
                                      {"facialHair", "Facial hair"},
                                      {"facialMask", "Facial mask"}}) {
    const auto& key = pair.first;
    auto* row = new QHBoxLayout;
    auto* group = new QComboBox;
    auto* type = new QComboBox;
    group->setEditable(true);
    type->setEditable(true);
    group->addItem("");
    group->addItems(names);
    group->setCurrentText(field(identity, utf8(key + "Group").c_str()));
    auto fillTypes = [&, group, type, key] {
      const auto previous = field(identity, utf8(key + "Type").c_str());
      QSignalBlocker block(type);
      type->clear();
      type->addItem("");
      type->addItems(typesByGroup.value(group->currentText()));
      type->setCurrentText(previous);
    };
    fillTypes();
    row->addWidget(group);
    row->addWidget(type);
    button("Colors…", row, [&, key] {
      auto dir = field(identity, utf8(key + "Directives").c_str());
      if (editColors(&dialog, dir)) {
        identity[utf8(key + "Directives")] = utf8(dir);
        update();
      }
    });
    form->addRow(pair.second, row);
    QObject::connect(group, &QComboBox::currentTextChanged, &dialog,
                     [&, key, fillTypes](const QString& v) {
                       identity[utf8(key + "Group")] = utf8(v);
                       fillTypes();
                       update();
                     });
    QObject::connect(type, &QComboBox::currentTextChanged, &dialog,
                     [&, key](const QString& v) {
                       identity[utf8(key + "Type")] = utf8(v);
                       update();
                     });
  }
  for (const auto& pair : QList<QPair<QString, QString>>{
           {"bodyDirectives", "Body"}, {"emoteDirectives", "Emote"}}) {
    auto* row = new QHBoxLayout;
    button("Colors…", row, [&, key = pair.first] {
      auto dir = field(identity, utf8(key).c_str());
      if (editColors(&dialog, dir)) {
        identity[utf8(key)] = utf8(dir);
        update();
      }
    });
    form->addRow(pair.second, row);
  }
  auto* favoriteRow = new QHBoxLayout;
  button("Choose color…", favoriteRow, [&] {
    const auto rgb = identity.value("color", Json::array({255, 255, 255}));
    auto channel = [](const Json& value) -> int {
      if (!value.is_number()) {
        return -1;
      }
      const double number = value.get<double>();
      if (!std::isfinite(number) || number < 0 || number > 255) {
        return -1;
      }
      return static_cast<int>(number);
    };
    QColor old = Qt::white;
    if (rgb.is_array() && rgb.size() >= 3) {
      const int red = channel(rgb[0]);
      const int green = channel(rgb[1]);
      const int blue = channel(rgb[2]);
      if (red >= 0 && green >= 0 && blue >= 0) {
        old = QColor(red, green, blue);
      }
    }
    const auto color = QColorDialog::getColor(old, &dialog);
    if (color.isValid()) {
      identity["color"] =
          rgb.size() == 4
              ? Json::array({color.red(), color.green(), color.blue(), rgb[3]})
              : Json::array({color.red(), color.green(), color.blue()});
    }
  });
  form->addRow("Favorite color", favoriteRow);
  button("Raw identity JSON", layout, [&] {
    if (editJson(&dialog, "Identity", identity,
                 [](const Json& j) { return j.is_object(); }))
      update();
  });
  buttons(dialog, layout);
  update();
  if (dialog.exec() && identity != player["identity"]) {
    player["identity"] = identity;
    return true;
  }
  return false;
}
}  // namespace ui
