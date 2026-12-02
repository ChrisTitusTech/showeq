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
