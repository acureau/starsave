# Starsave

A cross-platform save editor for Starbound 1.4.4 based on [@wizzomafizzo](https://github.com/wizzomafizzo)'s Starcheat and [@gen3vra](https://github.com/gen3vra)'s updated patch.

*I am not afiliated in any way with Starbound, Chucklefish, or Starcheat. I will not maintain this software unless you create an issue.*

<p align="center">
  <img src="resources/screenshot.png" alt="Starsave screenshot" width="960">
</p>

## Features

- Edit character identity, stats, currencies, description and species, with a live sprite preview.
- Manage equipment, cosmetics, essentials, inventory bags, action bar, sorting and item parameters.
- Search item and image browsers, edit raw JSON, and import or export items and players.
- Manage appearance, blueprints, techs, quests, ship upgrades, AI missions and mods.
- Create automatic backups and unpack game assets with Starbound's native tools.

Saving is atomic and writes a sibling `.starsave.bak` plus dated backups in the XDG data folder. Close Starbound before editing a live player.

## Test

```sh
ctest --test-dir build --output-on-failure
```

## Build release packages

Prepare dependencies:

```sh
./packaging/prepare-deps.sh build-release/deps
```

### Linux (x86-64, Qt 6.2)

```sh
docker build -t starsave-linux packaging/linux
docker run --rm --user "$(id -u):$(id -g)" \
    -v "$PWD:/source:ro" \
    -v "$PWD/build-release/linux:/work" \
    -v "$PWD/releases:/release" -w /work \
    starsave-linux \
    bash /source/packaging/linux/build-appimage.sh /source /work /release 1.0
```

### Windows (x86-64, Qt 6.5)

```sh
docker build -t starsave-windows packaging/windows
docker run --rm \
    -v "$PWD:/source:ro" \
    -v "$PWD/build-release/windows:/work" \
    -v "$PWD/build-release/deps:/deps:ro" \
    -v "$PWD/releases:/release" -w /work \
    starsave-windows \
    bash /source/packaging/windows/build.sh /source /work /deps /release 1.0
```

### macOS (Universal, Qt 6.8)

```sh
docker build -t starsave-macos packaging/macos
docker run --rm --user "$(id -u):$(id -g)" \
    -v "$PWD:/source:ro" \
    -v "$PWD/build-release/macos:/work" \
    -v "$PWD/build-release/deps:/deps:ro" \
    -v "$PWD/releases:/release" -w /work \
    starsave-macos \
    bash /source/packaging/macos/build.sh /source /work /deps /release 1.0
```

Packages are written to `releases/`. Change the final argument to set the version.