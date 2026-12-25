# ImmersiveHUD SKSE (1.7.x build)

Fork of [Fuzzlesz/ImmersiveHUD-SKSE](https://github.com/Fuzzlesz/ImmersiveHUD-SKSE) (ImmersiveHUD SKSE, [Nexus 166799](https://www.nexusmods.com/skyrimspecialedition/mods/166799)) by Fuzzlesz. MIT licence, original copyright kept.

**This fork only exists until the original author updates theirs.** Once the original supports Skyrim 1.7.x and fixes the items below, use the original.

## What this fork changes (3.3.1)
- **Settings in SKSE Menu Framework** (3.3.0): General, HUD Elements, Widgets and Survival Bars pages. They write the same settings file as the MCM, which still works.
- **Highlight box** (3.3.1): hovering a setting on the HUD Elements or Widgets pages draws a yellow box around that element on screen.
- **Keep the game's health, magicka and stamina bars hidden** (3.3.0): one checkbox on HUD Elements, for HUDs that show their own (for example TrueHUD). Every mode except Hidden forces the game's bars visible.
- **Survival bars** (3.3.0): Frostfall 2026 4.5.2+ and Last Seed 2026 1.4.25+ ask ImmersiveHUD when to show their bars. They start as Ignored. This link is not yet tested in game.
- **Skyrim 1.7.x (1.7.104) support.** Built on alandtse's CommonLibSSE-NG so one DLL loads on 1.6.1170 and 1.7.x. The hooks are vtable-only, so no offsets changed.
- **Breakable Equipment System widget** (reported on Nexus): widgets that load straight into a SkyUI `WidgetContainer` slot, as `bes_textwidget` does, were never discovered, so they were missing from the MCM Widgets page and stayed visible when the HUD was toggled. They are now discovered and controlled.
- **MCM "broken JSON" / "Error loading config" / `{"pages": []}`** (reported on Nexus): when `config.json` could not be parsed the plugin wrote an empty page list that never recovered. It now restores the General page from the new `config.default.json`, or leaves the file alone if that is missing. The `$schema` key is removed from the generated config (older MCM Helper builds report "Invalid key: $schema").
- **Dump HUD crash** (3.2.6): switching on *Dump HUD structure* and pressing the HUD key could crash the game while the dump read the Quest menu's item list. The dump now skips a node the engine faults on and says so in `ImmersiveHUD.log`, instead of ending the game. It is a diagnostic toggle; leave it off in normal play.

Not changed: the red overlay in the Quest menu (Quest Journal mod + Skyrim Souls) and the crash when opening containers have no known cause yet (no crash log of it exists).

## Install
Install the original mod first, then put `SKSE/Plugins/ImmersiveHUD.dll` and the two files in `MCM/Config/ImmersiveHUD/` from this download over the original ones. Your settings stay as they are.

## Building
The 1.7.x DLL is built from `ng.cmake` (alandtse CommonLibSSE-NG, `IHUD_NG`). The sections below are the original project's build notes.

## Requirements
* [CMake](https://cmake.org/)
	* Add this to your `PATH`
* [PowerShell](https://github.com/PowerShell/PowerShell/releases/latest)
* [Vcpkg](https://github.com/microsoft/vcpkg)
	* Add the environment variable `VCPKG_ROOT` with the value as the path to the folder containing vcpkg
* [Visual Studio Community 2022](https://visualstudio.microsoft.com/)
	* Desktop development with C++
* [CommonLibSSE](https://github.com/powerof3/CommonLibSSE/tree/dev)
	* You need to build from the powerof3/dev branch
	* Add this as as an environment variable `CommonLibSSEPath`

## Register Visual Studio as a Generator
* Open `x64 Native Tools Command Prompt`
* Run `cmake`
* Close the cmd window

## Building
```
git clone https://github.com/Fuzzlesz/ImmersiveHUD-SKSE.git
cd ImmersiveHUD-SKSE
# pull commonlib /extern to override the path settings
git submodule init
# to update submodules to checked in build
git submodule update
```

### SSE
```
cmake --preset vs2022-windows-vcpkg-se
cmake --build build --config Release
```
### AE
```
cmake --preset vs2022-windows-vcpkg-ae
cmake --build buildae --config Release
```
## License
The source files are MIT licensed (original copyright fuzzles, `LICENSE-MIT.txt`). The compiled `ImmersiveHUD.dll` is built with alandtse's CommonLibSSE-NG (GPL-3.0 with a modding exception) and is therefore distributed under the **GNU General Public License, version 3 or later** (`LICENSE`). See `NOTICE.txt`. The source of every release is this repository at the release tag.
