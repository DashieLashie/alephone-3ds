# MENU: the bottom-screen main menu (UX1 U2)

Branch `3ds-ux1`. Research: `docs/3ds/research/UX1-R2-menu.md` (file:line map, captures and mocks in `research/r2-captures/`).
Decisions: `docs/3ds/research/UX1-DECISIONS.md` (user, 2026-11-21). Status: **built 2026-11-21; Azahar gates run after critic round 1** (`PATCHES.md` 57; results below); console check pending
(`NEXT-SPRINT.md` "U2 console check"). Open after Azahar: the fill's console cost and look, touch-target size with a finger.

## What changes

| Screen | Today | After U2 (supported scenarios) |
| --- | --- | --- |
| Top | the 640x480 menu picture with its buttons, halved, 40 px bars | the same picture with the **buttons filled in** (logo, nebula, centre emblem, Bungie corner kept); no highlight, no badge |
| Bottom | the libctru console legend; a touch is a pointer over the top menu | **style B**: a large BEGIN NEW GAME button, the other entries in a 2-column grid, a hint line; D-Pad moves, A chooses, a tap chooses |

Unchanged: dialogs (Preferences, file dialogs, About) stay 640x480 on the top screen with the legend and touch-as-pointer
below; credits, chapter and intro screens; the demo (its HUD and map on the bottom screen); the Classic layout's in-game view;
the software and GPU renderers' game path. The menu is flat (no stereo), as today.

## Layout (style B, 320x240, `research/r2-captures/mock-m2-styleB.png`)

```
+------------------------------------------+
|  [          BEGIN NEW GAME          ]    |  row 0, one cell, 288 wide, as tall as the others
|  [ CONTINUE     ] [ PREFERENCES    ]     |  row 1
|  [ REPLAY SAVED ] [ REPLAY LAST    ]     |  row 2   (REPLAY LAST greyed without a film)
|  [ SAVE LAST    ] [ CREDITS        ]     |  row 3   (SAVE LAST greyed without a film)
|  [ ABOUT        ] [ QUIT           ]     |  row 4
|     D-PAD MOVE    A CHOOSE    OR TAP     |  hint line
+------------------------------------------+
```

- Background: the scenario's menu picture (the cleaned one), blurred and darkened, scaled to 320x240.
- Pills: the active dialog theme (`get_theme_image/font/color(BUTTON_WIDGET, state, ...)`, `sdl_dialogs.h`), the recipe of
  `w_button_base::draw` (left cap, stretched centre, right cap, text); states DEFAULT / ACTIVE (the cursor, plus a 2 px frame)
  / DISABLED (greyed) / PRESSED (finger down). Pill height = the theme's cap height when it is 20-32 px (28 in the default
  theme); otherwise the theme's colours draw plain pills 26 px tall. The menu looks like that scenario's dialogs, no assets of
  ours (see Results: which theme is active).
- Short labels (user decision: style B): CONTINUE, REPLAY SAVED, REPLAY LAST, SAVE LAST; the rest as the engine words them.
- Hidden: GATHER / JOIN NETWORK GAME (`A1_NO_NETWORK`), the centre button and the singleton level.

## Input

