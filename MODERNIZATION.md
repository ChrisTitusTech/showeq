# Building and running the packet-capture client

For the new default memory-map client, see MEMORY_CLIENT.md.

## Requirements and build

On Fedora:

```sh
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel libpcap-devel zlib-devel pkgconf-pkg-config
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX="$HOME/.local" -DSHOWEQ_BUILD_PACKET_CLIENT=ON
cmake --build build --parallel 8
ctest --test-dir build --output-on-failure
cmake --install build
```

Qt 6.4 or newer is required. Qt5Compat is not required. CMake is the supported build system for both clients.
CMake generates config.h, moc and UI headers in the build directory.
The protocol tests check real opcode tables, malformed XML rejection and
December 2026 position packet bitfields. The UI test uses an empty offline
pcap and a temporary home directory; no capture privileges are needed.

## Capture permissions

Run the application as your normal user. On Linux, grant capture capabilities
to the installed executable rather than running the whole GUI as root:

```sh
sudo setcap cap_net_raw,cap_net_admin=eip "$HOME/.local/bin/showeq"
getcap "$HOME/.local/bin/showeq"
```

Installing a new binary clears capabilities; reapply after each install.
To remove them, run `sudo setcap -r "$HOME/.local/bin/showeq"`.
Only grant these capabilities to a trusted binary. Qt permits this capability
launch explicitly; the application does not require setuid installation.

## Game data and maps

ShowEQ reads packaged data from the configured installation prefix's
`share/showeq` directory and user overrides from `~/.showeq`.
Copy `spells_us.txt` and `eqstr_us.txt` from the current EverQuest client into
`~/.local/share/showeq/` for a user-prefix install. Copy the client's map `.txt`
files into `~/.local/share/showeq/maps/`. Keep current client files updated
when EverQuest patches; never commit proprietary game data to this repository.

[SourceForge's map archive](https://sourceforge.net/projects/seq/files/ShowEQ%20Maps/ShowEQ-Maps-1.0/)
contains legacy `.map` files. Extract a downloaded archive to a temporary
folder, then copy only map data into the map directory. Current client maps
cover newer zones; the legacy archive dates from 2004. Filters are optional
user preferences, not required for capture or mapping. Windows MySEQ packages
and the offset finder are separate applications, not Linux ShowEQ add-ons.

## Launch and acceptance

For this workstation, EQ traffic is on `enp6s0`:

```sh
QT_STYLE_OVERRIDE=Fusion "$HOME/.local/bin/showeq" -i enp6s0
```

Use `--ip-address=10.0.0.113` to pin this workstation's current client address
when several EQ clients are present; update it if DHCP changes the address.
Without that option ShowEQ waits for the next detected client. Zone a character
after starting capture. A waiting/unknown zone before that is expected: map
files alone cannot populate player or spawn data. Verify the zone name, player
position, map lines and nearby spawns after zoning. New server patches require
matching opcode and packet layout updates.

The local dwm configuration assigns ShowEQ to tag 2 with floating auxiliary
windows and a tiled main window. That workstation preference is not imposed
on other desktops by the repository. Experience and Combat are available from
View and create their floating windows only when opened. Fusion can be used
to isolate problems with a desktop's Qt theme integration.

To run several clients, start with one monitored client and verify a zone
transition before adding separate capture instances or filters.

## Validation and limits

The Qt 6 build, protocol checks and offline UI tests run without a live game.
They cannot prove current-server decoding or map alignment. Live acceptance
requires the zone transition described above. No world opcode changes were
in the supplied December 1 patch. Missing first-run guild cache is expected;
ShowEQ learns guild data from capture. Old binary state snapshots may be
ABI-dependent; do not use `--restore-all` with snapshots from a Qt 5 build.

Before changing saved settings, back up `~/.showeq/showeq.xml` if present.
An existing Qt 5 executable was preserved locally as
`~/.local/bin/showeq-qt5-backup` for rollback. Stop the current process before
restoring an older executable, then reapply its capture capabilities if needed.

## Legacy maintenance references

The packet client retains its [map-format reference](doc/map.html).
`src/h2info.pl` maintains the structure-registration list in `src/s_everquest.h`
when packet structures change. The retired Autotools/IDE files and unbuilt CGI
utilities have been removed; they are not part of either supported client.
