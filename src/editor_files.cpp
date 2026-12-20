#include <QDateTime>
#include <QDesktopServices>
#include <QStandardPaths>
#include <QUuid>
#include <QtWidgets>

#include "editor.hpp"
#include "ui/character_panel.hpp"
#include "ui/dialogs.hpp"

namespace {
QFileInfoList PlayerSiblingFiles(const QString& path) {
  const auto info = QFileInfo(path);
  const auto prefix = info.completeBaseName() + ".";
  QFileInfoList result;
  for (const auto& file :
       QDir(info.absolutePath()).entryInfoList(QDir::Files)) {
    if (file.fileName().startsWith(prefix)) {
      result << file;
    }
  }
  return result;
}
}  // namespace

QString Editor::playerFolder() const {
  return gamePath.isEmpty() ? QDir::homePath() : gamePath + "/storage/player";
}
QString Editor::backupFolder() const {
  return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
         "/backups";
}
void Editor::backupPlayer(const QString& path) {
  const auto base = QFileInfo(path).completeBaseName();
  const auto folder =
      backupFolder() + "/" + base + "/" +
      QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss-zzz") + "-" +
      QUuid::createUuid().toString(QUuid::Id128).left(6);
  if (!QDir().mkpath(folder)) {
    throw std::runtime_error("Unable to create backup folder");
  }
  for (const auto& file : PlayerSiblingFiles(path)) {
    if (file.fileName().endsWith(".starcheat.bak") ||
        file.fileName().endsWith(".starsave.bak")) {
      continue;
    }
    if (!QFile::copy(file.absoluteFilePath(), folder + "/" + file.fileName())) {
      throw std::runtime_error("Unable to copy player backup");
    }
  }
}
bool Editor::confirmUnsaved() {
  if (!isWindowModified()) return true;
  auto result = QMessageBox::question(
      this, "Unsaved changes", "Save changes to the current player?",
      QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
  if (result == QMessageBox::Cancel) return false;
  if (result == QMessageBox::Save) {
    saveCurrent();
    return !isWindowModified();
  }
  return true;
}
void Editor::closeEvent(QCloseEvent* event) {
  if (confirmUnsaved())
    event->accept();
  else
    event->ignore();
}
bool Editor::open(const QString& path) {
  try {
    auto bytes = readFile(path);
    auto next = Save::decode(bytes);
    next.path = path;
    bool recovered = false;
    if (!validPlayer(next.data)) {
      if (!settings.value("forceRead", false).toBool())
        throw std::runtime_error(
            "Unsupported player inventory format. Options → "
            "Preferences offers force read for recovery.");
      recovered =
          ui::editJson(this, "Recover Player JSON", next.data, validPlayer);
      if (!recovered) return false;
    }
    save = std::move(next);
    sourceSnapshot = bytes;
    loaded = true;
    panel->setEnabled(true);
    refresh();
    setWindowModified(recovered);
    statusBar()->showMessage("Opened " + path, 5000);
    if (settings.value("autoBackup", true).toBool()) {
      try {
        backupPlayer(path);
      } catch (const std::exception& e) {
        statusBar()->showMessage(
            "Opened player; backup failed: " + QString::fromUtf8(e.what()),
            10000);
      }
    }
    return true;
  } catch (const std::exception& e) {
    error(e.what());
    return false;
  }
}
void Editor::choosePlayer() {
  if (!confirmUnsaved()) return;
  QDialog dialog(this);
  dialog.setWindowTitle("Open Player");
  dialog.resize(510, 420);
  auto* layout = new QVBoxLayout(&dialog);
  layout->addWidget(new QLabel("Select a player or browse for a save file."));
  auto* list = new QListWidget;
  list->setIconSize(QSize(64, 64));
  layout->addWidget(list);
  auto* row = new QHBoxLayout;
  layout->addLayout(row);
  QString selected;
  auto selectedPath = [&] {
    return list->currentItem()
               ? list->currentItem()->data(Qt::UserRole).toString()
               : QString();
  };
  auto populate = [&] {
    list->clear();
    for (const auto& info :
         QDir(playerFolder())
             .entryInfoList({"*.player"}, QDir::Files, QDir::Time)) {
      try {
        auto player = Save::load(info.absoluteFilePath());
        auto identity = player.data["identity"];
        auto label = field(identity, "name") + " — " +
                     field(identity, "species") + "\n" + info.fileName();
        auto* item = new QListWidgetItem(
            QIcon(QPixmap::fromImage(assets.preview(player.data, true))), label,
            list);
        item->setData(Qt::UserRole, info.absoluteFilePath());
      } catch (...) {
        auto* item =
            new QListWidgetItem(info.fileName() + " (unreadable)", list);
        item->setData(Qt::UserRole, info.absoluteFilePath());
      }
    }
    if (list->count()) list->setCurrentRow(0);
  };
  ui::button("Refresh", row, populate);
  ui::button("Copy UUID", row, [&] {
    if (!selectedPath().isEmpty())
      QApplication::clipboard()->setText(
          QFileInfo(selectedPath()).completeBaseName());
  });
  ui::button("Backups", row, [&] {
    QDir().mkpath(backupFolder());
    QDesktopServices::openUrl(QUrl::fromLocalFile(backupFolder()));
  });
  ui::button("Trash Player", row, [&] {
    auto path = selectedPath();
    if (path.isEmpty()) return;
    if (loaded && QFileInfo(path).canonicalFilePath() ==
                      QFileInfo(save.path).canonicalFilePath()) {
      ui::errorDialog(&dialog, "Close the current player before trashing it.");
      return;
    }
    if (QMessageBox::question(
            &dialog, "Trash player",
            "Move the selected player's files to the desktop trash?") ==
        QMessageBox::Yes) {
      try {
        backupPlayer(path);
        for (const auto& sibling : PlayerSiblingFiles(path)) {
          if (!QFile::moveToTrash(sibling.absoluteFilePath())) {
            throw std::runtime_error("Unable to trash " +
                                     utf8(sibling.fileName()));
          }
        }
      } catch (const std::exception& e) {
        ui::errorDialog(&dialog, e.what());
      }
      populate();
    }
  });
  auto* bottom = new QHBoxLayout;
  layout->addLayout(bottom);
  ui::button("Browse…", bottom, [&] {
    auto path =
        QFileDialog::getOpenFileName(&dialog, "Open Player", playerFolder(),
                                     "Players (*.player);;All files (*)");
    if (!path.isEmpty()) {
      selected = path;
      dialog.accept();
    }
  });
  ui::button("Open", bottom, [&] {
    selected = selectedPath();
    if (!selected.isEmpty()) dialog.accept();
  });
  ui::button("Cancel", bottom, [&] { dialog.reject(); });
  connect(list, &QListWidget::itemDoubleClicked, &dialog, [&] {
    selected = selectedPath();
    dialog.accept();
  });
  populate();
  if (dialog.exec() && !selected.isEmpty()) open(selected);
}
void Editor::saveCurrent() {
  if (!loaded) return;
  try {
    // Commit the focused currency edit before serializing the document.
    character->commitFocusedCurrency();
    if (readFile(save.path) != sourceSnapshot) {
      if (QMessageBox::question(
              this, "Player changed on disk",
              "Starbound or another editor changed this player since it was "
              "opened. Overwrite the newer file?") != QMessageBox::Yes)
        return;
    }
    backupPlayer(save.path);
    save.store(save.path, true);
    sourceSnapshot = save.encode();
    setWindowModified(false);
    statusBar()->showMessage("Saved " + save.path, 5000);
  } catch (const std::exception& e) {
    error(e.what());
  }
}
void Editor::exportPlayer(bool json) {
  if (!loaded) return;
  auto path = QFileDialog::getSaveFileName(
      this, "Export Player",
      QFileInfo(save.path).completeBaseName() + (json ? ".json" : ".player"),
      json ? "JSON (*.json)" : "Player (*.player)");
  if (path.isEmpty()) return;
  try {
    if (QFileInfo(path).exists() &&
        QFileInfo(path).canonicalFilePath() ==
            QFileInfo(save.path).canonicalFilePath()) {
      if (json)
        throw std::runtime_error(
            "Choose a separate destination for the JSON export.");
      saveCurrent();
      return;
    }
    if (json)
      writeFile(path, writeJson(save.data));
    else
      save.store(path, false);
    statusBar()->showMessage("Exported " + path, 5000);
  } catch (const std::exception& e) {
    error(e.what());
  }
}
void Editor::importPlayer(bool json) {
  if (!loaded) return;
  auto path = QFileDialog::getOpenFileName(
      this, "Import Player", playerFolder(),
      json ? "JSON (*.json)" : "Player (*.player)");
  if (path.isEmpty()) return;
  try {
    auto candidate = json ? readJson(readFile(path)) : Save::load(path).data;
    if (candidate.is_object() && !candidate.contains("identity")) {
      if (candidate.contains("content") &&
          field(candidate, "id") == "PlayerEntity")
        candidate = Json(candidate["content"]);
      else if (candidate.contains("data"))
        candidate = Json(candidate["data"]);
    }
    if (json) {
      if (!candidate.is_object())
        throw std::runtime_error("Player JSON must be an object");
      auto merged = save.data;
      merged.update(candidate);
      candidate = std::move(merged);
    }
    if (!validPlayer(candidate))
      throw std::runtime_error("Unsupported player JSON");
    candidate["uuid"] = save.data["uuid"];
    save.data = std::move(candidate);
    changed();
    refresh();
  } catch (const std::exception& e) {
    error(e.what());
  }
}
