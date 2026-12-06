# ShowEQ Live

A small Linux map viewer for EverQuest clients running locally under Proton or
Wine. It reads game memory directly: no MacroQuest, Windows server, or packet
capture is needed.

- Map-first interface designed for **1024x600** screens.
- Switch characters, search spawns, and change settings from the top menus.
- Spawn names and dots use the client's seven con colors for your player level.
- Zoom, follow-player, filters, and your selected character save automatically.

## Build and install

Requires a 64-bit little-endian Linux system, Qt 6.4+, CMake, and a C++17 compiler.
Install the build tools for your distribution.

Fedora:

```sh
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel

```

Ubuntu 24.04+ / Debian with Qt 6.4+:

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev
```

Then build and install:

```sh
git clone https://github.com/ChrisTitusTech/showeq.git
cd showeq
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure
cmake --install build
"$HOME/.local/bin/showeq-live"
```

Run it as the **same Linux user as EQ**, without sudo. It only reads the game;
it does not change targets, move characters, or issue game commands.

## First run

1. Start an EQ character and enter the world. No zoning is needed if already in game.
2. Open **ShowEQ Live** and select the character from **Characters**.
3. Choose your EQ text-map folder under **Configuration > Map folder**.

Drag to pan, scroll to zoom, press **Space** to resume following your player,
and hover a spawn for details. **View > Height filter** optionally limits map
lines and spawns by player height (initially 15 units above and below). Use **Search** to
find names and **View** to toggle follow-player and spawn types. Mounts are
**Other**; untargetable quest/controller entities are hidden by default.

The included offset profile matches **Dec 3 2026 14:09:51**. EQ patches may
require updated offsets; mismatched builds are rejected. Select a matching
profile under **Configuration > Offset profile**.

See the [detailed guide](MEMORY_CLIENT.md) for offsets, map formats, permissions,
and troubleshooting. The [optional packet client](MODERNIZATION.md) remains
available for existing users.

[GPL license](COPYING) | [Original contributors](AUTHORS)
