#pragma once
#include "json_utils.hpp"

class Reader {
 public:
  explicit Reader(const QByteArray& bytes) : bytes(bytes) {}
  qsizetype pos = 0;
  QByteArray take(qsizetype length);
  quint8 byte();
  quint64 vu();
  quint64 big64();
  std::string string();
  Json variant(int depth = 0);
  Json map(int depth = 0);

 private:
  const QByteArray& bytes;
};

struct Save {
  QString path;
  std::string entityName;
  QByteArray version;
  Json data;
  QByteArray tail;
  static Save load(const QString& path);
  static Save decode(const QByteArray& bytes);
  QByteArray encode() const;
  void store(const QString& destination, bool backup) const;
};

bool validPlayer(const Json& player);
