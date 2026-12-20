#!/usr/bin/env bash
set -euo pipefail

source_dir=${1:?source directory required}
work_dir=${2:?build directory required}
output_dir=${3:?release directory required}
version=${4:?version required}
appdir="$work_dir/Starsave.AppDir"
name="Starsave-${version}-linux-x86_64"
rm -rf "$appdir" "$work_dir/archive"
rm -f "$output_dir/$name.AppImage" "$output_dir/$name.zip"
mkdir -p "$output_dir"

cmake -S "$source_dir" -B "$work_dir/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
cmake --build "$work_dir/build" --parallel "${BUILD_JOBS:-4}"
DESTDIR="$appdir" cmake --install "$work_dir/build" --strip
install -Dm644 "$source_dir/packaging/linux/starsave.desktop" "$appdir/usr/share/applications/starsave.desktop"
install -Dm644 "$source_dir/LICENSE" "$appdir/usr/share/licenses/starsave/LICENSE"

licenses="$appdir/usr/share/licenses/starsave"
install -Dm644 /usr/share/common-licenses/LGPL-3 "$licenses/LGPL-3.0.txt"
install -Dm644 /usr/share/common-licenses/GPL-3 "$licenses/GPL-3.0.txt"
install -Dm644 /usr/share/doc/libqt6core6/copyright "$licenses/qt6-base.txt"
install -Dm644 /usr/share/doc/nlohmann-json3-dev/copyright "$licenses/nlohmann-json.txt"

export QMAKE=/usr/bin/qmake6
export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so;libqwayland-egl.so;libqwayland-generic.so"
export APPIMAGE_EXTRACT_AND_RUN=1
export VERSION="$version"
export ARCH=x86_64
export OUTPUT="$output_dir/$name.AppImage"
linuxdeploy-x86_64.AppImage --appdir "$appdir" --plugin qt --output appimage

# Exercise the bundled runtime and the save codec without requiring a display.
QT_QPA_PLATFORM=offscreen "$OUTPUT" --version
QT_QPA_PLATFORM=offscreen "$OUTPUT" --roundtrip "$source_dir/tests/fixtures/stocked-engineer.player"
mkdir -p "$work_dir/archive/licenses"
cp "$source_dir/LICENSE" "$work_dir/archive/LICENSE"
cp -a "$licenses/." "$work_dir/archive/licenses/"
(cd "$work_dir/archive" && zip -r "$output_dir/$name.zip" LICENSE licenses)
(cd "$output_dir" && zip "$name.zip" "$name.AppImage")
