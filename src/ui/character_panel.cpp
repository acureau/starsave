#include "ui/character_panel.hpp"

#include <QtEndian>
#include <QtWidgets>
#include <algorithm>
#include <cmath>

#include "ui/dialogs.hpp"
#include "ui/widgets.hpp"

namespace ui {
CharacterPanel::CharacterPanel(Save& document, const Assets& catalog,
                               QWidget* parent)
    : QWidget(parent), save(document), assets(catalog) {
  auto* right = new QVBoxLayout(this);
  right->setContentsMargins(0, 0, 0, 0);
  auto* form = new QFormLayout;
  form->setVerticalSpacing(17);
  uuid = new QLabel;
  uuid->setTextInteractionFlags(Qt::TextSelectableByMouse);
  auto* uuidRow = new QHBoxLayout;
  uuidRow->addWidget(uuid, 1);
  button("Copy", uuidRow,
         [this] { QApplication::clipboard()->setText(uuid->text()); });
  form->addRow("UUID", uuidRow);
  name = new QLineEdit;
  name->setObjectName("name");
  form->addRow("Name", name);
  mode = new QComboBox;
  mode->setObjectName("mode");
  mode->addItems({"casual", "survival", "hardcore"});
  mode->setEditable(false);
  form->addRow("Mode", mode);
  pixels = new QLineEdit;
  pixels->setObjectName("pixels");
  pixels->setValidator(new QRegularExpressionValidator(
      QRegularExpression("[0-9]{0,19}"), pixels));
  form->addRow("Pixels", pixels);
  race = new QComboBox;
  race->setObjectName("race");
  race->setEditable(false);
  form->addRow("Species", race);
  auto* gender = new QHBoxLayout;
  male = new QRadioButton("Male");
  female = new QRadioButton("Female");
  gender->addWidget(male);
  gender->addWidget(female);
  form->addRow("Gender", gender);
  auto stat = [&](const QString& label, const QString& key,
                  const QString& color, QLabel*& value) {
    auto* row = new QHBoxLayout;
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setObjectName(key);
    slider->setRange(0, 100);
    slider->setStyleSheet(
        "QSlider::groove:horizontal {height: 10px; background: "
        "palette(midlight); border-radius: 3px;} QSlider::sub-page:horizontal "
        "{background:" +
        color +
        ";} QSlider::handle:horizontal {background: palette(button);border: "
        "1px solid palette(mid);width: 14px;margin: -3px 0;border-radius: "
        "4px;}");
    row->addWidget(slider, 1);
    value = new QLabel;
    row->addWidget(value);
    button("+", row, [slider] {
      slider->setValue(slider->maximum());
    })->setFixedWidth(26);
    form->addRow(label, row);
    connect(slider, &QSlider::valueChanged, this, [this, key, value](int v) {
      value->setText(QString::number(v));
      if (!refreshing && save.data.is_object()) {
        save.data["statusController"]["resourceValues"][utf8(key)] = double(v);
        emit edited();
      }
    });
    return slider;
  };
  health = stat("Health", "health", "#e63231", healthValue);
  energy = stat("Energy", "energy", "#20bb36", energyValue);
  description = new QTextEdit;
  description->setObjectName("description");
  description->setMaximumHeight(80);
  form->addRow("Description", description);
  right->addLayout(form);
  right->addStretch();
  auto* actions = new QGridLayout;
  int actionIndex = 0;
  auto manager = [&](const QString& label, const QString& icon,
                     const std::function<void()>& open, int columns = 1) {
    auto* control = new GlyphButton(":/icons/" + icon + ".png", label);
    actions->addWidget(control, actionIndex / 2, actionIndex % 2, 1, columns);
    ++actionIndex;
    connect(control, &QPushButton::clicked, control, open);
    control->setObjectName(label);
    control->setAccessibleName(label);
    control->setToolTip("Manage " + label);
    control->setIconSize(QSize(19, 19));
    control->setMinimumHeight(32);
  };
  manager("Appearance", "glyphicons_051_eye_open",
          [this] { emit appearanceRequested(); });
  manager("Blueprints", "glyphicons_460_blacksmith",
          [this] { emit blueprintsRequested(); });
  manager("Techs", "glyphicons_137_cogwheels",
          [this] { emit techsRequested(); });
  manager("Quests", "glyphicons_074_cup", [this] { emit questsRequested(); });
  manager(
      "Ship", "glyphicons_233_direction", [this] { emit shipRequested(); }, 2);
  right->addLayout(actions);
  version = new QLabel;
  right->addWidget(version);
  connect(name, &QLineEdit::textEdited, this, [this](const QString& v) {
    if (save.data.is_object() && !refreshing) {
      save.data["identity"]["name"] = utf8(v);
      emit edited();
    }
  });
  connect(mode, &QComboBox::currentTextChanged, this, [this](const QString& v) {
    if (save.data.is_object() && !refreshing) {
      save.data["modeType"] = utf8(v);
      emit edited();
    }
  });
  connect(pixels, &QLineEdit::editingFinished, this,
          &CharacterPanel::commitCurrency);
  connect(race, &QComboBox::currentTextChanged, this,
          &CharacterPanel::changeSpecies);
  auto setGender = [this](const char* g) {
    if (save.data.is_object() && !refreshing) {
      save.data["identity"]["gender"] = g;
      emit edited();
      emit appearanceChanged();
    }
  };
  connect(male, &QRadioButton::clicked, this,
          [setGender] { setGender("male"); });
  connect(female, &QRadioButton::clicked, this,
          [setGender] { setGender("female"); });
  connect(description, &QTextEdit::textChanged, this, [this] {
    if (save.data.is_object() && !refreshing) {
      save.data["description"] = utf8(description->toPlainText());
      emit edited();
    }
  });
}

void CharacterPanel::commitFocusedCurrency() {
  if (pixels->hasFocus()) commitCurrency();
}
void CharacterPanel::commitCurrency() {
  if (!save.data.is_object() || refreshing) return;
  bool ok = false;
  auto v = pixels->text().toLongLong(&ok);
  const auto previous = Get(save.data, "/inventory/currencies/money");
  if (!ok || v < 0) {
    pixels->setText(str(previous));
  } else if (previous != v) {
    save.data["inventory"]["currencies"]["money"] = v;
    emit edited();
  }
}
void CharacterPanel::changeSpecies(const QString& v) {
  if (!save.data.is_object() || refreshing || v.isEmpty()) return;
  auto& identity = save.data["identity"];
  auto species = v.toLower();
  if (field(identity, "species") == species) return;
  identity["species"] = utf8(species);
  const auto speciesEntry = assets.species.constFind(species);
  if (speciesEntry != assets.species.cend() && speciesEntry->data.is_object()) {
    const auto& definition = speciesEntry->data;
    auto colors = [&](const char* key) {
      const auto data = definition.value(key, Json::array());
      QString mapping;
      if (data.is_array() && !data.empty() && data.front().is_object()) {
        mapping = "?replace";
        for (auto it = data.front().begin(); it != data.front().end(); ++it) {
          mapping +=
              ";" + QString::fromStdString(it.key()) + "=" + str(it.value());
        }
      }
      return mapping;
    };
    const auto body = colors("bodyColor");
    const auto hair = colors("hairColor");
    const auto undy = colors("undyColor");
    identity["bodyDirectives"] = utf8(body);
    identity["emoteDirectives"] = utf8(body + undy);
    identity["hairDirectives"] = utf8(hair);
    identity["facialHairDirectives"] = utf8(body);
    identity["facialMaskDirectives"] = utf8(body);
    const auto genders = definition.value("genders", Json::array());
    if (genders.is_array()) {
      for (const auto& gender : genders) {
        if (field(gender, "name") == field(identity, "gender")) {
          for (const auto& part : {"hair", "facialHair", "facialMask"}) {
            const auto group = std::string(part) + "Group";
            identity[group] = gender.value(group, Json(""));
            const auto options = gender.value(part, Json::array());
            identity[std::string(part) + "Type"] =
                options.is_array() && !options.empty() ? options.front()
                                                       : Json("");
          }
          break;
        }
      }
    }
  }
  emit edited();
  emit appearanceChanged();
}
void CharacterPanel::refresh() {
  if (!save.data.is_object()) return;
  refreshing = true;
  const auto& identity = save.data["identity"];
  name->setText(field(identity, "name"));
  uuid->setText(field(save.data, "uuid"));
  const auto currentMode = field(save.data, "modeType");
  if (mode->findText(currentMode) < 0) {
    mode->addItem(currentMode);
  }
  mode->setCurrentText(currentMode);
  race->clear();
  auto races = assets.species.keys();
  races.sort();
  race->addItems(races);
  const auto currentRace = field(identity, "species");
  if (race->findText(currentRace) < 0) {
    race->addItem(currentRace);
  }
  race->setCurrentText(currentRace);
  pixels->setText(str(Get(save.data, "/inventory/currencies/money")));
  description->setPlainText(field(save.data, "description"));
  male->setChecked(field(identity, "gender") == "male");
  female->setChecked(field(identity, "gender") == "female");
  auto setStat = [&](QSlider* slider, QLabel* label, const QString& key) {
    const auto stat = Get(save.data, "/statusController/resourceValues/" + key);
    double value = stat.is_number() ? stat.get<double>() : 100.0;
    if (!std::isfinite(value)) {
      value = 100.0;
    }
    value = std::clamp(value, 0.0, 1000000.0);
    slider->setMaximum(std::max(100, static_cast<int>(value)));
    slider->setValue(static_cast<int>(value));
    label->setText(QString::number(value, 'g', 5));
  };
  setStat(health, healthValue, "health");
  setStat(energy, energyValue, "energy");
  version->setText("SBVJ01 • Player version " +
                   QString::number(save.version.size() == 5
                                       ? qFromBigEndian<quint32>(
                                             save.version.constData() + 1)
                                       : 0));
  refreshing = false;
}
}  // namespace ui
