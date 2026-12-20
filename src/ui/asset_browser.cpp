#include <QtWidgets>

#include "inventory.hpp"
#include "ui/dialogs.hpp"

namespace ui {
QString chooseAsset(QWidget* parent, const QHash<QString, AssetInfo>& catalog,
                    const Assets& assets, const QString& title, bool browse) {
  QDialog dialog(parent);
  dialog.setWindowTitle(title);
  dialog.resize(780, 530);
  auto* root = new QVBoxLayout(&dialog);
  auto* split = new QSplitter;
  root->addWidget(split, 1);
  auto* left = new QWidget;
  auto* leftLayout = new QVBoxLayout(left);
  auto* form = new QFormLayout;
  auto* filter = new QLineEdit;
  auto* category = new QComboBox;
  QSet<QString> cats;
  for (const auto& entry : catalog) cats.insert(entry.category);
  auto categories = cats.values();
  categories.sort();
  category->addItem("<all>");
  category->addItems(categories);
  form->addRow("Category", category);
  form->addRow("Filter", filter);
  leftLayout->addLayout(form);
  auto* list = new QListWidget;
  leftLayout->addWidget(list);
  split->addWidget(left);
  auto* right = new QWidget;
  auto* rightLayout = new QVBoxLayout(right);
  auto* icon = new QLabel;
  icon->setFixedHeight(72);
  icon->setAlignment(Qt::AlignCenter);
  auto* titleLabel = new QLabel;
  titleLabel->setTextFormat(Qt::PlainText);
  titleLabel->setWordWrap(true);
  titleLabel->setAlignment(Qt::AlignCenter);
  auto* info = new QPlainTextEdit;
  info->setReadOnly(true);
  rightLayout->addWidget(icon);
  rightLayout->addWidget(titleLabel);
  rightLayout->addWidget(info);
  split->addWidget(right);
  split->setSizes({340, 440});
  auto* box = new QDialogButtonBox(
      browse ? QDialogButtonBox::Close
             : (QDialogButtonBox::Ok | QDialogButtonBox::Cancel));
  root->addWidget(box);
  auto selection = [&] {
    return list->currentItem()
               ? list->currentItem()->data(Qt::UserRole).toString()
               : QString();
  };
  auto update = [&] {
    auto selected = selection();
    auto it = catalog.constFind(selected);
    if (it == catalog.cend()) {
      icon->clear();
      titleLabel->clear();
      info->clear();
      return;
    }
    titleLabel->setText(it->description + "\n" + selected);
    icon->setPixmap(assets.icon(newDescriptor(utf8(selected))).pixmap(64, 64));
    info->setPlainText(QString::fromUtf8(writeJson(it->data)));
  };
  auto populate = [&] {
    list->clear();
    auto names = catalog.keys();
    names.sort(Qt::CaseInsensitive);
    for (const auto& key : names) {
      const auto it = catalog.constFind(key);
      if (it == catalog.cend()) {
        continue;
      }
      const auto& entry = *it;
      if (category->currentIndex() && entry.category != category->currentText())
        continue;
      if (!key.contains(filter->text(), Qt::CaseInsensitive) &&
          !entry.description.contains(filter->text(), Qt::CaseInsensitive))
        continue;
      auto* item = new QListWidgetItem(
          entry.description.isEmpty() ? key : key + " — " + entry.description,
          list);
      item->setData(Qt::UserRole, key);
    }
    if (list->count()) list->setCurrentRow(0);
  };
  QObject::connect(filter, &QLineEdit::textChanged, &dialog, populate);
  QObject::connect(category, &QComboBox::currentTextChanged, &dialog, populate);
  QObject::connect(list, &QListWidget::currentItemChanged, &dialog, update);
  QObject::connect(list, &QListWidget::itemDoubleClicked, &dialog, [&] {
    if (!browse) dialog.accept();
  });
  QObject::connect(box, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
  QObject::connect(box, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  populate();
  return dialog.exec() ? selection() : QString();
}
QString chooseImage(QWidget* parent, const Assets& assets,
                    const QString& current) {
  QDialog dialog(parent);
  dialog.setWindowTitle("Select Asset Image");
  dialog.resize(760, 500);
  auto* layout = new QVBoxLayout(&dialog);
  auto* filter = new QLineEdit;
  filter->setPlaceholderText("Filter asset images");
  layout->addWidget(filter);
  auto* row = new QHBoxLayout;
  layout->addLayout(row, 1);
  auto* list = new QListWidget;
  row->addWidget(list, 2);
  auto* right = new QVBoxLayout;
  row->addLayout(right, 1);
  auto* preview = new QLabel;
  preview->setAlignment(Qt::AlignCenter);
  right->addWidget(preview, 1);
  auto* path = new QLineEdit(current);
  right->addWidget(path);
  auto images = assets.images();
  auto populate = [&] {
    list->clear();
    for (const auto& image : images)
      if (image.contains(filter->text(), Qt::CaseInsensitive))
        list->addItem(image);
  };
  QObject::connect(filter, &QLineEdit::textChanged, &dialog, populate);
  QObject::connect(list, &QListWidget::currentItemChanged, &dialog,
                   [&](QListWidgetItem* item) {
                     if (!item) return;
                     path->setText(item->text());
                     auto image = assets.image(item->text());
                     if (image.width() > 250 || image.height() > 250)
                       image = image.scaled(250, 250, Qt::KeepAspectRatio);
                     preview->setPixmap(QPixmap::fromImage(image));
                   });
  QObject::connect(list, &QListWidget::itemDoubleClicked, &dialog,
                   &QDialog::accept);
  buttons(dialog, layout);
  populate();
  return dialog.exec() ? path->text() : QString();
}
void browseImages(QWidget* parent, const Assets& assets) {
  QDialog dialog(parent);
  dialog.setWindowTitle("Image Browser");
  dialog.resize(790, 540);
  auto* layout = new QVBoxLayout(&dialog);
  auto* search = new QLineEdit;
  search->setPlaceholderText("Search asset paths");
  layout->addWidget(search);
  auto* split = new QSplitter;
  layout->addWidget(split, 1);
  auto* list = new QListWidget;
  split->addWidget(list);
  auto* right = new QWidget;
  auto* view = new QVBoxLayout(right);
  auto* scroll = new QScrollArea;
  scroll->setWidgetResizable(true);
  auto* preview = new QLabel;
  preview->setAlignment(Qt::AlignCenter);
  scroll->setWidget(preview);
  view->addWidget(scroll, 1);
  auto* path = new QLineEdit;
  path->setReadOnly(true);
  view->addWidget(path);
  split->addWidget(right);
  split->setSizes({400, 390});
  auto all = assets.images();
  auto populate = [&] {
    list->clear();
    for (const auto& n : all)
      if (n.contains(search->text(), Qt::CaseInsensitive)) list->addItem(n);
  };
  QObject::connect(search, &QLineEdit::textChanged, &dialog, populate);
  QObject::connect(list, &QListWidget::currentItemChanged, &dialog,
                   [&](QListWidgetItem* item) {
                     if (!item) return;
                     path->setText(item->text());
                     auto image = assets.image(item->text());
                     preview->setPixmap(QPixmap::fromImage(image));
                   });
  auto* row = new QHBoxLayout;
  layout->addLayout(row);
  button("Copy asset path", row,
         [&] { QApplication::clipboard()->setText(path->text()); });
  button("Export image", row, [&] {
    if (path->text().isEmpty()) return;
    auto file = QFileDialog::getSaveFileName(&dialog, "Export image",
                                             QFileInfo(path->text()).fileName(),
                                             "PNG (*.png)");
    if (!file.isEmpty()) try {
        writeFile(file, assets.read(path->text()));
      } catch (const std::exception& e) {
        errorDialog(&dialog, e.what());
      }
  });
  button("Close", row, [&] { dialog.accept(); });
  populate();
  dialog.exec();
}
void showMods(QWidget* parent, const Assets& assets) {
  QDialog dialog(parent);
  dialog.setWindowTitle("Mods");
  dialog.resize(650, 350);
  auto* layout = new QVBoxLayout(&dialog);
  auto* list = new QListWidget;
  list->addItems(assets.mods);
  list->addItems(assets.errors);
  layout->addWidget(list);
  auto* row = new QHBoxLayout;
  layout->addLayout(row);
  button("Export list", row, [&] {
    auto file = QFileDialog::getSaveFileName(&dialog, "Export mods", "mods.txt",
                                             "Text (*.txt)");
    if (!file.isEmpty()) {
      try {
        auto entries = assets.mods;
        entries << assets.errors;
        writeFile(file, entries.join("\n").toUtf8());
      } catch (const std::exception& e) {
        errorDialog(&dialog, e.what());
      }
    }
  });
  button("Close", row, [&] { dialog.accept(); });
  dialog.exec();
}
}  // namespace ui
