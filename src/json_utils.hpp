#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>
#include <nlohmann/json.hpp>

using Json = nlohmann::ordered_json;
using Pointer = Json::json_pointer;

QString field(const Json& object, const char* key);
QString str(const Json& value);
std::string utf8(const QString& value);
Json readJson(const QByteArray& bytes);
QByteArray writeJson(const Json& value);
QByteArray readFile(const QString& path);
void writeFile(const QString& path, const QByteArray& bytes);
const Json* Find(const Json& data, const QString& path);
Json Get(const Json& data, const QString& path);
QString PointerPart(QString key);
QString DecodePointerPart(QString key);
bool Representable(const Json& value);
