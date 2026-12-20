#pragma once
#include <QtTest/QTest>
#include <QtWidgets>
#include <iostream>

#include "editor.hpp"
#include "test_support.hpp"

namespace test {
QPushButton* findButton(QWidget* widget, const QString& text);
QAction* findAction(QWidget* widget, const QString& text);
void capture(QWidget* widget, const QString& name);
void chooseFile(const QString& path);
void answerQuestion(QMessageBox::StandardButton answer = QMessageBox::Yes);
template <class F>
void modal(F callback) {
  QTimer::singleShot(0, [callback] {
    auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
    if (!dialog) qFatal("Expected an active modal dialog");
    try {
      capture(dialog, dialog->windowTitle());
      callback(dialog);
    } catch (const std::exception& e) {
      std::cerr << "UI failure: " << e.what() << "\n";
      qFatal("%s", e.what());
    }
    dialog->accept();
  });
}
}  // namespace test
