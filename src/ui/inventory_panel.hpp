#pragma once
#include <QColor>
#include <QWidget>

#include "assets.hpp"

class QLabel;
class QTabWidget;
class QTableWidget;

namespace ui {
// Displays the inventory and preview. Editing commands are handled by Editor.
class InventoryPanel : public QWidget {
  Q_OBJECT
 public:
  InventoryPanel(const Json& document, const Assets& catalog,
                 const QColor& previewColor, QWidget* parent = nullptr);
  void refresh();
  void refreshSlots();
  void refreshPreview();
  bool containsSlot(const QString& path) const;
  bool showsArmor() const { return armor; }
  QColor previewBackground() const { return background; }
 signals:
  void editRequested(const QString& path, bool raw, bool importing);
  void moveRequested(const QString& from, const QString& to);
  void sortRequested(const QString& bag, int type);
  void trashRequested(const QString& path);
  void clearBarRequested();
  void backgroundChanged(const QColor& color);

 private:
  const Json& player;
  const Assets& assets;
  QColor background;
  bool armor = true;
  QLabel* preview;
  QTabWidget* bags;
  QList<QTableWidget*> tables;
  QTableWidget* slotTable(int rows, int columns, const QString& kind,
                          bool isBag = false);
  QStringList tablePaths(QTableWidget* table) const;
  void setCell(QTableWidget* table, int row, int col, const QString& path);
  void refreshTable(QTableWidget* table);
  void redrawBags();
};
}  // namespace ui
