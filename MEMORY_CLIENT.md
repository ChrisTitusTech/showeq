# ShowEQ Live: Linux memory map

ShowEQ Live is the default, standalone map client for EverQuest running under
Proton/Wine on the same Linux host. It reads `/proc/<pid>/mem` using read-only
file descriptors. It neither writes memory nor injects code, suspends the game,
issues game commands, calls MQ, or listens on a network port. MQ may be running
in the game, but this viewer does not use it.

This implements MySEQ-style direct-memory behavior. It is not a client for the
legacy MySEQ TCP protocol and does not require a Windows MySEQ server.

## Build and install

Fedora:

```sh
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel
cmake -S . -B build-live -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_INSTALL_PREFIX="$HOME/.local" -DSHOWEQ_BUILD_PACKET_CLIENT=OFF
cmake --build build-live --parallel 8
ctest --test-dir build-live --output-on-failure
cmake --install build-live
"$HOME/.local/bin/showeq-live"
```

Qt 6.4 or newer and a 64-bit little-endian Linux host are required. The memory
client has no libpcap dependency or capture capabilities. To build the retained
packet application too, configure with `-DSHOWEQ_BUILD_PACKET_CLIENT=ON` and
install its development dependencies as described in MODERNIZATION.md.

A desktop launcher is installed as **ShowEQ Live**. Settings use Qt's per-user
configuration location under `ShowEQ/showeq-live`. The initial window is
1024x600; its minimum is 640x360. Follow-player, zoom, the panned center/zone, selected character, search, name
labels, and all visibility filters save automatically after a short debounce.
They restore on launch; zoom is also retained when changing zones. A panned
center is restored only for its matching zone when follow-player is off.
Configuration also has **Save settings now**. Window geometry is saved with
settings and on a normal close. Dragging disables follow-player; its menu
checkmark stays in sync. Map panning uses dragging rather than scrollbars.

## Controls

The main window contains just a menu bar, map, and a single status line.

- **Characters:** select a detected local `eqgame.exe` process by character/PID.
- **Search:** find partial spawn names, highlight matches, jump to the next
  match, or clear the search. Ctrl+F opens search; F3 advances matches.
- **View:** follow/center player, fit the whole map, toggle names and the
  NPC/PC/pet/corpse/other layers. Untargetable entities are hidden by default;
  enable **Untargetable / internal entities** only when needed. Home centers the player. Drag to pan and stop
  following; **Space** resumes following and recenters the player (pressing it again
  keeps follow enabled); the mouse wheel zooms. **View > Height filter** limits
  both map lines and spawns to a band around the player's current Z. Enable
  **Limit to player height** and set **Below** / **Above** independently. These
  settings save automatically. Search and target rings respect the height filter;
  the player always remains visible. The status line shows the active Z range.
- **Configuration:** choose the map folder and an exact-build offset profile.
- **Help:** display connection/profile details and the color key.

Spawn dots and names use **Grey, Green, Light blue, Blue, White, Yellow,
Red** con colors relative to the selected character's automatically read level.
The reader uses the version-checked EQ client's own initialized con lookup
table, rather than estimating level thresholds. The current player level is
shown in the status line; it is refreshed with each snapshot. The player is
an arrow. Orange target rings and yellow search rings preserve the underlying
con color of the dot and name. Hover a marker for name, level, ID, con color,
HP percentage when available, distance, and Y/X/Z location.

Mounts belong to **Other**, taking precedence over pet ownership. Detection
uses the NPC rider pointer and the client mount-name suffix for mounts whose
rider has detached. The Other visibility setting controls them. PCs and
corpses are not reclassified based on their names.

The underlying memory list includes invisible quest/aura controllers such as
`EWQStepAura`. Their verified `Targetable` byte is false; the default filter
excludes them without relying on a name prefix. The status line shows visible
and raw memory counts separately.

No click or search action changes the character's in-game target or movement.

The status line explicitly distinguishes LIVE from DISCONNECTED or STALE.
Failed reads clear spawn markers. They do not continue showing obsolete spawns
as live. Full snapshots remove despawned entities on the next successful poll.
The map can remain visible without spawn markers during a disconnect.

## Maps

The default folder is `~/.local/share/showeq/maps`. Use the client's current EQ
text maps (`zone.txt` and `zone_1.txt` through `zone_3.txt`); change the folder
in Configuration or use `--maps /absolute/path`. This viewer renders line
geometry from all four layers. Point-of-interest map labels and legacy ShowEQ
`.map` geometry are not yet supported by this compact renderer.

EQ map-file X/Y values are already negated world coordinates; player and spawn
positions are transformed to `(-X, -Y)` to align with them. All layers are drawn
unless the optional height filter is enabled (off initially). Its initial range
is 15 Z units below and 15 above the player, updating on every snapshot even
while the view is panned. Sloping map segments are clipped at the band edges,
so stairs crossing the band remain partially visible. The player's raw 0..512 EQ heading is
converted to degrees and shown as an arrow.

