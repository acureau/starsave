#include "ui/widgets.hpp"

#include <QApplication>
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QStyle>

namespace ui {
namespace {
QPalette DarkPalette() {
  QPalette palette;
  palette.setColor(QPalette::Window, QColor("#292d33"));
  palette.setColor(QPalette::WindowText, QColor("#eef0f3"));
  palette.setColor(QPalette::Base, QColor("#1e2227"));
  palette.setColor(QPalette::AlternateBase, QColor("#30363e"));
  palette.setColor(QPalette::Text, QColor("#eef0f3"));
  palette.setColor(QPalette::Button, QColor("#363d46"));
  palette.setColor(QPalette::ButtonText, QColor("#eef0f3"));
  palette.setColor(QPalette::Highlight, QColor("#366aa4"));
  palette.setColor(QPalette::HighlightedText, Qt::white);
  palette.setColor(QPalette::ToolTipBase, QColor("#363d46"));
  palette.setColor(QPalette::ToolTipText, Qt::white);
  palette.setColor(QPalette::Mid, QColor("#494f58"));
  palette.setColor(QPalette::Midlight, QColor("#4c535d"));
  palette.setColor(QPalette::Light, QColor("#626b77"));
  palette.setColor(QPalette::Dark, QColor("#181b20"));
  palette.setColor(QPalette::PlaceholderText, QColor("#a4abb5"));
  palette.setColor(QPalette::Link, QColor("#8dc4ff"));
  for (auto role :
       {QPalette::Text, QPalette::WindowText, QPalette::ButtonText}) {
    palette.setColor(QPalette::Disabled, role, QColor("#858c96"));
  }
  return palette;
}
}  // namespace

void ApplyTheme(const QString& theme) {
  static const QPalette systemPalette = QApplication::palette();
  if (theme == "Dark") {
    QApplication::setPalette(DarkPalette());
  } else if (theme == "Light") {
    QApplication::setPalette(QApplication::style()->standardPalette());
  } else {
    QApplication::setPalette(systemPalette);
  }
}

GlyphButton::GlyphButton(const QString& resource, const QString& text)
    : QPushButton(text), glyph(resource) {
  updateIcon();
}
void GlyphButton::changeEvent(QEvent* event) {
  QPushButton::changeEvent(event);
  if (event->type() == QEvent::PaletteChange ||
      event->type() == QEvent::EnabledChange)
    updateIcon();
}
void GlyphButton::updateIcon() {
  if (glyph.isNull()) return;
  auto pixmap = glyph;
  QPainter painter(&pixmap);
  painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
  painter.fillRect(pixmap.rect(),
                   palette().color(QPalette::Active, QPalette::ButtonText));
  painter.end();
  setIcon(QIcon(pixmap));
}
QAction* ContextMenu::addCommand(const QString& label,
                                 std::function<void()> command) {
  auto* action = addAction(label);
  commands.insert(action, std::move(command));
  return action;
}
void ContextMenu::run(const QPoint& point) {
  if (auto* action = exec(point); commands.contains(action))
    commands.value(action)();
}
void SetPreviewBackground(QLabel* label, const QColor& color) {
  label->setStyleSheet("background-color: " + color.name() +
                       "; border: 1px solid palette(mid);");
}
}  // namespace ui
