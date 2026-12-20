#pragma once
#include <functional>

#include "assets.hpp"

class QDialog;
class QLayout;
class QPushButton;
class QVBoxLayout;
class QWidget;

namespace ui {
QPushButton* button(const QString& label, QLayout* layout,
                    const std::function<void()>& fn);
void buttons(QDialog& dialog, QVBoxLayout* layout);
void errorDialog(QWidget* parent, const QString& message);
bool editJson(QWidget* parent, const QString& title, Json& value,
              std::function<bool(const Json&)> validate = {});
bool editList(QWidget* parent, const QString& title, Json& value);
QString displayName(const Assets& assets, const Json& item);
QStringList jsonNames(const Json& list);

QString chooseAsset(QWidget* parent, const QHash<QString, AssetInfo>& catalog,
                    const Assets& assets, const QString& title,
                    bool browse = false);
QString chooseImage(QWidget* parent, const Assets& assets,
                    const QString& current);
void browseImages(QWidget* parent, const Assets& assets);
void showMods(QWidget* parent, const Assets& assets);

// Each editor commits its changes only when the user accepts the dialog.
bool editItem(QWidget* parent, const Assets& assets, Json& item, bool raw,
              bool importing);
bool editAppearance(QWidget* parent, const Assets& assets, Json& player,
                    bool armor, const QColor& background);
bool editBlueprints(QWidget* parent, const Assets& assets, Json& player);
bool editTechs(QWidget* parent, const Assets& assets, Json& player);
bool editQuests(QWidget* parent, Json& player);
bool editShip(QWidget* parent, Json& player);
bool editSaveFields(QWidget* parent, Json& player);
}  // namespace ui