- **The port owns the cursor** while the custom menu is up (the engine's highlight is never drawn: hook H2). D-Pad up/down
  moves by row (row 0 <-> row 1 keeps the column; up from row 1 goes to row 0), left/right moves by column; no wrap; a greyed
  cell is skipped in the direction of travel, and the cursor stays if nothing enabled lies that way. The cursor starts on
  BEGIN NEW GAME every time the menu appears.
- **A** chooses the cursor's entry. **A tap** chooses the entry under the finger on release, if the finger is still inside it
  (the engine's own "press, release inside" rule); the cell shows PRESSED while the finger is on it. A tap on a greyed entry or
  between cells does nothing.
- **B, START, the other buttons**: nothing (as today).
- Activation goes through a registered SDL user event (hook H4), handled at the top of the engine's `process_event`, never
  from the event filter; it stops a running fade first, as the engine's key and click paths do.
- The port takes D-Pad and A presses (`SDL_CONTROLLERBUTTONDOWN`) while the custom menu is up and no dialog is open
  (`menu_input_active()`: state `_display_main_menu`, `top_dialog == nullptr`), also in the moment before its repaint takes the
  bottom screen back. **Releases always reach the engine** (critic round 1: a swallowed release left `button_values[]` set, e.g.
  Next Weapon after leaving the demo with D-Pad Right). Everywhere else (dialogs, the demo, games, fallback scenarios) input is
  untouched.
- The demo countdown keeps its upstream behaviour (not reset by moving the cursor; user default).

## Scenarios

| Scenario | Top screen | How |
| --- | --- | --- |
| Marathon 2 | buttons filled in, emblem kept | fill each button rectangle (+12 px margin: the pills and their dark halos) of the 640x386 picture: push-pull colours plus detail borrowed from plain-nebula blocks (see "The fill"); in the CREDITS rect only the gold emblem is kept |
| Marathon Infinity | same | same; Infinity uses the default rectangles |
| Marathon 1 | logo and copyright on black | the menu is composed from shapes; fill the widget panel's area with black |
| anything else | **fallback**: today's menu and legend, unchanged | `main_menu_custom()` is false |

A scenario is supported when its `<scenario id=...>` is one of "Marathon 2", "Marathon Infinity" or (with M1 shapes)
"Marathon 1.2" (set by `Marathon 2.mml`, `Marathon Infinity.mml`, `Marathon.mml`), the rectangles of the visible entries are
non-empty and inside 640x480, and `debug-input` is off (its log owns the bottom screen). The cleaned picture is made once, on
the first menu display, and kept for the run: 640x386 RGB888 for M2/Infinity (~1 MB), 640x480 for M1 (~1.2 MB); with the
backdrop and the bottom surface (320x240 RGB888, ~300 KB each) about 1.6-1.8 MB stay allocated. The fill's transient peak is
about 6 MB (the pyramid's level 0 is 16 bytes a pixel, ~4 MB, plus the coarser levels and the output buffer), freed at once.

## The fill (as built)

`menu_3ds.cpp` `clean_picture()` / `fill_holes()`, once per run at the first menu display:
1. Holes: every menu button's rectangle (GATHER/JOIN too: they are painted) + 12 px, and the non-gold pixels of the CREDITS
   rectangle. Gold pixels anywhere (logo, glow, emblem) stay but are **not a source** (their yellow tinted the fill olive).
2. Colour: push-pull over a pyramid of weighted 2x2 averages (holes weight 0), bilinear pulls.
3. Texture: each 32x32 block of hole borrows the detail (picture minus the pyramid's 1/8 level) of a random 32x32 block of
   plain nebula: under the logo band, not the Bungie corner, no high-contrast detail (lettering). Without it a large hole reads
   as a smudge.
Iterations, all Azahar (`docs/3ds/research/u2-captures/`): smooth only (olive smudge), + a blur (941 ms), detail from any block
(logo letters copied in), detail from nebula only, margin 6 -> 12, emblem's dark corners filled, gold excluded as a source (as
built). The result still reads as a darker patch where the buttons were: the artist darkened the nebula behind them. The user
judges it on the console. Cost: **591 ms in Azahar** for M2 (84 903 pixels filled), 598 ms for Infinity; M1 needs no fill
(the picture is recomposed without the button panel). Console time: to measure (boot path, `NEXT-SPRINT.md` U2 runbook). If
it costs more than ~0.3 s on the console, the cleaned picture can be cached on the SD card (keyed by the Images file's size and
date and the scenario id) instead of rebuilt each boot: an open point for after the console run (critic round 1, finding 7).

## Engine hooks (one `PATCHES.md` entry, next free number at build time; ppcheck on the three TUs)

| # | File | Hunk |
| --- | --- | --- |
| H1 | `Source_Files/Misc/interface.cpp` `update_interface_display()` | `a1_3ds::menu_frame_begin()` / `menu_frame_end()` around `draw_intro_screen()` when the state is `_display_main_menu` |
| H2 | `interface.cpp` `draw_button()` and `draw_powered_by_aleph_one()` | `if (a1_3ds::main_menu_custom()) return;` |
| H3 | `Source_Files/RenderOther/images.cpp` `draw_full_screen_pict_resource_from_images()` | for `MAIN_MENU_BASE`: the port's cached cleaned picture (`menu_top_picture()`; the port decodes the PICT itself, or recomposes M1's shapes) is drawn with `draw_picture_surface()` |
| H4 | `Source_Files/shell.cpp` `process_event()` | first line: `if (a1_3ds::menu_event(event)) return;` (the registered event type; the port checks the state and `enabled_item`, then `do_menu_item_command(mInterface, item, false)`) |

Declarations in a header under `ports/3ds/include/` that engine TUs include behind `#ifdef A1_PLATFORM_3DS` (no `<3ds.h>`).

## Port code

`ports/3ds/source/menu_3ds.cpp` (new; `CMakeLists.txt`): `main_menu_custom()`, `menu_frame_begin/end`, the picture cleaner and
cache, the bottom renderer (theme skin), hit-testing, the cursor, the event for H4. `input_3ds.cpp`: `handle_finger` routes to
the menu while it owns the screen; `bottom_game(false)` returns early during a menu present; D-Pad/A interception at the menu;
`on_resume` redraws. The bottom list is redrawn and presented only when it changes (cursor, pressed cell, first frame,
`bottom_force_redraw()`). The menu never takes the bottom screen while the DSP notice, the `debug-input` log or an error screen
is up (`bottom_menu_allowed()`; the bracket only keeps the screen when the take can succeed). A press cut off by HOME or
sleep is cleared on resume. The legend text is unchanged: it now shows only behind dialogs and other screens, where "this
screen covers the top screen's menu" (touch as a pointer) is still true.

## Gates (Azahar — non-authoritative, then the console)

1. M2, Infinity and M1 each show the cleaned top and the bottom menu; a fallback scenario (an MML name changed on a copy) shows
   today's menu and legend.
2. D-Pad alone: every enabled cell reachable, greyed cells skipped, A opens each entry. Touch alone: a tap opens each entry; a
   tap-and-slide-off cancels; a tap on a greyed cell does nothing.
3. Every entry opens what it did before (New Game → chapter screen → level; Continue → file dialog; Preferences; Replay saved;
   Replay last / Save last with a film; Credits; About; Quit).
4. Dialogs: the legend and the pointer return while open, the menu returns on close. Credits, chapters, the demo (wait 30 s),
   return from a game, HOME and sleep while the menu is up (and with a finger held): both screens right afterwards.
5. Software build (`build-3ds`) and GPU build (`build-3ds-c3d`, the release default); the Classic layout (`bottom_screen=2`);
   no stereo on menus.
6. ppcheck IDENTICAL (or `__LINE__`-only), 0 warnings, the OFF build's `nm | grep -ciE 'citro|C3D_|a1_c3d'` prints 0, the host
   build unaffected.
7. Measured: time of the first picture clean (log mark `menu: top picture cleaned`). (H3 also spares the 30 Hz repaint the
   PICT decode; not measured separately.)

## Results (Azahar — non-authoritative, 2026-11-21)

Scripts `scripts/3ds/tests/input/30-bottom-menu.txt` (D-Pad pass, A, press-slide-off, taps between cells, Preferences by
touch, HOME 2 s, sleep 2 s, About, Credits, BEGIN NEW GAME by touch, the game), `31-bottom-menu-flows.txt` (the demo, game and
back, finger across HOME), `32-bottom-menu-entries.txt` (the remaining entries); captures in `docs/3ds/research/u2-captures/`
(a selection; the full sets were not kept in git).

| Run | Build | Result |
| --- | --- | --- |
| Marathon 2 | `build-3ds-u2` (software, OFF) | pass: every step; new game reaches the chapter screen and the level; HUD + map below |
| Marathon Infinity | same | pass: same; prologue chapter, then the game |
| Marathon 1 | same | pass: every step; the logo on black, the System 7 theme below; the level loads ~3 s slower than M2's, so the script waits 15 s before the game capture |
| Marathon 2, GPU | `build-3ds-c3d`, `u2-menu-gpu.cfg` (direct mode, stereo on, slider forced 100) | pass: same flow; the menu's left and right eye captures identical (flat); the game in direct mode, 0 fallbacks |
| Marathon 2, Classic | `build-3ds-u2`, `bottom_screen="2"` | pass: the menu as above; in game the halved 640x480 view with the HUD on top and the legend below; the quit dialog |
| **After critic round 1** (`build-3ds-u3`: the round-1 fixes, plus U3's boot changes) | | |
| Hand-offs, `31-bottom-menu-flows.txt` | Marathon 2 | pass: 33 s idle starts the demo (HUD + map below); D-Pad Right ends it, the menu is back below; A starts a game holding the magnum (no stray Next Weapon); START, A (yes) returns to the menu with the menu below; a finger held on BEGIN NEW GAME across HOME starts nothing; the D-Pad still moves the cursor |
| Entries, `32-bottom-menu-entries.txt` + a QUIT run | Marathon 2 | pass: CONTINUE, REPLAY SAVED, SAVE LAST open their dialogs (legend below), B closes them; REPLAY LAST plays the last film; QUIT ends the main loop and the app exits |
| Fallback | a copy of M2 with `id="Fallback Test"` | pass: log `classic main menu`; the top screen shows today's menu with its buttons and the Aleph One badge |
| Hand-offs on a clean build of `4d5dc0108` (no U3; critic round 2, point 2) | Marathon 2 | pass: `31-bottom-menu-flows.txt`, the same steps; the menu captures after the demo, after the game, after HOME and after the D-Pad pixel-identical to the `build-3ds-u3` run |

Findings:
- **The active dialog theme is Aleph One's default theme** (grey text, white active, orange pressed) for M2 and Infinity, and
  the System 7 theme for M1 (white buttons, black text): the scenarios' own theme plugins (e.g. "Marathon 2 Theme", gold text)
  are not the active ones on the card. The bottom menu follows whatever theme the dialogs use, as specified. (R2's mocks used
  the Marathon 2 theme, hence their yellow labels.)
- The attract demo still starts 30 s after the menu appears or a command returns, whatever the cursor does (upstream
  behaviour, kept; the script resets it with a Preferences round trip).
- OFF build: `arm-none-eabi-nm build-3ds-u2/alephone.elf | grep -ciE 'citro|C3D_|a1_c3d'` = 0; 0 warnings in `build-3ds-u2`
  and `build-3ds-c3d`.

## Console runbook

`NEXT-SPRINT.md` "U2 console check".
