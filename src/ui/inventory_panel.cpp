#include "ui/inventory_panel.hpp"

#include <QDrag>
#include <QMimeData>
#include <QtWidgets>
#include <algorithm>
#include <cmath>

#include "inventory.hpp"
#include "ui/dialogs.hpp"
#include "ui/widgets.hpp"

namespace ui {
namespace {
class SlotDelegate : public QStyledItemDelegate {
 public:
  using QStyledItemDelegate::QStyledItemDelegate;
  void paint(QPainter* painter, const QStyleOptionViewItem& option,
             const QModelIndex& index) const override {
    painter->save();
    painter->setClipRect(option.rect);
    const bool selected = option.state & QStyle::State_Selected;
    painter->fillRect(
        option.rect,
        option.palette.color(selected ? QPalette::Highlight : QPalette::Base));
    painter->setPen(option.palette.color(QPalette::Mid));
    painter->drawLine(option.rect.bottomLeft(), option.rect.bottomRight());
    painter->drawLine(option.rect.topRight(), option.rect.bottomRight());
    if (selected) {
      painter->setPen(option.palette.color(QPalette::HighlightedText));
      painter->drawRect(option.rect.adjusted(0, 0, -1, -1));
    }
    auto icon = qvariant_cast<QIcon>(index.data(Qt::DecorationRole));
    icon.paint(painter, QRect(option.rect.center().x() - 16,
                              option.rect.center().y() - 16, 32, 32));
    auto count = index.data(Qt::DisplayRole).toString();
    if (count.size() > 5 && count.toDouble() > 0 &&
        std::isfinite(count.toDouble())) {
      const auto amount = count.toDouble();
      const QStringList suffixes = {"", "k", "M", "B", "T", "Q", "E"};
      const int power = std::clamp(static_cast<int>(std::log10(amount) / 3), 0,
                                   static_cast<int>(suffixes.size()) - 1);
      if (power > 0)
        count = QString::number(amount / std::pow(1000.0, power), 'g', 3) +
                suffixes[power];
    }
    if (!count.isEmpty()) {
      painter->save();
      auto font = option.font;
      font.setPointSizeF(std::max(7.0, font.pointSizeF() - 2));
      font.setBold(true);
      painter->setFont(font);
      auto rect = option.rect.adjusted(1, 1, -2, -1);
      painter->setPen(Qt::black);
      painter->drawText(rect.translated(-1, 0),
                        Qt::AlignBottom | Qt::AlignRight, count);
      painter->drawText(rect.translated(1, 0), Qt::AlignBottom | Qt::AlignRight,
                        count);
      painter->drawText(rect.translated(0, -1),
                        Qt::AlignBottom | Qt::AlignRight, count);
      painter->setPen(Qt::white);
      painter->drawText(rect, Qt::AlignBottom | Qt::AlignRight, count);
      painter->restore();
    }
    painter->restore();
  }
};
class SlotTable : public QTableWidget {
 public:
  using QTableWidget::QTableWidget;
  std::function<void(const QString&, const QString&)> move;

