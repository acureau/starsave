#pragma once
#include "json_utils.hpp"

namespace asset_detail {
QString Resolve(QString path, const QString& relativeTo);
Json BuilderConfig(const Json& data);
}  // namespace asset_detail
