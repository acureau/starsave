#pragma once
#include <QMainWindow>
#include <QSettings>

#include "assets.hpp"
#include "save.hpp"

namespace ui {
class CharacterPanel;
class InventoryPanel;
}  // namespace ui

class Editor : public QMainWindow {
 public:
  explicit Editor(const QString& file = {}, const QString& game = {});
  ~Editor() override;
  bool open(const QString& path);
  const Save& document() const { return save; }

 protected:
  void closeEvent(QCloseEvent* event) override;

 private:
  Save save;
  QByteArray sourceSnapshot;
  Assets assets;
  QSettings settings;
  QString gamePath;
  bool loaded = false;
  QWidget* panel;
  ui::CharacterPanel* character;
  ui::InventoryPanel* inventory;
  void setup();
  void menus();
  void loadAssets(const QString& path);
  void choosePlayer();
  void refresh();
  void editSlot(const QString& path, bool raw, bool importing);
  void moveSlot(const QString& from, const QString& to);
  void trashSlot(const QString& path);
  void sortBag(const QString& bag, int type);
  void clearBar();
  void changed();
  void saveCurrent();
  bool confirmUnsaved();
  void importPlayer(bool json);
  void exportPlayer(bool json);
  void preferences();
  void unpack();
  void repair();
  void editSaveFields();
  void error(const QString& message);
  QString playerFolder() const;
  QString backupFolder() const;
  void backupPlayer(const QString& path);
};
