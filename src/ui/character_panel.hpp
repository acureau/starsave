#pragma once
#include <QWidget>

#include "assets.hpp"
#include "save.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QRadioButton;
class QSlider;
class QTextEdit;

namespace ui {
// Owns the character form and updates the current document's identity and
// stats.
class CharacterPanel : public QWidget {
  Q_OBJECT
 public:
  CharacterPanel(Save& document, const Assets& catalog,
                 QWidget* parent = nullptr);
  void refresh();
  void commitFocusedCurrency();
 signals:
  void edited();
  void appearanceChanged();
  void appearanceRequested();
  void blueprintsRequested();
  void techsRequested();
  void questsRequested();
  void shipRequested();

 private:
  void commitCurrency();
  void changeSpecies(const QString& species);
  Save& save;
  const Assets& assets;
  bool refreshing = false;
  QLabel *uuid, *version, *healthValue, *energyValue;
  QLineEdit *name, *pixels;
  QTextEdit* description;
  QComboBox *race, *mode;
  QRadioButton *male, *female;
  QSlider *health, *energy;
};
}  // namespace ui