### Height defaults for Velketor's Labyrinth (`velketortwo`)

Read-only inspection on December 6, 2026 found the selected character near
Z 23.3. In the installed 2,607-line map, endpoints within 100 horizontal units
of that position cluster at Z 15-20, -145 to -150, -180 to -185, and -220.
The lower nearby passages are therefore about 35-40 units apart; the current
ledge is much higher. Across the zone there are also horizontal geometry bands
near Z 0, 20, 35-40, 60, 80, 100, and 120. These are map geometry elevations,
not a guarantee of discrete walkable floors; ramps and uneven ledges vary.

Start with **Below 15 / Above 15**. This includes the current ledge despite the
few units between player Z and map Z, and excludes the nearby lower passages.
Use 10 on either side when close stacked ledges overlap; increase to 25 for
uneven terrain or stairs, accepting that adjacent levels may appear. Keep the
filter off to see the full zone. No single tolerance isolates every floor in
this map, so these values remain adjustable rather than inferred automatically.

## Offsets and updates

The default profile is now `profiles/live-20261203.json` for **Dec 3 2026
14:09:51**, using eqlib `ef28ba825e996ff9736266da9df6c07eafd866b3`.
The spawn-manager RVA is `0xF4AEB0`. Inspection of the installed image
confirms con-table RVA `0xF76790`, initialization flag `0xF76761`, and
row stride `0x88`. The synthetic tests pass; runtime validation is pending
because no game clients were running during this update. Restart ShowEQ Live
to load the new profile. The older profile remains available for its exact build.

`profiles/live-20261124.json` matches **Nov 24 2026 11:49:18**, verified against
the installed EQ image and the current four clients. The December 1 network
opcode diff is separate from these memory offsets.

Every profile uses schema 1, string hexadecimal offsets, and both build-date
and build-time checks. `globals` addresses are relative virtual addresses (RVA)
from the mapped PE image base, not absolute addresses. To convert a conventional
`0x140...` MySEQ address for this image, subtract the preferred PE image base
`0x140000000`; do not subtract the current Wine relocation address. The reader
rediscovers the actual `eqgame.exe` mapping on each poll. `spawn` values are
byte offsets in the current 64-bit spawn structure. The profile also supplies
the con-table RVA, initialization flag, and row width. For this build the
136-by-136 table is indexed by player level, then spawn level, with entries
1..7 corresponding to Grey through Red. Invalid or uninitialized tables are
rejected. The level-only palette does not apply special PvP server overrides.

The profile records its provenance: local eqlib revision
`e182ce65875a4266ae9b25cec40eda2fd4ca7d08`, offset/layout declarations in
`offsets/eqgame.h`, `game/PlayerClient.h`, and `game/EverQuest.h`, followed by
read-only runtime verification. These are layout reference inputs only; no
MQ library is linked or contacted. The eqlib reference carries GPLv2, matching
this project's license. No game binary, proprietary data, or memory dump is
included in the repository.

Select a new JSON profile in Configuration after an EQ patch. The app rejects
a different build rather than guessing. An old MySEQ INI cannot be loaded
directly: the 64-bit field layout must be verified, not only its global
addresses. Spawn IDs are kept as 32-bit values; no packet-client 16-bit ID
conversion is performed.

A snapshot is bounded to 20,000 spawns, validates identities and finite
coordinates, detects cycles/duplicate IDs, and checks local-player and zone
identity again after traversal. Memory may change while a game is running;
a transient failed read is discarded and retried at the next one-second poll.
This is a best-effort read-only snapshot, not an atomic game-state transaction.

## Diagnose without opening a window

```sh
"$HOME/.local/bin/showeq-live" --probe
"$HOME/.local/bin/showeq-live" --probe --offsets /path/to/profile.json
"$HOME/.local/bin/showeq-live" --maps /path/to/EverQuest/maps
```

`--probe` prints character, PID, zone, spawn count, and player coordinates.
It exits nonzero when no readable, matching in-world client is found.
No game commands or zone transitions are needed. Help/version also work
without an X display.

If process access is denied, the Characters menu/probe reports the error. The
reader must run as the same Linux user as EQ and satisfy the host's existing
process-inspection policy. This setup required no root access or permission
changes. Do not run the whole GUI as root or weaken host protections as a
workaround; diagnose the specific policy first.

## Tests and current limits

The memory tests use synthetic sparse memory, not a running game. They cover
correct snapshots, build mismatch, cyclic and duplicate-ID lists, invalid
coordinates, short reads, empty worlds, malformed profiles, 1024x600 rendering,
clearing markers on disconnection, rejecting old asynchronous results, search
highlighting, and hiding untargetable `EWQStepAura`-style entities by default. Both memory-only and combined builds
are exercised by the CI configuration. Remote CI runs require a later push;
local tests provide the validation for this change.

This compact client currently provides the map/spawn view, not the old packet
client's combat/XP logs, ground-item/door data, remote-host connections,
classification beyond PC/NPC/pet/corpse, or command/control features.
