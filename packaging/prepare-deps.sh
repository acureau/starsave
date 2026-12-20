#!/usr/bin/env bash
set -euo pipefail

# Prepare the nlohmann-json headers, CMake package and third-party licenses
# consumed by the Windows and macOS release builds.
dependency_dir=${1:-build-release/deps}
version=3.12.0
sha256=aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63
script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)

mkdir -p "$dependency_dir/include/nlohmann" \
    "$dependency_dir/share/cmake/nlohmann_json" \
    "$dependency_dir/licenses"
header="$dependency_dir/include/nlohmann/json.hpp"

if [ ! -f "$header" ] ||
    ! printf '%s  %s\n' "$sha256" "$header" | sha256sum -c - >/dev/null 2>&1; then
    tmp_file=$(mktemp)
    trap 'rm -f "$tmp_file"' EXIT
    curl -fLsS --retry 3 \
        "https://github.com/nlohmann/json/releases/download/v${version}/json.hpp" \
        -o "$tmp_file"
    printf '%s  %s\n' "$sha256" "$tmp_file" | sha256sum -c -
    mv "$tmp_file" "$header"
    trap - EXIT
fi

cat > "$dependency_dir/share/cmake/nlohmann_json/nlohmann_jsonConfig.cmake" <<'CMAKE'
if(NOT TARGET nlohmann_json::nlohmann_json)
  add_library(nlohmann_json::nlohmann_json INTERFACE IMPORTED)
  set_target_properties(nlohmann_json::nlohmann_json PROPERTIES
    INTERFACE_INCLUDE_DIRECTORIES "${CMAKE_CURRENT_LIST_DIR}/../../../include")
endif()
CMAKE

cp -a "$script_dir/licenses/." "$dependency_dir/licenses/"
