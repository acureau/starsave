#include "ui_test_support.hpp"

namespace test {
QPushButton* findButton(QWidget* widget, const QString& text) {
  for (auto* button : widget->findChildren<QPushButton*>())
    if (button->text() == text || button->objectName() == text) return button;
  throw std::runtime_error("Button not found: " + utf8(text));
}
QAction* findAction(QWidget* widget, const QString& text) {
  for (auto* action : widget->findChildren<QAction*>())
    if (action->text() == text) return action;
  throw std::runtime_error("Action not found: " + utf8(text));
}
void capture(QWidget* widget, const QString& name) {
  const auto directory = qEnvironmentVariable("STARSAVE_SCREENSHOTS");
  if (directory.isEmpty()) return;
  static int sequence = 0;
  QDir().mkpath(directory);
  widget->grab().save(directory + "/" + QString::number(++sequence) + "-" +
                      name + ".png");
}
void chooseFile(const QString& path) {
  QTimer::singleShot(0, [path] {
    auto* dialog =
        qobject_cast<QFileDialog*>(QApplication::activeModalWidget());
    if (!dialog) qFatal("Expected file dialog");
    dialog->selectFile(path);
    QMetaObject::invokeMethod(dialog, "accept", Qt::DirectConnection);
  });
}
void answerQuestion(QMessageBox::StandardButton answer) {
  QTimer::singleShot(0, [answer] {
    auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
    if (!box) qFatal("Expected message box");
    auto* button = box->button(answer);
    if (!button) qFatal("Expected message box button");
    button->click();
  });
}
}  // namespace test
