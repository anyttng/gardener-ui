# Gardener UI

A Skyrim SE/AE mod that replaces the vanilla planting menu of Hearthfire and Creation Club Farming planters with a gardener's inventory.

## Features

Planned, none built yet:

- A menu that shows only what can be planted: categories on the left, item tiles on the right, search on top.
- One choice plants one item and closes the menu.
- Favorites, recent plants, sorting and quick replanting of the last choice.
- Planting several nearby planters at once.
- Plants and categories added by other mods.

## Requirements

- SKSE64
- Address Library for SKSE Plugins
- Prisma UI

## Building on Linux

The build needs clang 22, CMake 3.25, Ninja and a toolchain folder, `../toolchain` or the path in `SKYRIM_TOOLCHAIN`, that holds:

- `bin/lld-link`: the LLVM linker, or none when it is already on `PATH`
- `vcpkg/`: a full clone of vcpkg, bootstrapped
- `sysroot/`: the Windows SDK, downloaded by [xwin](https://github.com/Jake-Shadle/xwin) 0.10.0:

```
xwin --accept-license --manifest-version 18 splat --output sysroot --use-winsysroot-style --preserve-ms-arch-notation
```

Then:

```
cmake --preset linux
cmake --build --preset linux
```

To put the plugin and its pages into a mod folder:

```
cmake --install build --prefix "<mod folder>"
```

## Translating

Copy `Interface/Translations/GardenerUI_ENGLISH.txt` to `GardenerUI_<LANGUAGE>.txt`, where `<LANGUAGE>` is the value of `sLanguage` in `Skyrim.ini`, and translate the text after the tab in each line. UTF-16 and UTF-8 both work, and a line that is left out stays English. Plant names come from the game.

## License

[GPL-3.0](LICENSE)
