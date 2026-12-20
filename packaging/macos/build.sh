#!/usr/bin/env bash
set -euo pipefail

# Run in packaging/macos/Dockerfile (based on stateoftheartio/qt6:6.8-macos-aqt),
# which provides OSXCross, Qt, macdeployqt, and rcodesign.
source_dir=${1:?source directory required}
work_dir=${2:?build directory required}
dependency_dir=${3:?dependency directory required}
output_dir=${4:?release directory required}
version=${5:?version required}
name="Starsave-${version}-macos-universal"

for architecture in x86_64 aarch64; do
    build_dir="$work_dir/build-$architecture"
    BUILD_ARCH="$architecture" qt-cmake -S "$source_dir" -B "$build_dir" -G Ninja \
        -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
        "-Dnlohmann_json_DIR=$dependency_dir/share/cmake/nlohmann_json"
    cmake --build "$build_dir" --parallel "${BUILD_JOBS:-4}"
done

stage="$work_dir/Starsave"
rm -rf "$stage"
mkdir -p "$stage"
cp -a "$work_dir/build-x86_64/Starsave.app" "$stage/"
lipo -create "$work_dir/build-x86_64/Starsave.app/Contents/MacOS/Starsave" \
    "$work_dir/build-aarch64/Starsave.app/Contents/MacOS/Starsave" \
    -output "$stage/Starsave.app/Contents/MacOS/Starsave"
macdeployqt "$stage/Starsave.app" -verbose=1
# Apple Silicon requires signed code; ad-hoc signing is enough for local use.
rcodesign sign "$stage/Starsave.app"
rcodesign print-signature-info "$stage/Starsave.app/Contents/MacOS/Starsave" >/dev/null
cp "$source_dir/LICENSE" "$stage/LICENSE"
mkdir -p "$stage/licenses"
cp -a "$dependency_dir/licenses/." "$stage/licenses/"

mkdir -p "$output_dir"
rm -f "$output_dir/$name.zip"
(cd "$stage" && zip -qry "$output_dir/$name.zip" .)
