#pragma once
#include <QString>
#include <QStringList>

QString discoverGame();
QStringList steamLibraries();

QString gameUtility(const QString& game, const QString& name);
