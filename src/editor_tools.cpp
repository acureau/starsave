#include <QDesktopServices>
#include <QProcess>
#include <QtWidgets>

#include "editor.hpp"
#include "game_discovery.hpp"
#include "ui/dialogs.hpp"
#include "ui/widgets.hpp"

void Editor::loadAssets(const QString& path) {
  QApplication::setOverrideCursor(Qt::WaitCursor);
  statusBar()->showMessage("Indexing Starbound assets…");
  QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
  try {
    Assets next;
    next.load(path);
    assets = std::move(next);
    gamePath = path;
    settings.setValue("gamePath", path);
    statusBar()->showMessage(QString("%1 assets • %2 items • %3")
                                 .arg(assets.count())
                                 .arg(assets.items.size())
                                 .arg(path));
  } catch (const std::exception& e) {
    error(e.what());
  }
  QApplication::restoreOverrideCursor();
  if (loaded) refresh();
}
void Editor::preferences() {
  QDialog dialog(this);
  dialog.setWindowTitle("Preferences");
  auto* layout = new QVBoxLayout(&dialog);
  auto* form = new QFormLayout;
  layout->addLayout(form);
  auto* row = new QHBoxLayout;
  auto* path = new QLineEdit(gamePath);
  row->addWidget(path);
  ui::button("Browse…", row, [&] {
    auto folder = QFileDialog::getExistingDirectory(&dialog, "Starbound folder",
                                                    path->text());
    if (!folder.isEmpty()) path->setText(folder);
  });
  form->addRow("Starbound folder", row);
  form->addRow("Assets indexed", new QLabel(QString::number(assets.count())));
  ui::button("Auto-detect Steam", layout,
             [&] { path->setText(discoverGame()); });
  ui::button("Rebuild asset index", layout, [&] { loadAssets(path->text()); });
  auto* theme = new QComboBox;
  theme->addItems({"System", "Light", "Dark"});
  theme->setCurrentText(settings.value("theme", "Dark").toString());
  form->addRow("Theme", theme);
  auto* autoBackup = new QCheckBox("Back up player files when opened");
  autoBackup->setChecked(settings.value("autoBackup", true).toBool());
  form->addRow(autoBackup);
  auto* forceRead =
      new QCheckBox("Force read incompatible player files for JSON recovery");
  forceRead->setChecked(settings.value("forceRead", false).toBool());
  form->addRow(forceRead);
  ui::buttons(dialog, layout);
  if (dialog.exec()) {
    if (path->text() != gamePath) loadAssets(path->text());
    settings.setValue("theme", theme->currentText());
    settings.setValue("autoBackup", autoBackup->isChecked());
    settings.setValue("forceRead", forceRead->isChecked());
    ui::ApplyTheme(theme->currentText());
  }
}
void Editor::unpack() {
  if (gamePath.isEmpty()) return;
  auto executable = gameUtility(gamePath, "asset_unpacker");
  if (executable.isEmpty()) {
    error("The native Starbound asset_unpacker was not found.");
    return;
  }
  auto folder = QFileDialog::getExistingDirectory(this, "Unpack game assets to",
                                                  QDir::homePath());
  if (folder.isEmpty()) return;
  if (!QDir(folder)
           .entryList(QDir::AllEntries | QDir::NoDotAndDotDot)
           .isEmpty() &&
      QMessageBox::question(this, "Unpack assets",
                            "The selected folder is not empty. Continue?") !=
          QMessageBox::Yes)
    return;
  auto* process = new QProcess(this);
  process->setWorkingDirectory(QFileInfo(executable).absolutePath());
  auto* progress =
      new QProgressDialog("Unpacking game assets…", "Cancel", 0, 0, this);
  progress->setWindowModality(Qt::WindowModal);
  progress->setAutoClose(false);
  connect(progress, &QProgressDialog::canceled, process, &QProcess::kill);
  connect(
      process, &QProcess::finished, this,
      [this, process, progress, folder](int code, QProcess::ExitStatus status) {
        progress->deleteLater();
        if (code == 0 && status == QProcess::NormalExit) {
          statusBar()->showMessage("Unpacked assets to " + folder);
          QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
        } else if (progress->wasCanceled()) {
          statusBar()->showMessage("Asset unpacking canceled", 5000);
        } else {
          error("Asset unpacking failed.");
        }
        process->deleteLater();
      });
  connect(process, &QProcess::errorOccurred, this,
          [this, progress, process](QProcess::ProcessError errorCode) {
            if (errorCode == QProcess::FailedToStart) {
              process->disconnect(this);
              progress->deleteLater();
              error(process->errorString());
              process->deleteLater();
            }
          });
  process->start(executable, {gamePath + "/assets/packed.pak", folder});
  progress->show();
}
