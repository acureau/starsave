#!/usr/bin/env bash
set -euo pipefail

# Run in packaging/windows/Dockerfile (based on stateoftheartio/qt6:6.5-mingw-aqt).
# CMake and MinGW run under Wine.
source_dir=${1:?source directory required}
work_dir=${2:?build directory required}
dependency_dir=${3:?dependency directory required}
output_dir=${4:?release directory required}
version=${5:?version required}
name="Starsave-${version}-windows-x86_64"

# The toolchain uses Windows paths through Wine's Z: drive.
qt-cmake -S "Z:$source_dir" -B "Z:$work_dir/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    "-Dnlohmann_json_DIR=Z:$dependency_dir/share/cmake/nlohmann_json"
cmake --build "Z:$work_dir/build" --parallel "${BUILD_JOBS:-4}"

stage="$work_dir/Starsave"
rm -rf "$stage"
mkdir -p "$stage"
cp "$work_dir/build/Starsave.exe" "$stage/"
# Use the target Qt directory from CMake. The Qt package's windeployqt
# cannot resolve the plugin path under this Wine toolchain.
qt_cmake_dir=$(sed -n 's/^Qt6_DIR:PATH=//p' "$work_dir/build/CMakeCache.txt" | tr -d '\r')
compiler_exe=$(sed -n 's/^CMAKE_CXX_COMPILER:FILEPATH=//p' "$work_dir/build/CMakeCache.txt" | tr -d '\r')
qt_dir=$(wine winepath -u "${qt_cmake_dir%/lib/cmake/Qt6}")
compiler_dir=$(wine winepath -u "${compiler_exe%/*}")
python3 "$source_dir/packaging/windows/deploy.py" "$stage" "$qt_dir" "$compiler_dir"
cp "$source_dir/LICENSE" "$stage/LICENSE"
mkdir -p "$stage/licenses"
cp -a "$dependency_dir/licenses/." "$stage/licenses/"

# Verify the Windows executable with the deployed DLLs in a Wine prefix.
# Wine 5 in the toolchain image lacks Windows 10's dcomp.dll, which Qt6Gui
# imports; run the native smoke test when Wine provides it.
if [ -f "$HOME/.wine/drive_c/windows/system32/dcomp.dll" ]; then
    QT_QPA_PLATFORM=offscreen wine "Z:$stage/Starsave.exe" --roundtrip "Z:$source_dir/tests/fixtures/stocked-engineer.player"
else
    echo "Skipping Wine smoke test: dcomp.dll is not available in this Wine prefix"
    # At least verify every bundled executable and DLL has its non-system imports.
    python3 "$source_dir/packaging/windows/deploy.py" --verify "$stage"
fi

mkdir -p "$output_dir"
rm -f "$output_dir/$name.zip"
(cd "$stage" && zip -qr "$output_dir/$name.zip" .)
