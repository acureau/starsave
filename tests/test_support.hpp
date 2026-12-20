#pragma once
#include <QList>
#include <stdexcept>

#include "save.hpp"

namespace test {
inline void require(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}
template <class F>
void rejects(F function, const char* message) {
  try {
    function();
  } catch (const std::exception&) {
    return;
  }
  throw std::runtime_error(message);
}

Json player();
Save fixture();
QList<QPair<QString, Save>> playerFixtures();
void writeFixtures(const QString& directory);
void makePack(const QString& path);
QString mockGame(const QString& directory);

void codecTests(const QString& directory);
void inventoryTests();
void discoveryTests(const QString& directory);
void assetTests(const QString& game, const QString& directory);
void uiTests(const QString& game);
void fixtureUiTests(const QString& game, const QString& directory);
void installedGameTests(const QString& directory);
}  // namespace test
