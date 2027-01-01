# Gardener UI

A Skyrim SE/AE mod that replaces the vanilla planting menu of Hearthfire and Creation Club Farming planters with a gardener's inventory.

## Features

- The menu shows only what the planter accepts and you carry, with pictures, counts, categories and search.
- One choice plants one item and closes the menu: no quantity prompt and no message boxes.
- Favorites, recent plants and sorting, kept in the save.
- Shift and the activation key plant the last choice without the menu.
- A planted planter says "Dig up" and is dug up with one key press; a plant that has not grown yet comes back to you.
- Plants added by other mods appear by themselves.
- A theme that matches [Vel'dun UI](https://www.nexusmods.com/skyrimspecialedition/mods/176230), and translations by adding a text file.

The mod has no plugin file (ESP) and changes no scripts.

## Requirements

Tested on Skyrim 1.7.104. Each of these has to be the version for your game:

- [SKSE64](https://www.nexusmods.com/skyrimspecialedition/mods/30379)
- [Address Library for SKSE Plugins](https://www.nexusmods.com/skyrimspecialedition/mods/32444)
- [Media Keys Fix SKSE](https://www.nexusmods.com/skyrimspecialedition/mods/92948)
- [Prisma UI](https://www.nexusmods.com/skyrimspecialedition/mods/148718) 1.5.1 or newer
- [Microsoft Visual C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe) (x64), up to date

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

## Plants and categories of other mods

Plants: a mod adds its item to the form list `flPlanterPlantableItem` of `HearthFires.esm` and the plant to `flPlanterPlantedFlora`, as for the vanilla planters. The menu shows the item with a picture of its model; no patch is needed.

Categories: a plant is placed by the words of its name, then of its model's file and folders, and goes to Other when none fits. To place it yourself, ship a file of your own, `SKSE/Plugins/GardenerUI/<your mod>.json`:

```json
{
  "categories": [
    { "id": "crystals", "name": "Crystals", "icon": "other", "words": ["crystal", "geode"] },
    { "id": "herbs", "words": ["saltrice"] }
  ],
  "plants": { "YourMod.esp|800": "crystals" }
}
```

- A new category needs an `id` and a `name`; the name may be a key of a translation file. One that exists is extended by its `id`.
- Icons: `carrot`, `grain`, `flower`, `herb`, `mushroom`, `berry`, `tree`, `other`.
- A plant is written as its plugin and its form ID without the load order part.
- A mistake in a file is written to `GardenerUI.log`, and the rest of the files still count.

## Themes

`sTheme` in `SKSE/Plugins/GardenerUI.ini` chooses the look of the menu: `default`, `veldun` for [Vel'dun UI](https://www.nexusmods.com/skyrimspecialedition/mods/176230), or `auto`, which takes `veldun` when Vel'dun UI is installed.

## Translating

Copy `Interface/Translations/GardenerUI_ENGLISH.txt` to `GardenerUI_<LANGUAGE>.txt`, where `<LANGUAGE>` is the value of `sLanguage` in `Skyrim.ini`, and translate the text after the tab in each line. UTF-16 and UTF-8 both work, and a line that is left out stays English. Plant names come from the game.

## License

[GPL-3.0](LICENSE)
