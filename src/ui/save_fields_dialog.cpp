#include <QtWidgets>

#include "save.hpp"
#include "ui/dialogs.hpp"

namespace ui {
bool editSaveFields(QWidget* parent, Json& player) {
  auto candidate = player;
  QDialog dialog(parent);
  dialog.setWindowTitle("Edit Save Fields");
  dialog.resize(920, 600);
  auto* layout = new QVBoxLayout(&dialog);
  auto* filter = new QLineEdit;
  filter->setPlaceholderText("Find a save field (currencies, log, quests, …)");
  layout->addWidget(filter);
  auto* split = new QSplitter;
  auto* tree = new QTreeWidget;
  tree->setObjectName("saveFields");
  tree->setHeaderLabels({"Field", "Value"});
  tree->header()->setSectionResizeMode(0, QHeaderView::Interactive);
  tree->setColumnWidth(0, 180);
  auto* details = new QPlainTextEdit;
  details->setReadOnly(true);
  details->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  split->addWidget(tree);
  split->addWidget(details);
  split->setSizes({400, 520});
  layout->addWidget(split, 1);
  auto* pathLabel = new QLabel;
  pathLabel->setTextFormat(Qt::PlainText);
  pathLabel->setWordWrap(true);
  layout->addWidget(pathLabel);
  auto selection = [&] {
    return tree->currentItem()
               ? tree->currentItem()->data(0, Qt::UserRole).toString()
               : QString();
  };
  auto showField = [&] {
    const auto path = selection();
    const auto* value = path.isEmpty() ? nullptr : Find(candidate, path);
    pathLabel->setText(path);
    details->setPlainText(value ? QString::fromUtf8(writeJson(*value))
                                : QString());
  };
  std::function<void(QTreeWidgetItem*, const Json&, const QString&)>
      addChildren;
  addChildren = [&](QTreeWidgetItem* parent, const Json& value,
                    const QString& path) {
    if (!value.is_structured()) return;
    for (auto it = value.begin(); it != value.end(); ++it) {
      const auto key = value.is_object() ? QString::fromStdString(it.key())
                                         : QString::number(it - value.begin());
      const auto childPath = path + "/" + PointerPart(key);
      const auto& child = it.value();
      auto summary = child.is_structured()
                         ? QString("%1 (%2)")
                               .arg(child.is_object() ? "Object" : "Array")
                               .arg(child.size())
                         : QString::fromUtf8(writeJson(child)).left(100);
      auto* node = new QTreeWidgetItem(parent, {key, summary});
      node->setData(0, Qt::UserRole, childPath);
      addChildren(node, child, childPath);
    }
  };
  auto applyFilter = [&] {
    const auto query = filter->text().trimmed();
    tree->collapseAll();
    std::function<bool(QTreeWidgetItem*, bool)> match;
    match = [&](QTreeWidgetItem* node, bool ancestorMatches) {
      const bool ownMatch =
          node->text(0).contains(query, Qt::CaseInsensitive) ||
          node->text(1).contains(query, Qt::CaseInsensitive);
      bool childMatches = false;
      for (int i = 0; i < node->childCount(); ++i) {
        childMatches |= match(node->child(i), ancestorMatches || ownMatch);
      }
      const bool visible =
          query.isEmpty() || ancestorMatches || ownMatch || childMatches;
      node->setHidden(!visible);
      if (!query.isEmpty() && childMatches && !ownMatch && !ancestorMatches)
        node->setExpanded(true);
      return ownMatch || childMatches;
    };
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
      match(tree->topLevelItem(i), false);
    if (tree->currentItem() && tree->currentItem()->isHidden())
      tree->setCurrentItem(nullptr);
  };
  auto populate = [&] {
    const auto previous = selection();
    tree->clear();
    addChildren(tree->invisibleRootItem(), candidate, {});
    applyFilter();
    QTreeWidgetItemIterator it(tree);
    while (*it && (*it)->data(0, Qt::UserRole).toString() != previous) ++it;
    if (*it) {
      tree->setCurrentItem(*it);
      tree->scrollToItem(*it);
    } else if (tree->topLevelItemCount()) {
      tree->setCurrentItem(tree->topLevelItem(0));
    }
  };
  auto edit = [&] {
    const auto path = selection();
    if (path.isEmpty()) return;
    const Pointer pointer(utf8(path));
    auto value = candidate.at(pointer);
    if (editJson(&dialog, "Edit " + path, value, [&](const Json& proposed) {
          auto next = candidate;
          next.at(pointer) = proposed;
          return validPlayer(next);
        })) {
      candidate.at(pointer) = std::move(value);
      populate();
    }
  };
  auto* controls = new QHBoxLayout;
  layout->addLayout(controls);
  button("Edit field…", controls, edit);
  button("Entire save JSON…", controls, [&] {
    if (editJson(&dialog, "Entire Save JSON", candidate, validPlayer))
      populate();
  });
  QObject::connect(filter, &QLineEdit::textChanged, &dialog, applyFilter);
  QObject::connect(tree, &QTreeWidget::currentItemChanged, &dialog, showField);
  QObject::connect(tree, &QTreeWidget::itemDoubleClicked, &dialog, edit);
  buttons(dialog, layout);
  populate();
  if (dialog.exec() && candidate != player) {
    player = std::move(candidate);
    return true;
  }
  return false;
}
}  // namespace ui
