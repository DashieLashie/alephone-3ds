# A native HUD for Marathon 1 (branch `3ds-m1`, merged into `3ds-port` 2026-12-23)

Status: **gate 0 passed** (2026-11-30, the user chose the "plaque" layout); **gate 1 passed** (2026-11-30, the user kept
the 1 px weapon-name offset); **gate 2 passed in Azahar** (2026-11-30, below); phases 0-2 committed (`f6a4a2fb3`); **phase 3 run** (2026-11-30, Azahar,
below; waiting for the user's review, gate 3). Gates: 0 (layout mockup)
→ 1 (the panel in `HUD_Buffer`) → 2 (the strip, perf) → 3 (gameplay coverage).

## Why

Marathon 1's only HUD upstream is the scenario's Lua plugin "Default HUD" (`Plugins/Default HUD/Default_HUD_M1.lua`).
`HUD_Class::update_everything` draws nothing for M1 shapes (commit `4447afdb6`, 2015: the C++ HUD only knew M2's
layout and shape indices). On the 3DS a Lua HUD draws through the SDL software path and forces Classic. In Azahar it
costs ~220 ms per frame and M1 runs at ~4 fps; without it M1 runs at 59.8 fps (`PERF.md` "Marathon 1: the Lua HUD's
cost"). Goal: a C++ M1 HUD that costs about what M2's does (`hud` ~0.07 ms).

## User decisions (2026-11-30)

| Question | Decision |
| --- | --- |
| Approach | native C++ HUD (option 2), not a faster Lua path |
| Layout in HUD + Map | **M2-style strip**: M1's elements rearranged into 640x160 → 320x80 at the top of the bottom screen, the 320x160 map under it as for M2 |
| Classic for M1 | falls back to **HUD + Map** (a faithful Classic frame may come later) |
| Which Lua HUDs are replaced | **only the stock "Default HUD"**; its `FOV.mml` (`<fov normal="64"/>`) still loads; any other Lua HUD a player enables runs as today |
| Way of working | design first; the layout is approved on a mockup **before** HUD code is written |

## What M1's data already provides

`data/Scenarios/Marathon/Scripts/Marathon.mml` overrides, for the C++ HUD's own tables:

- the **interface rects** (lines 697-725, M1's 640x480 coordinates);
- every **weapon panel and ammo display** (`weapon_interface_definitions`, lines 641-669: shapes, positions, ammo grids,
  energy bars);
- the interface **colors** and **fonts**.

So `HUD_Class::update_inventory_panel`, `update_weapon_panel` and `update_ammo_display` (`HUDRenderer.cpp`) work for M1
as they are, drawing at M1's coordinates.

### M1's rects (640x480, from `Marathon.mml`)

| Rect (index) | left, top – right, bottom | Notes |
| --- | --- | --- |
| terminal screen (20), the view | 176, 23 – 624, 295 | 448x272 window inside the panel |
| shield (2) | 136, 147 – 152, 259 | **vertical** bar |
| oxygen (1) | 88, 147 – 104, 259 | **vertical** bar |
| player name (0) | 77, 274 – 163, 286 | network only |
| respawn indicator (29) | 88, 290 – 152, 293 | |
| motion sensor (3) | 29, 314 – 152, 437 | 123x123 |
| microphone (4) | 163, 390 – 203, 440 | network only |
| inventory (5) | 217, 366 – 398, 454 | |
| weapon display (6) | 398, 366 – 620, 454 | |
| blinker (30) | 595, 0 – 622, 24 | |

Index → enum: `screen_drawing.h` (`_player_name_rect` = 0, `_oxygen_rect` = 1, `_shield_rect` = 2, ...). The Lua
reads them by mnemonic; check shield vs oxygen against the reference capture before relying on this table's order.

## What is M1-specific (the new code)

1. **Interface shape indices** (collection 0), from the Lua's list (`Default_HUD_M1.lua` lines 294-339, index =
   position - 1). M2's enum (`HUDRenderer.h:76`) differs everywhere.

   | Index | Shape | Index | Shape |
   | --- | --- | --- | --- |
   | 1 | empty energy bar (also oxygen's empty) | 21 | motion sensor mount |
   | 3 | energy bar | 22 | motion sensor virgin mount |
   | 4 | oxygen bar | 23-28 | sensor alien, intensity 0-5 |
   | 5 | energy bar top | 29-34 | sensor friend, 0-5 |
   | 6 | oxygen bar top | 46-51 | sensor hostile player, 0-5 |
   | 7 / 8 | blinker off / on | 54 / 55 | double / triple energy bar |
   | 10 / 12 | microphone off / on | 56 / 57 | double / triple energy bar top |
   | 11 / 13 | respawn off / on | | |

2. **Vertical bars**, filling from the bottom with a 4 px cap (`top_of_bar_width`). Reference: Lua `draw_bar`
   (lines 445-468). `HUD_Class::draw_bar` is horizontal only. Energy tiers: >2x max → triple over double, >1x →
   double over single, else single over empty (Lua lines 117-133; max 150). Oxygen: max 6*30*60.
3. **The panel picture**: PICT **128**, a full 640x480 frame. M2 draws `INTERFACE_PANEL_BASE` (1700) at y 320 in
   `draw_panels` (`game_window.cpp:487`).
4. **The motion sensor**: upstream skips the mount copy for M1 (`motion_sensor.cpp:268`). The M1 HUD draws like
   `HUD_OGL_Class::render_motion_sensor`: the virgin mount, then each entity's blip shape at its point, straight onto
   the buffer. The entity shapes come from `initialize_motion_sensor`'s descriptors, which are M2's at boot
   (`game_window.cpp:267`). The M1 HUD sets M1's (21, 22, 23, 29, 46) once the shapes file is known. The Lua clips
   blips to the sensor's square ("FIXME: clip to circle"); the C++ version does at least that.
5. **M1-only extras**: the respawn indicator ("on" when the respawn duration is 0). **Not drawn:** the blinker (on when
   `ticks % 60 < 30` in the Lua; it is not in the strip, and drawing it would force a HUD redraw twice a second for
   nothing; a faithful Classic could add it), the microphone and the player name (network only; no network on the 3DS).

## Architecture

**Draw M1's HUD at its own 640x480 coordinates, then cut the strip out of it.**

1. `HUD_Buffer` is already 640x480 (`ensure_HUD_buffer`). For M1, `draw_panels` blits PICT 128 over all of it, and
   the HUD draws every element at M1's rects. No coordinate in the MML is rewritten, so the weapon and ammo
   positions stay as authored.
2. The bottom screen (`bottom_3ds.cpp` `draw_hud`) composes the 320x80 strip from a **group table**. Each group is a
   source rect in M1's 640x480 space plus a destination in the strip, halved like M2's HUD. The panel art travels with
   each group. The table is fixed at gate 0, lives in `ports/3ds/include/a1_3ds_m1_hud_layout.h` (`kM1HudGroups`,
   with a `static_assert` on bounds and even alignment), and is also read by the mockup script (`--layout`).

   | Group | Source (x, y, w, h) | Strip destination (x, y) |
   | --- | --- | --- |
   | motion sensor and bezel | 22, 304, 136, 160 | 0, 0 |
   | oxygen and shield bars, labels, respawn | 74, 136, 92, 160 | 136, 0 |
   | "U.E.S.C. MARATHON" plaque | 232, 304, 374, 48 | 246, 2 |
   | inventory and weapon box | 210, 355, 412, 106 | 228, 54 |

   136 + 92 + 412 = 640. The blinker is left out (decoration). Gate 0 mockups: `build/m1hud/mock-plaque-bottom(-x3).png`
   (chosen) and `mock-plain-*` (the box without the plaque), cut from the Lua reference `build/m1hud/lua-ref/`.
3. The M1 drawing code is port code: `ports/3ds/source/hud_m1_3ds.cpp`, a function declared a friend of `HUD_Class`.
   It reaches the protected helpers (`DrawShape`, `DrawShapeAtXY`, `DrawText`, `FillRect`) and reuses the inventory,
   weapon and ammo updates. It redraws only what changed, like M2's HUD.

### Engine hooks (fenced `#ifdef A1_PLATFORM_3DS`, `PATCHES.md` from 61)

| # | Where | What |
| --- | --- | --- |
| 61 | `HUDRenderer.h`, `HUDRenderer.cpp` `update_everything` | friend declaration; M1 calls `a1_3ds::m1_hud_update(*this, time_elapsed)` instead of drawing nothing |
| 62 | `game_window.cpp` `draw_panels` | M1: PICT 128 at 0,0, 640x480; M2 unchanged |
| 63 | `lua_hud_script.cpp` (the only `find_hud_lua()` caller, line 341) | M1: skip the Lua of the stock "Default HUD" plugin; the plugin's MML still loads (`load_mmls`, separate) |
| 64 | `screen.cpp` `bottom_mode()` (patch 37's function) | M1 with no Lua HUD running: HUD + Map even when the preference is Classic |
| 65 | `motion_sensor.cpp` `reset_motion_sensor` | M1: the sensor's shape descriptors become M1's (needed: `initialize_motion_sensor` runs before the shapes file is open, and calling it again would leak and reset its arrays) |

Everything new is behind `shapes_file_is_m1()`: M2 and Infinity take the same code paths as before.

## Phases and gates

| Phase | Work | Gate |
| --- | --- | --- |
| 0 (done) | this doc; spike numbers in `PERF.md`; a capture tool (`HUD_Buffer` and the 640x480 main surface as BMPs, port code, `debug-screens`); the Lua HUD reference capture at M1 L0 (Classic, software); `scripts/3ds/tests/m1-hud-mockup.py` composes the strip from the reference | **0: the user approves the strip** |
| 1 (implemented) | patches 61-63, 65, `hud_m1_3ds.cpp`: the full M1 panel in `HUD_Buffer` | **1: per-element diff of a `HUD_Buffer` dump against the Lua reference** (blinker phase and blips excluded; differences recorded), and the user's look |
| 2 (done, Azahar) | the strip in `bottom_3ds.cpp`, patch 64 | **2:** the bottom capture matches the mockup; M1 HUD + Map @60 on L0/L6/L20 ≥ 55 fps in Azahar (`AUDIO=1`), `hud` ≤ 0.5 ms, `bottom` like M2's; M2 bench unchanged; 0 warnings; ppcheck; OFF build `nm` 0 |
| 3 (done, Azahar; gate 3 approved 2026-12-02) | test plugin "M1 HUD Test" (every weapon, 1x/2x/3x shield, oxygen drain) + input scripts (weapons, firing, inventory, terminal, save/load, level change) | **3:** captures of every state reviewed |
| 4 (done 2026-12-02) | `PATCHES.md`, `PERF.md`, a console runbook in `NEXT-SPRINT.md` ("M1 HUD console check") | commits on `3ds-m1` when the user asks |

## Phase 1 results (2026-11-30, Azahar — non-authoritative)

Code: `ports/3ds/source/hud_m1_3ds.cpp`, patches 61, 62, 63, 65 (`PATCHES.md`). Builds `build-3ds` and
`build-3ds-c3d-prof`: 0 warnings; OFF `nm` check 0; ppcheck passes.

Run: M1 L0, HUD + Map at the default 30 fps cap, `build-3ds-c3d-prof`, input script `33-m1-hud-capture.txt`
(`surfaces` dumps `HUD_Buffer`). The stock Lua no longer runs (the main surface is the native 400x240). **`hud` 0.12-0.19 ms
per frame** (the Lua HUD: ~220 ms).

Gate 1 diff, `scripts/3ds/tests/m1-hud-diff.py build/m1hud/native-1/surface-m1-a-hud.bmp
build/m1hud/lua-ref/surface-m1-a-main.bmp` (tolerance 24 per channel; capture b gives the same):

| Element | Pixels | Differ | Note |
| --- | --- | --- | --- |
| panel (everything but the view and the elements) | 130 354 | 0 | |
| oxygen bar | 1 792 | 0 | |
| shield bar | 1 792 | 0 | |
| respawn indicator | 192 | 0 | |
| motion sensor | 15 129 | 0 | no blips at L0's start in either run |
| inventory | 15 928 | 0 | max channel difference 1 |
| weapon display | 19 536 | 410 (2.1 %) | **the weapon name is 1 px lower** (rows 441-447 against 440-446); shifted up 1 px it matches exactly. The Lua places it with its own formula (`weapon_name_draw`, a `- adj(1)`); C++ centres it (`_center_vertical`). Half a pixel in the strip. Kept (recorded difference) |
| blinker | 648 | 239 | not drawn natively (above) |

Side by side: `build/m1hud/native-1/side-by-side.png`; heatmaps `heat-{a,b}.png`; weapon zoom `weapon-zoom.png`.

M2 regression (HUD + Map @60, `build/perf/m1hud-p1-m2-hudmap.txt` against `spike-m2-hudmap.txt`): 59.66 / 59.66 / 59.71 fps
on L0 / L6 / L20, busy +0.5 / +0.9 / -1.1 %, `hud` 0.07 ms on both: unchanged (noise).

Resolved risks: PICT 128 loads through `get_picture_resource_from_images`; the knife is already left out by
`calculate_player_item_array`; M1's mounts pass the 123x123 check (the sensor draws); the descriptor swap happens at
`reset_motion_sensor` (every level start, after the shapes file is open).

Still to see in phase 3: blips (a level with monsters), 2x/3x shields, oxygen draining, the respawn indicator,
energy weapons, the other weapons' panels.

## Phase 2 results (2026-11-30, Azahar — non-authoritative)

Code: `bottom_3ds.cpp` `draw_m1_strip()` (the four groups of `kM1HudGroups`, each halved with `half_blit`, on black), patch 64.

- **The strip matches the mockup:** the bottom capture's 320x80 against `mock-plaque-bottom.png`: 192 of 25 600 pixels
  differ, all in the weapon-name band (x 238-309, y 69-73: the kept 1 px offset). `build/m1hud/strip-1/bottom-x3.png`,
  `strip-vs-mock.png`.
- **Speed, M1 HUD + Map @60, sound on** (`build/perf/m1hud-p2-hudmap.txt`; upper bound `spike-m1-nohud-audio.txt`, M1 with no HUD):

  | Level | fps | busy ms | `hud` ms | `bottom` ms | no HUD: fps / busy |
  | --- | --- | --- | --- | --- | --- |
  | L0 | 59.81 | 14.84 | 0.07 | 2.27 | 59.81 / 14.47 |
  | L6 | 59.86 | 14.14 | 0.07 | 2.40 | 59.76 / 14.88 |
  | L20 | 59.76 | 14.90 | 0.07 | 2.32 | 59.86 / 14.71 |

  Gate: >= 55 fps (yes), `hud` <= 0.5 ms (0.07, the same as M2's), `bottom` like M2's (2.39-2.72 ms) (yes). The Lua HUD
  ran this configuration at ~4 fps.
- **Classic preference** (`m1hud-p2-classicpref.txt`, `bottom_screen=2`): HUD + Map (patch 64), 59.71 / 59.86 / 59.86 fps;
  its bottom strips are identical to the HUD + Map series' (0 pixels differ on L0/L6/L20); the top screen is the native 400x240.
- M2 unchanged (phase 1 bench above; the phase 2 code is behind `shapes_file_is_m1()`). Builds: 0 warnings; ppcheck
  `screen.cpp` 0 normalised lines; OFF `nm` 0.

## Phase 3 results (2026-11-30, Azahar — non-authoritative)

Tools: the solo-Lua plugin `scripts/3ds/tests/plugins/M1 HUD Test` (installed by `run-azahar.sh --m1-hud-test`) runs one
step per SELECT press (it reads and clears `toggle_map`, so the map stays shut; a 20-tick debounce) and keeps the player
invincible, since the level's monsters otherwise drain the shield the steps set (run 1 died at step 13). The input script
`34-m1-hud-states.txt` presses SELECT, waits 2.5 s (oxygen redraws at most every 2 s) and saves `HUD_Buffer`, the main
surface and both screens as `sNN-*`. The last step teleports to level 1, where the plugin kills the player 5 s in, on a
timer.

Run `states-5` (the fifth; contact sheet `build/m1hud/states-5/strips.png`, every capture beside it), all as expected.
**Gate 3 approved by the user on 2026-12-02** ("strips.png looks good").

| Captures | State | Seen |
| --- | --- | --- |
| s00 | level 0 start | as gate 1 |
| s01-s05 | shield 75, 150, 225, 450, 5 | half red; full red; yellow (2x) over red, half; full purple (3x); a sliver (the short-fill branch) |
| s06-s07 | oxygen 5 400, 300 | half blue; nearly empty |
| s08-s09 | two magnums, then three rounds fired | both pistols usable; one magazine's row partial; the inventory turns to AMMUNITION by itself |
| s10-s14 | fusion pistol, assault rifle, SPNKR, TOZT, alien weapon | each panel, its name, its ammo display (energy bars for fusion and TOZT, bullet and grenade grids, two missiles); M1's own names ("1 COPY OF WINDOWS NT") |
| s15 | powerups | the inventory turns to ITEMS |
| s09-s19 | motion sensor | red alien and green friend blips from the level's monsters, clipped to the circle, fading trails |
| s17, s17b | terminal open, then left | the HUD stays up; the terminal draws on the native 400x240 at font 10/12, readable |
| s19 | level 1 | the HUD carries over; the player dying: both bars empty, respawn indicator off (red) |
| s20, s20b | dead | respawn indicator **on** (green); the inventory emptied (M1 drops items) |

Found on the way (test tooling, not the HUD): a SELECT pressed during the terminal's "Disconnecting..." screen is lost
(the script waits 4 s after leaving it); M2's monster mnemonics ("bob", "fighter") are invalid with M1's physics, so the
plugin spawns nothing and the sensor is checked with the level's own monsters. Not covered: save and load (needs the
dialogs). A loaded game redraws the HUD: seen on the console, 2026-12-23 (below).

## Console (New 3DS, 2026-12-23): passed

Runbook `NEXT-SPRINT.md` "M1 HUD console check", steps 1, 2, 3 and 5; the optional step 4 (every state with the test plugin) was
not run. Logs in `build-3ds/hw/m1-console/` (not in git). Builds from `e96e31656`; the L6 and L20 benches from `7b5a7b205`.

| Step | Result |
| --- | --- |
| 1. The look, in play | **pass** (user: everything on the checklist works): strip readable, bars, sensor blips, ammo and inventory updates, shield loss, terminal, SELECT; the level music plays |
| 2. Save and load | **pass** (user): the loaded game shows the whole HUD, and it goes on updating. The save took ~1.2 s |
| 3. Classic preference | **pass** (user): HUD + Map all the same (patch 64) |
| 5. Bench @60 | **pass**: 60.58 / 60.53 / 60.59 fps on L0 / L6 / L20, `hud` 0.06 ms (`PERF.md` "Marathon 1: the native HUD — console") |

Launch 1: 0 audio underruns in 7.7 min. Found on the way: M1 felt less smooth than M2 because a new `Marathon Preferences` starts at the
30 fps default (M2's was at 60), and because of the once-a-second stats hitch, which M2 had too (fixed, `PERF.md` "The stats
hitch in shipping builds"). At 60 the user finds it smooth.

## Open risks (UNVERIFIED)
- The Lua reference is drawn with alpha blits: no difference showed up at gate 1 (only the kept weapon-name offset).
- Out of scope: a faithful Classic, other Lua HUD plugins, Infinity.
