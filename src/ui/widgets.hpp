#pragma once
#include <QMenu>
#include <QPixmap>
#include <QPushButton>
#include <functional>

class QLabel;

namespace ui {
void ApplyTheme(const QString& theme);
void SetPreviewBackground(QLabel* label, const QColor& color);

class GlyphButton : public QPushButton {
 public:
  explicit GlyphButton(const QString& resource, const QString& text = {});

 protected:
  void changeEvent(QEvent* event) override;

 private:
  QPixmap glyph;
  void updateIcon();
};

// Invoke commands after the popup closes so nested dialogs acquire focus
// from their owning window.
class ContextMenu : public QMenu {
 public:
  using QMenu::QMenu;
  QAction* addCommand(const QString& label, std::function<void()> command);
  void run(const QPoint& point);

 private:
  QHash<QAction*, std::function<void()>> commands;
};
}  // namespace ui
