# Modernization

Scope: native Qt 6/C++17 build, working desktop windows on tag 2, capture on enp6s0, documented installation and runtime validation. Preserve packet layouts and existing user data.

- [x] Build with Qt 6 using CMake and remove obsolete API use.
- [x] Fix and verify floating windows, dialogs, startup and shutdown.
- [x] Validate opcode tables, packet layouts, maps and data loading.
- [x] Document reproducible setup, capture permissions, and launch.
- [x] Review changes, commit, and record remaining live-session limitations.

Validation: clean configure/build, version/help, offscreen UI checks, desktop window captures, installed data and opcode checks, runtime log inspection. Live capture acceptance requires an EQ zone transition.
Rollback: retain the existing Qt 5 executable before installation; keep user preferences and maps backed up.

## Evidence

- Qt 6.11.2 / GCC 16.2.1 clean CMake/Ninja build passed on this workstation.
- All four CTest checks passed: headless help/version, opcode and wire-layout
  regression tests, and offline popup rendering/open/close checks.
- Experience and Combat windows were opened through the live View menu and visually verified.
- Empty Combat statistics now show finite zero values; UI regression checks reject NaN/Inf labels.
- Current client maps and spell/string data load from the user installation.
- Live capture initializes successfully on enp6s0; no game clients were changed.
- Live zone/spawn decoding remains unverified: characters are engaged in battle
  and the user cannot safely zone now. This is an acceptance limitation, not a
  claim of complete live-game validation.
- CI configuration was added but remote CI has not run; no push was requested.
- Some legacy code still emits Qt deprecation/compiler warnings. They are not
  suppressed; a broader decoder and persistence audit is outside this Qt port.

# Native memory client

The user selected direct process memory over an MQ bridge and requested a
1024x600 map-only window with search and configuration in the top menus.

- [x] Verify read-only access to existing Proton/Wine EQ processes.
- [x] Validate a build-specific offset profile against all four live clients.
- [x] Implement bounded spawn-list traversal and reject mismatched builds,
  invalid pointers, partial reads, cycles and changed-zone snapshots.
- [x] Implement an asynchronous native map viewer with character switching,
  top-menu search and filters, map configuration, and no permanent side panels.
- [x] Test backend failures and the compact GUI with synthetic process memory.
- [x] Complete live menu/character-switch checks, install, and record evidence.

Acceptance: 1024x600 window, current player/target/spawns and map data from
live process memory, no MQ calls/game commands, no network capture privileges,
no game suspension/restart, passing tests and clean Git diff. Live direct-memory
reads can populate the map mid-session, so zoning is no longer required.

## Memory client validation evidence

- Memory-only build: clean compile with -Wall/-Wextra/-Wpedantic; three CTest
  groups passed, including the synthetic memory and compact GUI test suite.
- Combined packet + memory build: seven CTest groups passed.
- Installed native client successfully read Dantea, Tums, Mildgyth and Zeakus
  from the existing Proton processes in eastwastestwo without zoning or MQ.
- Visually checked 1024x600 map rendering, the Characters menu and switching
  from Dantea to Tums. Menus and status line fit the requested resolution.
- Reconciled the user's EWQStep report against live memory: the entries are
  untargetable aura/controller entities. Added default filtering with an
  explicit View override; verified 307 visible / 364 raw entries at that point.
- Installed showeq-live and its exact-build profile and launcher under
  ~/.local. It runs on dwm tag 2 with no file capabilities. The packet app
  remains available separately. No game commands, writes, suspension, MQ
  integration, process restarts or host permission changes were used.
- Remote CI remains unrun because publication was not requested.

## View preferences

- [x] Persist follow-player, zoom, pan/zone, character selection, search and
  visibility settings automatically and through Save settings now.
- [x] Add restart regression tests for wheel zoom, follow off, panned center,
  spawn-name labels, selected character and zoom retained across zone changes.
- [x] Preserve the current running viewer's settings during the first upgrade
  and verify the installed application's restored state.

- Verified the installed viewer restored the exact latest running preferences:
  follow enabled, zoom 0.40509259259259267, names enabled, Pet/Other and
  untargetable entities disabled, and Dantea selected. The settings are stored
  under ~/.config/ShowEQ/showeq-live.conf; runtime preferences are not committed.

## Mount classification and con colors

- [x] Read mount rider information and classify NPC mounts as Other before pets.
- [x] Read the selected player's current level and the exact client's initialized
  con lookup table; color both dots and names using its seven categories.
- [x] Keep target/search rings distinct without replacing con colors.
- [x] Add regression checks for mounts vs pets/PCs, Other visibility, con table
  decoding/rejection, and identical con colors on targeted/searched dots/names.
- [x] Complete combined checks and verify the installed live view with retained
  settings before committing.

Live read evidence: Dantea level 116, one mount detected as Other, and all
seven con categories observed. The current client table's level-116 row is
Grey 0-95, Green 96-100, Light blue 101-110, Blue 111-115, White 116,
Yellow 117-119, Red 120-135. These ranges are read, not hardcoded.

- All seven combined CTest groups passed. Installed native client was visually
  verified at 1024x600 on tag 2: status shows Dantea (L116), dot/name colors
  match, target rings remain distinct, and the existing view settings survive.