 protected:
  void startDrag(Qt::DropActions) override {
    auto* cell = currentItem();
    if (!cell || !(cell->flags() & Qt::ItemIsDragEnabled)) return;
    auto* mime = new QMimeData;
    mime->setData("application/x-starsave-slot",
                  cell->data(Qt::UserRole).toByteArray());
    auto* drag = new QDrag(this);
    drag->setMimeData(mime);
    drag->setPixmap(cell->icon().pixmap(32, 32));
    drag->exec(Qt::MoveAction);
  }
  void dragEnterEvent(QDragEnterEvent* event) override {
    if (event->mimeData()->hasFormat("application/x-starsave-slot"))
      event->acceptProposedAction();
  }
  void dragMoveEvent(QDragMoveEvent* event) override {
    auto* cell = itemAt(event->position().toPoint());
    if (cell && (cell->flags() & Qt::ItemIsDropEnabled) &&
        event->mimeData()->hasFormat("application/x-starsave-slot")) {
      setCurrentItem(cell);
      event->acceptProposedAction();
    } else {
      event->ignore();
    }
  }
  void dropEvent(QDropEvent* event) override {
    auto* cell = itemAt(event->position().toPoint());
    if (cell && (cell->flags() & Qt::ItemIsDropEnabled) &&
        event->mimeData()->hasFormat("application/x-starsave-slot") && move) {
      move(QString::fromUtf8(
               event->mimeData()->data("application/x-starsave-slot")),
           cell->data(Qt::UserRole).toString());
      event->acceptProposedAction();
    }
  }
};
}  // namespace

InventoryPanel::InventoryPanel(const Json& document, const Assets& catalog,
                               const QColor& previewColor, QWidget* parent)
    : QWidget(parent),
      player(document),
      assets(catalog),
      background(previewColor) {
  auto* left = new QVBoxLayout(this);
  left->setContentsMargins(0, 0, 0, 0);
  auto* top = new QGridLayout;
  preview = new QLabel;
  preview->setAlignment(Qt::AlignCenter);
  preview->setFrameShape(QFrame::StyledPanel);
  preview->setFixedSize(130, 178);
  top->addWidget(preview, 0, 0, 3, 1);
  auto* config =
      new GlyphButton(":/icons/glyphicons_halflings_135_wrench.png", "Preview");
  top->addWidget(config, 3, 0);
  connect(config, &QPushButton::clicked, this, [this, config] {
    ContextMenu menu(config);
    auto* a = menu.addCommand("Show armor", [this] {
      armor = !armor;
      refreshPreview();
    });
    a->setCheckable(true);
    a->setChecked(armor);
    menu.addCommand("Background color…", [this] {
      auto color = QColorDialog::getColor(background, this);
      if (color.isValid()) {
        background = color;
        emit backgroundChanged(color);
        refreshPreview();
      }
    });
    menu.run(config->mapToGlobal(QPoint(0, config->height())));
  });
  auto addEquip = [&](const QString& label, const QString& kind, int row,
                      int column, int cols = 2) {
    auto* box = new QWidget;
    auto* layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    auto* table = slotTable(1, cols, kind);
    table->setFixedSize(40 * cols + 2, 42);
    layout->addWidget(table);
    layout->addWidget(new QLabel(label));
    top->addWidget(box, row, column, 1, 1, Qt::AlignLeft);
  };
  addEquip("Head", "head", 0, 1);
  addEquip("Torso", "chest", 1, 1);
  addEquip("Legs", "legs", 2, 1);
  addEquip("Back", "back", 4, 0);
  addEquip("Essentials", "essentials", 4, 1, 4);
  addEquip("Mouse", "mouse", 0, 2, 1);
  addEquip("Trash", "trash", 1, 2, 1);
  top->setColumnStretch(3, 1);
  left->addLayout(top);
  bags = new QTabWidget;
  left->addWidget(bags, 1);
}

QTableWidget* InventoryPanel::slotTable(int rows, int columns,
                                        const QString& kind, bool isBag) {
  auto* table = new SlotTable(rows, columns);
  table->setObjectName(kind);
  table->setProperty("inventoryBag", isBag);
  table->horizontalHeader()->hide();
  table->verticalHeader()->hide();
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->verticalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->setEditTriggers(QAbstractItemView::NoEditTriggers);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->setIconSize(QSize(32, 32));
  table->setItemDelegate(new SlotDelegate(table));
  table->setDragEnabled(true);
  table->setAcceptDrops(true);
  table->setDropIndicatorShown(false);
  table->setShowGrid(false);
  table->setSelectionBehavior(QAbstractItemView::SelectItems);
  table->horizontalHeader()->setMinimumSectionSize(40);
  table->verticalHeader()->setMinimumSectionSize(40);
  table->setDragDropMode(QAbstractItemView::DragDrop);
  table->setDefaultDropAction(Qt::MoveAction);
  table->setContextMenuPolicy(Qt::CustomContextMenu);
  table->move = [this](const auto& from, const auto& to) {
    emit moveRequested(from, to);
  };
  connect(table, &QTableWidget::cellDoubleClicked, this,
          [this, table](int r, int c) {
            if (auto* cell = table->item(r, c))
              emit editRequested(cell->data(Qt::UserRole).toString(), false,
                                 false);
          });
  auto* editShortcut = new QShortcut(QKeySequence(Qt::Key_Return), table);
  editShortcut->setContext(Qt::WidgetShortcut);
  connect(editShortcut, &QShortcut::activated, this, [this, table] {
    if (auto* cell = table->currentItem())
      emit editRequested(cell->data(Qt::UserRole).toString(), false, false);
  });
  connect(
      table, &QTableWidget::customContextMenuRequested, this,
      [this, table](QPoint pos) {
        auto* cell = table->itemAt(pos);
        if (!cell || !player.is_object()) return;
        auto path = cell->data(Qt::UserRole).toString();
        if (path.isEmpty()) return;
        ContextMenu menu(table);
        menu.addCommand(
            "Edit…", [this, path] { emit editRequested(path, false, false); });
        menu.addCommand("Edit JSON…", [this, path] {
          emit editRequested(path, true, false);
        });
        menu.addCommand(
            "Import…", [this, path] { emit editRequested(path, false, true); });
        menu.addCommand("Trash", [this, path] {
          if (QMessageBox::question(this, "Trash item", "Remove this item?") ==
              QMessageBox::Yes) {
            emit trashRequested(path);
          }
        });
        if (path.startsWith("/inventory/itemBags/")) {
          menu.addSeparator();
          auto bag = path.section('/', 3, 3);
          menu.addCommand("Sort by name", [this, bag] {
            emit sortRequested(DecodePointerPart(bag), 0);
          });
          menu.addCommand("Sort by type", [this, bag] {
            emit sortRequested(DecodePointerPart(bag), 1);
          });
          menu.addCommand("Sort by count", [this, bag] {
            emit sortRequested(DecodePointerPart(bag), 2);
          });
        }
        menu.addCommand("Clear held items / action bar",
                        [this] { emit clearBarRequested(); });
        menu.run(table->viewport()->mapToGlobal(pos));
      });
  tables << table;
  return table;
}
void InventoryPanel::refreshPreview() {
  if (!player.is_object()) return;
  SetPreviewBackground(preview, background);
  preview->setPixmap(QPixmap::fromImage(assets.preview(player, armor)));
}
void InventoryPanel::setCell(QTableWidget* table, int row, int col,
                             const QString& path) {
  const auto* item = Find(player, path);
  auto* cell = new QTableWidgetItem;
  cell->setData(Qt::UserRole, path);
  cell->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable |
                 Qt::ItemIsDropEnabled);
  if (item && !item->is_null()) {
    cell->setFlags(cell->flags() | Qt::ItemIsDragEnabled);
    cell->setIcon(assets.icon(*item));
    const auto content = descriptor(*item);
    const auto count =
        content.is_object() ? content.value("count", Json(1)) : Json(1);
    if (count.is_number() && count != 1) {
      cell->setText(str(count));
    }
    cell->setToolTip(displayName(assets, *item) + "\nCount: " + str(count));
  }
  table->setItem(row, col, cell);
}
QStringList InventoryPanel::tablePaths(QTableWidget* table) const {
  const auto kind = table->objectName();
  const QString prefix = "/inventory/";
  static const QStringList kEquipment = {"head", "chest", "legs", "back"};
  const bool isBag = table->property("inventoryBag").toBool();
  if (!isBag && kEquipment.contains(kind)) {
    return {prefix + kind + "Slot", prefix + kind + "CosmeticSlot"};
  }
  if (!isBag && kind == "essentials") {
    return {prefix + "beamAxe", prefix + "wireTool", prefix + "paintTool",
            prefix + "inspectionTool"};
  }
  if (!isBag && kind == "mouse") {
    return {prefix + "swapSlot"};
  }
  if (!isBag && kind == "trash") {
    return {prefix + "trashSlot"};
  }
  const auto path = prefix + "itemBags/" + PointerPart(kind);
  const auto* array = Find(player, path);
  QStringList paths;
  if (array && array->is_array()) {
    for (size_t i = 0; i < array->size(); ++i) {
      paths << path + "/" + QString::number(i);
    }
  }
  return paths;
}
void InventoryPanel::refreshTable(QTableWidget* table) {
  const auto paths = tablePaths(table);
  const auto current = table->currentIndex();
  for (int i = 0; i < paths.size(); ++i) {
    setCell(table, i / table->columnCount(), i % table->columnCount(),
            paths[i]);
  }
  for (int i = paths.size(); i < table->rowCount() * table->columnCount();
       ++i) {
    delete table->takeItem(i / table->columnCount(), i % table->columnCount());
  }
  if (current.isValid()) table->setCurrentIndex(current);
}
void InventoryPanel::refreshSlots() {
  for (auto* table : tables) refreshTable(table);
  refreshPreview();
}
void InventoryPanel::redrawBags() {
  auto* active = bags->currentWidget();
  QSignalBlocker block(bags);
  QHash<QString, QTableWidget*> old;
  for (int i = 0; i < bags->count(); ++i) {
    auto* table = qobject_cast<QTableWidget*>(bags->widget(i));
    old.insert(table->objectName(), table);
  }
  const auto* inventory = Find(player, "/inventory/itemBags");
  QStringList order = {"mainBag", "materialBag", "objectBag", "reagentBag",
                       "foodBag"};
  if (inventory && inventory->is_object()) {
    for (auto it = inventory->begin(); it != inventory->end(); ++it) {
      const auto key = QString::fromStdString(it.key());
      if (!order.contains(key)) order << key;
    }
    static const QHash<QString, QString> kLabels = {
        {"mainBag", "Main Bag"},
        {"materialBag", "Tile Bag"},
        {"objectBag", "Object Bag"},
        {"reagentBag", "Reagent Bag"},
        {"foodBag", "Food Bag"}};
    int index = 0;
    for (const auto& kind : order) {
      const auto path = "/inventory/itemBags/" + PointerPart(kind);
      const auto* array = Find(player, path);
      if (!array || !array->is_array()) continue;
      auto* table = old.take(kind);
      const int rows = std::max(1, static_cast<int>((array->size() + 9) / 10));
      if (!table) {
        table = slotTable(rows, 10, kind, true);
        table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
        table->verticalHeader()->setDefaultSectionSize(48);
        table->setMinimumHeight(180);
        bags->insertTab(index, table, kLabels.value(kind, kind));
      } else {
        const int previous = bags->indexOf(table);
        if (previous != index) bags->tabBar()->moveTab(previous, index);
        table->setRowCount(rows);
      }
      ++index;
    }
  }
  for (auto* table : old) {
    bags->removeTab(bags->indexOf(table));
    tables.removeAll(table);
    table->deleteLater();
  }
  if (active && bags->indexOf(active) >= 0) bags->setCurrentWidget(active);
  for (auto* table : tables) refreshTable(table);
}

bool InventoryPanel::containsSlot(const QString& path) const {
  return std::any_of(tables.begin(), tables.end(), [&](QTableWidget* table) {
    return tablePaths(table).contains(path);
  });
}
void InventoryPanel::refresh() {
  if (!player.is_object()) return;
  redrawBags();
  refreshPreview();
}
}  // namespace ui
