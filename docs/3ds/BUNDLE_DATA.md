# Bundled game data (future milestone, not started)

Design note, 2026-11-30. **Status: planned, after Marathon 1 support** (user, 2026-11-30). Nothing is built.

## Goal

Ship the Marathon 2 scenario inside the `.3dsx` and the `.cia`, so a player can start the game without copying data
to the SD card. A scenario on the SD card still wins, so Infinity, Marathon 1 and fan scenarios work as today.

## Decision and its grounds (user, 2026-11-30)

Until now the releases shipped no game data (the README sends players to `alephone.lhowon.org`). The user decided to
bundle it: the build is **free, never sold, and the files are unmodified**. That matches Bungie's 2005 Trilogy Release
terms (free distribution allowed, selling not) and Aleph One's own bundled downloads since 2011. The scenario's
`Readme.md` ("Marathon® game content non-license") notes that Bungie's 2021 limited license names the Aleph One project.
Conditions kept:

- the scenario's `Readme.md` and credits ship **unchanged** beside the data (in romfs and in the release zip);
- no file of the scenario is modified, re-encoded or stripped (no "lighter" repack: that would be a modification);
- releases stay free.

## Design

| Piece | Plan |
| --- | --- |
| Content | `data/Scenarios/Marathon 2/` as is (49 MB: `Map.sceA`, `Shapes.shpA`, `Sounds.sndA`, `Images.imgA`, `Music.ogg`, `Physics Models/`, `Plugins/`, `Scripts/`, `Demos/`, `Readme.md`), copied to `romfs:/Scenarios/Marathon2/` at build time |
| Build switch | CMake option `A1_BUNDLE_SCENARIO` (default OFF, so dev builds and 3dslink pushes stay ~9 MB); `make-release.sh` turns it on. The romfs list in `ports/3ds/CMakeLists.txt` (the `alephone_romfs` asset target, ~line 418) gains the scenario files when it is ON; configure fails if the submodule is empty (a worktree) |
| Lookup order | `scenario_choice()` (`ports/3ds/source/a1_3ds_platform.cpp` ~line 1003): (1) `scenario.txt` line, as today; (2) `sdmc:/3ds/alephone/Marathon2/` if it exists and is not empty; (3) **new**: `romfs:/Scenarios/Marathon2/` when built with the option. `scenario_dir_source()` says `"bundled"`, and the boot log line shows it |
| Boot check | The "Aleph One cannot start" screen (~line 1159) fires only when the chosen folder is bad **and** no bundled copy applies. A `scenario.txt` naming a missing folder is still an error (do not fall back silently: the player asked for that folder) |
| Writes | Must not go into the scenario folder (romfs is read-only). Expected: all writes are on `user_dir()` already (`STAGE4.md` "no romfs writes"). **UNVERIFIED** for the scenario: check that nothing (Image Cache, plugin state, film or Lua output) writes beside `Map.sceA` |
| UX1 hooks | U2's menu recognises the scenario by its MML name, not the path: unaffected. U3's boot-time changes (`PATCHES.md` 58-60, plugin enumeration) must be re-measured with the scenario in romfs |
| Release | Zip ~9 -> ~55 MB; README step 2 becomes "optional: for another scenario or to override". The CIA's romfs carries the same tree; its install grows by the same amount |
| Precedent | Upstream's `SCENARIO_IS_BUNDLED` (skips the scenario chooser, `AUDIT.md`) is a desktop build mode; the port does not need it (it has no chooser) |

## To measure (rule 1, Azahar first, then the console)

- Boot to menu and level load (L0, L6, L20) reading from romfs vs. from the SD card, 3dsx **and** CIA. romfs in a
  `.3dsx` is read through the SD card file; in a CIA from the installed title. Marathon reads Shapes/Sounds in many small
  chunks, so the per-read cost matters.
- Music: `Music.ogg` streamed from romfs in bounded chunks (the audio path's <= 8 KiB rule) with no underruns.
- Memory: no change expected (romfs is not loaded into RAM), check the boot log's `memory at boot` lines.

## Open choices (ask the user when the milestone starts)

1. Marathon 2 only, or Infinity too (another ~50 MB; per-scenario CIAs were also an idea, `NEXT-SPRINT.md` "Other
   scenarios").
2. Marathon 1, once it works (milestone before this one), bundled as well?
3. One release with data, or two downloads (with and without).
