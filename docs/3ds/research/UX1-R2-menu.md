# UX1 research R2 — U2, custom main menu

Research only. Written 2026-11-20 on branch `3ds-ux1` (from `3ds-port`), read-only on the source tree. Captures and mocks are in
`docs/3ds/research/r2-captures/` (file names are given below). Everything captured in Azahar is **Azahar — non-authoritative**
(build `build-3ds/alephone.3dsx`, software build, 2026-11-20; Infinity and Marathon 1 were chosen with `scenario.txt` on the emulated
card, which was restored afterwards). Mocks are **not** engine output: they were made on the host with Python (`python3 -I`) from the
scenarios' own pictures and theme bitmaps, to show a look, not to prove a pixel result. Claims I could not verify are marked
**UNVERIFIED**.

## Summary

1. The main menu is a **640x480 picture with the buttons painted into it**, repainted by the engine about **30 times a second**
   (`shell.cpp:886-894` calls `update_game_window()` → `interface.cpp:1099` `update_interface_display()`), halved to 320x240 and
   centred on the top screen with 40 px bars (`video_3ds.cpp:49-53`). The highlight is the pressed-button picture
   (`MAIN_MENU_BASE+1`) clipped to the item's rectangle (`interface.cpp:2515-2534`).
2. **The Images files hold no button-free copy.** Marathon 2 and Infinity have only PICT 1100/1101 (8 bit), 2100/2101 (16 bit),
   3100/3101 (32 bit, what the 3DS uses): normal and pressed, both with all buttons. Marathon 1 has no picture at all: the engine
   builds the menu from shapes (`images.cpp:1269-1383`), and there the panel with all the buttons is one shape, so removing it is
   exact. So: **M1 splits cleanly; M2 and Infinity need the button areas filled in** (a smooth fill of the nebula looks acceptable,
   see mocks); any other scenario falls back to the full picture.
3. **The bottom screen is free during the menu** apart from the console legend (`input_3ds.cpp:104-130`). The port already has a way to
   draw it (`bottom_game(true)` + `present_bottom()`, used by the HUD/map). The menu can take it with port code only.
4. **Engine edits are small and mostly hooks**: ~5 hunks in `interface.cpp`, `images.cpp` and (for touch activation) `shell.cpp`,
   all one `PATCHES.md` entry (57) and three TUs for `ppcheck.sh`. Navigation (D-Pad, A) needs **no** edit: the engine already owns
   the highlight and its D-Pad/A handling (`interface.cpp:1627-1701`, `shell.cpp:1385-1417`); the bottom screen only mirrors it.
5. The scenario's **dialog theme** (`get_theme_image/font/color`, public in `sdl_dialogs.h:425-431`) already holds gold-on-dark button
   bitmaps and fonts for Marathon 2 and Infinity, and the System 7 look for Marathon 1: a bottom menu skinned from it follows every
   scenario with no assets of our own.
6. Two visual styles (single column list; big primary button + 2-column grid) are mocked below. A recommended default for the demo
   and B/START is in section 7.

---

## 1. The main-menu flow today (file:line)

Line numbers verified against the working tree at `1228ad96d`.

### 1.1 Drawing

| What | Where |
| --- | --- |
| Entry: `display_main_menu()` sets state `_display_main_menu`, the demo countdown, `highlighted_main_menu_item = iNewGame` (3DS fence, PATCHES 23), switches to the 640x480 menu mode, `display_screen(MAIN_MENU_BASE)`, starts the intro music, draws the "Powered by Aleph One" badge, and calls the one-shot `a1_3ds::main_menu_displayed()` | `interface.cpp:1345-1377` (fences :1354-1359 and :1374-1376) |
| `display_screen()`: fade to black (`_start_cinematic_fade_in`), `draw_full_screen_pict_resource_from_images(pict)`, `draw_intro_screen()`, then a non-blocking `_long_cinematic_fade_in` (1.5 s, `fades.cpp:166`) | `interface.cpp:3279-3323` |
| The picture: `images.cpp:1404-1412` `draw_full_screen_pict_resource_from_images()` → `get_picture_resource_from_images()` (`:1229-1241`, picks `base+2000` at 32 bit) → `draw_picture()` → `picture_to_surface()` (`:414`) → `draw_picture_surface()` (`:844`): **clears to black and centres** the surface in the 640x480 intro surface. A clip rectangle (`draw_clip_rect_active`) limits the blit to one button (used by `draw_button`) |
| **Repaint every ~33 ms**: in the main loop `else if (game_state != _game_in_progress)` calls `update_game_window()` at `TICKS_PER_SECOND/30`. For `_display_main_menu` that is `update_interface_display()`: **decodes and draws the whole picture again**, draws the highlighted button pressed, draws the badge, `draw_intro_screen()` | `shell.cpp:886-894`, `interface.cpp:3680-3681`, `:1099-1119` |
| `draw_button(index, pressed)`: pressed/normal picture clipped to the rectangle `get_interface_rectangle(index)`; the `_about_alephone_rect` index draws the badge instead | `interface.cpp:2515-2534`, badge `:1317-1343` (embedded BMPs, `powered_by_alephone.h`, bottom right) |
| Present: `draw_intro_screen()` → `DrawSurface` → `MainScreenUpdateRects()`, which on the 3DS first hands the bottom screen back to the legend (`bottom_game(false)`, `screen.cpp:2710-2712`, every time the surface is not the 400x240 game one), then `present_screen()` (halves 640x480, `video_3ds.cpp:49-53, 183-228`; in a GPU build `a1_c3d_present()` takes it first) | `screen.cpp:2504-2546, 2700-2720`, `video_3ds.cpp` |
| Interface rectangles (the clickable areas; 640x480 coords `{top, left, bottom, right}`): defaults in a static table, overridden by MML `<interface><rect index=…>` | `screen_drawing.cpp:78-110` (defaults), `:115-123` (`set_about_alephone_rect`, badge size), `screen_drawing.h:51-65` (indices 7-19). **MML can override them**: `data/Interface_Rects.mml` (the defaults restated), `Marathon 2.mml:3-8` (rects 11, 12, 13, 16), `Marathon.mml:696-726` (M1's whole set); Infinity has none and uses the defaults (`Marathon Infinity.mml:2` only names the scenario). MML cannot remove a picture |

Rectangles (defaults, = Infinity; Marathon 2 differs in 11, 12, 13, 16):

| Item (`interface_menus.h:37-51`) | rect index | `{top, left, bottom, right}` (default) | Marathon 2 override | Marathon 1 (`Marathon.mml`) |
| --- | --- | --- | --- | --- |
| BEGIN NEW GAME `iNewGame`=1 | 7 | 179,101,210,268 | | 146,251,176,388 |
| CONTINUE SAVED GAME `iLoadGame`=2 | 8 | 221,25,253,238 | | 180,251,210,388 |
| GATHER `iGatherGame`=3 | 9 | 263,11,294,223 | | 212,118,236,236 |
| JOIN `iJoinGame`=4 | 10 | 301,38,333,236 | | 244,123,268,231 |
| PREFERENCES `iPreferences`=5 | 11 | 304,421,331,563 | 304,411,333,555 | 278,143,303,210 |
| REPLAY LAST FILM `iReplayLastFilm`=6 | 12 | 386,231,413,406 | 381,217,413,395 | 215,416,240,507 |
| SAVE LAST FILM `iSaveLastFilm`=7 | 13 | 345,363,372,516 | 344,351,375,508 | 248,423,272,502 |
| REPLAY SAVED FILM `iReplaySavedFilm`=8 | 14 | 344,83,374,271 | | 279,412,304,511 |
| CREDITS `iCredits`=9 (the big centre emblem in M2/Inf) | 15 | 206,246,347,382 | | 362,297,391,344 |
| QUIT `iQuit`=10 | 16 | 263,500,294,585 | 263,497,294,565 | 395,297,423,343 |
| centre button `iCenterButton`=11 (plays a sound) | 17 | 0,0,0,0 | | 222,265,296,372 |
| singleton level `iPlaySingletonLevel`=12 | 18 | 0,0,0,0 | | |
| ABOUT `iAbout`=13 (badge, bottom right) | 19 | set from the badge size | | |

(`Marathon.mml`'s `<menu_item index=… item=…>` order list at `:24-37` is **not parsed**: no `menu_item` handler exists anywhere
under `Source_Files/`, `grep` finds none. **UNVERIFIED** beyond that grep.)

### 1.2 Input

| Path | Where |
| --- | --- |
| D-Pad up/left = previous, down/right = next, wraps, skips disabled items; A = select; (the Guide button = select with the cheat flag, which the 3DS does not have: SDL's mapping string in the log has no `guide`) | `shell.cpp:1385-1417` (`SDLK_UNKNOWN` + `AO_SCANCODE_BASE_JOYSTICK_BUTTON+…`), `interface.cpp:1627-1701`. Order: `menu_item_order` = New, Load, Gather, Join, Replay saved, Replay last, Save last, Preferences, Quit, Credits, About (`:1611-1625`; a non-static global) |
| Keyboard letters n o g j p r c q a (`g`/`j` only without `A1_NO_NETWORK`) → `draw_menu_button_for_command()` (press flash, `:1084-1097`) + `do_menu_item_command(mInterface, item, cheat)` | `shell.cpp:1340-1427` |
| B, START, SELECT, X, Y, L, R, ZL, ZR do **nothing** at the menu (START is "escape" only inside dialogs: `STAGE5.md:79-82`) | `shell.cpp:1405-1422` (no case) |
| Touch: a finger on the bottom screen becomes a mouse pointer over the top screen's 320x240 menu area (`content_rect()` maps 0..1 → the logical 640x480), button down on finger down, up on finger up, so the tap goes through `process_screen_click()` → `portable_process_screen_click()` → `handle_interface_menu_screen_click()`: finds the rectangle, `draw_button(pressed)` + `draw_intro_screen()`, **a modal loop** polling SDL events until the button comes up, unpressed if the pointer left the rectangle, then `do_menu_item_command()` | `input_3ds.cpp:455-600`, `shell.cpp:920-925`, `interface.cpp:1569-1609, 3340-3432` |
| Cheat flag: Shift+Ctrl (+Alt/GUI on Mac) held with the key or click → `do_menu_item_command(…, cheat=true)`: New Game then asks for a level (`get_level_number_from_user`), Replay asks which film (`interface.cpp:2618-2623, 2718-2721`). **Not reachable on the 3DS today** | `shell.cpp:900-908` |

### 1.3 Entries on the 3DS

`do_menu_item_command(mInterface, …)` (`interface.cpp:1501-1561`) and `enabled_item()` (`:1703-1737`):

| Entry | Enabled on 3DS | What it does |
| --- | --- | --- |
| BEGIN NEW GAME | always | `begin_game(_single_player)`: top fades out (`interface_fade_out`, `:2803-2806`), movie, chapter screen, level load |
| CONTINUE SAVED GAME | always | file dialog (`handle_load_game`, `:2900`), then `interface_fade_out` and the game (`:891`) |
| GATHER / JOIN NETWORK GAME | **never** (`networking_available()` is false: `shell.cpp:668-675`, `A1_NO_NETWORK`); drawn greyed upstream, still in the picture | hide in the new menu |
| PREFERENCES | always | `do_preferences()` (`:3634`): `force_system_colors` fades the top to black, then the dialogs |
| REPLAY SAVED FILM | always | file dialog, then a replay |
| REPLAY LAST FILM / SAVE LAST FILM | only if `has_recording_file()` (`vbl.cpp:283`) | replay / save dialog |
| CREDITS | always | `display_credits()`: 7 pictures, any click or key advances (`:2391-2407`, `:1591-1599`) |
| ABOUT | always | `display_about_dialog()` (`:2254`) |
| QUIT | always | `display_quit_screens()` (`:2409`): no final screens (`NUMBER_OF_FINAL_SCREENS 0`, `:252`) → `_quit_game` at once |
| centre button (M1/M2/Inf emblem) | always | plays a sound (`:1540-1542`); in M2/Inf the emblem rect is the CREDITS button, the centre rect is empty |
| PLAY SINGLETON LEVEL | rect empty | not used |

### 1.4 Fades, demo, returns

* **Fades** (all full-screen, tint to black): fade-in 1.5 s after the picture is drawn (`display_screen`); `interface_fade_out(MAIN_MENU_BASE, …)` 0.5 s
  (`fades.cpp:167`) before a game (`interface.cpp:2803-2806, 891`), before dialogs (`force_system_colors`, `:3261-3272`) and before
  quit screens; during a dialog's fade-out the state stays `_display_main_menu`.
* **Demo / attract mode**: the state's countdown `TICKS_UNTIL_DEMO_STARTS` = 30 s (`:236`), reset only on entering the menu and after a
  command that returns (`:1350, 1535, 1553`); **moving the highlight or touching does not reset it** (upstream behaviour). At zero
  `idle_game_state()` calls `begin_game(_demo)` if "Play Demos When Idle" is on (`:1149-1158`). The demo is a normal game
  (`start_game`, `render_screen`) so it uses the 400x240 layout and the bottom screen shows its HUD + map. Any key or tap ends it
  (`shell.cpp:1255-1259`, `interface.cpp:1586-1589`) and `display_main_menu()` returns. Between demos a 10 s picture
  (`INTRO_SCREEN_BETWEEN_DEMO_BASE`, `:232-234, 1791`) uses the top screen. HOME/sleep pause the countdown
  (`set_game_focus_lost/gained`, `:1284-1306`, driven by `input_3ds.cpp:667, 683`).
* **Return from a game**: `finish_game(true)` → `display_main_menu()` (`:3066`); the 3DS skips the fades when closing (PATCHES 22).
* **Return from a dialog**: nothing special is called; the dialog's own modal loop ends, `top_dialog` is cleared (`sdl_dialogs.cpp:2416`),
  and the next 30 Hz `update_interface_display()` repaints the menu. **No dialog code calls `update_game_window()`** (only `shell.cpp:773, 893`).
* **HOME / sleep**: `on_resume()` (`input_3ds.cpp:672-689`) pushes focus-gained + exposed, redraws the legend and, if the bottom screen is in
  game mode, `bottom_force_redraw()`.

### 1.5 Existing 3DS fences in `interface.cpp`

`:208` (include), `:1354-1359` (highlight default), `:1374-1376` (menu timing hook), `:1819` (music sleep), `:2414-2420` (HOME > Close skips quit
screens), time marks `:2472, 2492, 2496, 2505, 2815, 2826, 2833, 2929, 2945, 2967, 3004, 3011, 3047, 3053, 3063, 3067`, finish-game fade/reload skips
`:2988-2998, 3054-3058`, music fade wait `:3593-3603`. PATCHES: 8, 22, 23, 32, 41 (`docs/3ds/PATCHES.md:35, 49-50, 59, 68`).

---

## 2. Can the buttons come off the top picture?

### 2.1 What the scenario files contain

Extracted with a host script (`python3 -I`, MacBinary + resource-fork parser, scratchpad only; `sips` decoded the 32-bit PICTs):

| Scenario | Images file | Menu pictures | Picture size |
| --- | --- | --- | --- |
| Marathon 2 | `Images.imgA` (MacBinary, resource fork): PICT 1000, 1100, 1101, 1400, 1700, 2000, 2100, 2101, 2400, 2700, 3000, 3100, 3101, 3400; clut 1000, 1100, 1101, 1400 | 3100 = normal, 3101 = pressed (3DS is 32 bit: `scmode_bitdepth="32"` in the prefs, `determine_pict_resource_id`, `images.cpp:1561-1604`) | **640x386** (the 8-bit 1100/1101 are 640x480). `draw_picture_surface` centres it: 47 black rows above and below |
| Infinity | same layout, plus 1401, 2401, 3401 | 3100 / 3101 | 640x386 |
| Marathon 1 | **no Images file**. `Marathon.appl`, `Shapes.shps`, … | none: `images_picture_exists()` is true for 1100/1101 without a picture (`images.cpp:1259-1266`); the menu is **composed at run time** from collection 10: logo shape 0 at (75, 0), credits line shape 19 at (191, 466), the **widget** shape 1 (the metal panel holding every button) at (102, 117) on black; the pressed copy overlays shapes 2-12 at each button rect (`images.cpp:1274-1402`) | 640x480 composite |

Captures (the engine's own output, today): `m2-today-menu-top.png`, `m2-today-down-top.png`, `m2-today-down3-top.png` (highlight on CONTINUE / REPLAY LAST FILM, with
the pressed look), `inf-today-menu-top.png`, `m1-today-menu-top.png`, and `*-today-*-bottom.png` (the console legend that covers the bottom screen today).
Extracted pictures: `pict-m2-3100.png`, `pict-m2-3101.png`, `pict-inf-3100.png`, `pict-inf-3101.png`. In the pressed picture (3101) **every** label is lit; the engine clips
it to one rectangle. Overlay of the rectangles on the pictures: `overlay-m2-rects.png`, `overlay-inf-rects.png`: the rectangles are accurate to a few pixels
(the painted pill is ~3 px larger than the MML rect on some sides, so a fill needs a margin of about 6 px).

### 2.2 Answer by scenario

| Scenario | Clean copy in the file? | Best way | Verdict |
| --- | --- | --- | --- |
| **Marathon 2** | No (only normal/pressed, both with buttons) | Draw the picture, then **fill each button rectangle (+6 px margin) from the surrounding nebula**; keep or remove the emblem (CREDITS) | **Splittable, with a fill.** Mock: `mock-m2-top-emblem.png`, `mock-m2-top-noemblem.png`. The nebula is low-frequency, the fill is smooth (the mock uses a multi-scale masked blur plus a little grain/stars; the 640x386 picture is only a few thousand pixels of fill). Not pixel-identical to a hand-painted clean plate, but unremarkable at 0.5 scale. A crop of the logo band alone is the alternative (below) |
| **Infinity** | No | same | **Splittable, with a fill.** Mock: `mock-inf-top-emblem.png`, `mock-inf-top-noemblem.png` (the "no emblem" fill is visibly a flat patch in the middle: **keeping the emblem looks better in both**) |
| **Marathon 1** | n/a | **Do not draw the widget** (shape 1): the background is pure black, so the result is exact. Port code can black-fill the widget's rectangle on the already-drawn surface | **Cleanly splittable.** Mock: `mock-m1-top-logoonly.png` (logo at the top, copyright at the bottom, black in between; the logo could be re-centred, see decisions) |
| Any other scenario (third-party, different art) | unknown | the fill may look bad on busy artwork | **Fall back to the full picture + legend** (today's behaviour), unless validated |

Options considered for M2/Infinity:

| Option | Verdict |
| --- | --- |
| Another PICT id with a clean plate in the Images file | **None exists** (ids listed above). MML cannot add one either |
| Crop the logo band (rows above the first button, i.e. 640x480 y < ~170) and fill the rest dark/blurred | Works and is the safest generic rule (the band above `min(rect.top)` = 179 is free of buttons in M2/Inf); but loses the nebula and the Bungie/copyright corner unless re-added |
| **Fill the button rectangles** (+ margin) from their surroundings, once, cached | **Recommended.** Keeps the picture as the artist drew it everywhere else, adapts to MML-moved rects (M2 vs Inf), works for M1's black too. A simple 4-edge interpolation (Coons patch) shows streaks (tried: `topmock.py`); a masked Gaussian pyramid is smooth (tried). Estimated cost: well under 100 000 pixels, once per run (**UNVERIFIED on the console**) |
| Draw without the button layer / theme data | There is no layer: it is a flat PICT |
| Re-draw the buttons ourselves on the top screen | not wanted (the point is to move them) |

### 2.3 Where each scenario's logo sits (640x480 coordinates)

| Scenario | Logo (title + subtitle) | Other art worth keeping | First button row |
| --- | --- | --- | --- |
| Marathon 2 | title glow ~x 100-545, ~y 62-140; "DURANDAL" ~y 150-165 (measured by eye on `overlay-m2-rects.png`; the picture's own rows 15-118 +47) | Bungie logo + copyright: x 501-636, y 399-430 (measured) | rect 7 top = 179 |
| Infinity | title ~x 100-545, ~y 70-140; "INFINITY" ~y 150-165 | Bungie logo + copyright: x 503-623, y 399-430 | rect 7 top = 179 |
| Marathon 1 | logo shape at (75, 0), measured on `m1-today-menu-top.png`: x 78-560, y 2-88 | copyright shape at (191, 466) | widget (the panel) at (102, 117), roughly x 102-540, y 117-448 (size: `get_shape_surface(1, 10)`, **UNVERIFIED** exact) |

The top screen shows the picture at **0.5 scale, centred, 40 px bars** (`video_3ds.cpp:49-53`): a 320x193 picture for M2/Inf. (Side note for the backlog item B 10: the M2/Inf picture is 640x386 = 1.658:1, the top
screen 400x240 = 1.667:1, so at 0.625 scale it would fill the top screen almost exactly. **Not part of this item**; the user wants dialogs and the 640x480 path unchanged.)

---

## 3. The bottom screen

### 3.1 Who owns it

* **During menus**: the libctru console, set up once (`input_3ds.cpp:236-245`, `bottom_init`), writing the legend (`kLegend`, `:104-130`; its text says "This screen covers the top screen's
  menu": true only for dialogs after this change). `bottom_game(false)` (`:1255-1275`) = console mode (single-buffered); it is called from `MainScreenUpdateRects()` on every
  640x480 present (`screen.cpp:2710-2712`), i.e. every menu repaint.
* **In game with HUD + Map**: `bottom_frame()` (`bottom_3ds.cpp:210-250`) calls `bottom_game(true)` (stops all console output, turns on double buffering,
  `input_3ds.cpp:1259-1266`), composes a 320x240 XRGB8888 surface and `present_bottom()` (`video_3ds.cpp:270-287`: RGB565, rotated, one pass, only when something changed;
  requires game mode).
* Also writing the bottom screen: the DSP notice (`s_dsp_notice`, `input_3ds.cpp:132-152, 1083-1102`: shown at the first scan after boot until a button is pressed), `debug-input`
  and the profiler rows, and `error_screen()` (`s_error_screen_active`). **The menu must not take the screen while the DSP notice, the debug-input log or an error screen is up.**
* The touch screen is a pointer over the top screen's menu (`handle_finger`, pointer mode) unless Touch Screen Aiming applies, which is game-only (`mouse_sdl.cpp:67, 83`).

### 3.2 Proposed ownership model (port code, no engine state)

* The menu **owns the bottom screen only while the engine is repainting it**: bracket the existing `draw_intro_screen()` in `update_interface_display()` with two calls,
  `a1_3ds::menu_frame_begin()` / `menu_frame_end(highlighted_item)` (hook H1, section 4). `begin` sets "this present is the menu's"; `bottom_game(false)` returns early while it is set;
  `end` clears it, takes the screen if needed (`bottom_game(true)`), and draws/presents the list **only if it changed** (highlight moved, touch state changed, first frame, `bottom_force_redraw()` after HOME).
  The engine's highlight is passed in, so there is **no second cursor** to keep in sync.
* A **dialog**, the credits, a chapter screen, the game fade-out, the demo, quit screens: none of them call the bracket, so their 640x480 presents call `bottom_game(false)` as today and the legend returns. When
  the dialog closes, the next 30 Hz repaint calls `begin`/`end` and the menu retakes the screen. No "dialog finished" hook is needed. (`top_dialog`, `sdl_dialogs.h:284`, is public if a second signal is ever wanted.)
* While the menu owns the screen, `handle_finger` (`input_3ds.cpp:527`) routes touches to the menu instead of pointer mode. A finger down/up sequence selects the entry under the finger on release (the same "press, release inside" rule as the engine's buttons).
* `on_resume()` already calls `bottom_force_redraw()` when the bottom is in game mode; the menu reuses it.
* Cost: a transition legend <-> menu is `console_attach()`/`gfxSetDoubleBuffering` (the same one the HUD/map pays when a game starts and ends); the menu itself is static so after the first frame it presents nothing.

### 3.3 Drawing a list

Existing port facilities (all in `bottom_3ds.cpp`, 320x240 XRGB8888 surface `s_surface`):

* **Port framebuffer writes** as the HUD does: `fill()`, `rgb()`, `centred_text()` (`:60-75`) with the engine's fonts via `GetInterfaceFont(_interface_font)` + `text_width()` + `draw_text()`
  (`sdl_fonts.h`; SDL_ttf is already linked). Used today for "Map unavailable" and "Saving...".
* **The scenario theme** (better): `get_theme_image(BUTTON_WIDGET, state, BUTTON_L/C/R_IMAGE, width)`, `get_theme_font(BUTTON_WIDGET, style)`, `get_theme_color(BUTTON_WIDGET, state)`, with the states
  `DEFAULT / ACTIVE / DISABLED / PRESSED` (`sdl_dialogs.h:316-322, 425-431`; `w_button_base::draw`, `sdl_widgets.cpp:296-332` is the recipe: left cap, stretched centre, right cap, text). Marathon 2's and
  Infinity's `theme2.mml` define the gold-on-dark pills (bitmaps 18x28 + 1x28 + 18x28, `Squarish_Sans_CT_Medium.ttf` size 13, colours: default yellow 0.94/0.94/0, active white,
  disabled grey 0.33, pressed orange 0.71/0.33/0.05; colour key cyan 0,255,255); Marathon 1 ships a `System_Se7en` theme plugin (that it is the one active is **UNVERIFIED**) (Chicago font, Mac OS 7 buttons); a scenario without a theme gets `data/default_theme`.
  A bottom menu drawn from these **looks like that scenario's dialogs, on every scenario, with no assets of ours**. The theme is loaded at boot (the "dialogs (theme)" step), before the first menu.
  Caveat: the theme buttons are 28 px tall at their native size; nine rows do not fit 240 px, so scale to ~24 (`SDL_BlitScaled`/`rescale_surface`, `images.h:82`) or use two columns.
* Fonts at 1:1 on 320x240 are twice the size of the dialogs' fonts (which are halved with the screen): good for the touch screen.
* Hit-testing is plain rectangle maths in port code.

### 3.4 Handing it back

Automatic from the model in 3.2 (dialogs, chapter/credit/quit screens, `begin_game`'s fade-out, replays): the next non-menu present restores the legend; a game's first frame (`bottom_frame`) takes it with `bottom_game(true)`.
Exceptions to code explicitly: the DSP notice / debug-input / error screen precedence (3.1); a finger that is down when the menu appears or after HOME (`s_touch_blocked` already covers HOME/keyboard returns).
**C3D/GPU build**: the bottom screen path does not touch citro3d (the HUD/map already works that way in the release build); the top picture goes through `a1_c3d_present`. Not run for this research: **UNVERIFIED** in `build-3ds-release`.

---

## 4. Engine edits (minimal hook set) and port work

All new engine lines are fenced `#ifdef A1_PLATFORM_3DS`, **one PATCHES.md entry (57)**, ppcheck on the three TUs (`scripts/3ds/host-baseline/ppcheck.sh "Source_Files/Misc/interface.cpp Source_Files/RenderOther/images.cpp Source_Files/shell.cpp" "<same>"`; IDENTICAL expected, a `__LINE__`-only DIFFER is fine).

| # | File | Hunk | Why it cannot be port code |
| --- | --- | --- | --- |
| H1 | `interface.cpp` `update_interface_display()` (`:1099-1119`) | `if (state == _display_main_menu) a1_3ds::menu_frame_begin();` before `draw_intro_screen()`, `…menu_frame_end(game_state.highlighted_main_menu_item);` after | only the engine knows this present is the menu's; `highlighted_main_menu_item` is a static in `game_state`. Two lines |
| H2 | `interface.cpp` `draw_button()` (`:2515`) and `draw_powered_by_aleph_one()` (`:1317`) | first line: `if (a1_3ds::main_menu_custom()) return;` | the pressed overlay and the badge are drawn by the engine from several call sites (`update_interface_display`, `display_main_menu`, `process_main_menu_highlight_advance`, `draw_menu_button_for_command`, the click loop). Gating the two leaf functions covers all of them. `main_menu_custom()` is false for fallback scenarios, so those keep today's behaviour |
| H3 | `images.cpp` `draw_full_screen_pict_resource_from_images()` (`:1404`) | for `MAIN_MENU_BASE`: let the port first return a cached "logo-only" 640x480 (hand-off by `return` before the decode), and on the first call let the engine draw and the port capture + clean `draw_surface` (so the M1 composite, which is private to `images.cpp`, needs no copy of its code) | the picture is drawn here; also removes the per-frame decode of a 600 KB PICT at 30 Hz (a side saving, **UNVERIFIED** how much on the console) |
| H4 | `shell.cpp` `process_event()` (`:1433`) | `case SDL_USEREVENT:` → `if (get_game_state()==_display_main_menu) do_menu_item_command(mInterface, event.user.code, event.user.data1 != nullptr);` | touch activation. The event filter runs inside `SDL_PumpEvents()` and must not start a game from there; an event is the safe transport. (`do_menu_item_command` is already public, `interface.h:271`) |

**Zero-patch alternative to H4**: the port pushes a mouse click at the centre of the item's old rectangle (it already knows `content_rect()`), and the engine's own click loop runs
(`interface.cpp:3340-3432`). It works with H2 (the press draws nothing), but `handle_interface_menu_screen_click` calls `draw_intro_screen()`, which is a non-bracketed present and
flips the bottom screen to the legend for a moment at every touch-down; it also needs a non-empty rect (third-party scenarios). I recommend H4.

Optional hunk (not needed for the feature): H5 `process_main_menu_highlight_advance()` (`:1627`) resets `game_state.phase = TICKS_UNTIL_DEMO_STARTS`, so the demo does not start under a user who is browsing the list (today
it can start 30 s after the menu appears whatever you do; see decisions).

**Port code** (new file `ports/3ds/source/menu_3ds.cpp` or in `bottom_3ds.cpp`; declarations in `a1_3ds_platform.h`; `CMakeLists.txt` if a file is added):
`main_menu_custom()` (decides once: scenario supported and preference on; checks DSP notice etc.), `menu_frame_begin/end`, the picture cleaner and its cache, the list renderer (theme skin), hit-testing, the touch route in
`input_3ds.cpp` (`handle_finger`) + `bottom_game(false)` early return + `on_resume`. No change to `bottom_3ds.cpp`'s game path.

**Navigation needs no edit**: D-Pad/A already work through `shell.cpp:1385-1417` and `process_main_menu_highlight_*`; with H2 the engine's highlight redraw becomes a no-op on the top and the bottom list paints the highlight from `menu_frame_end`.

To reorder the list (e.g. QUIT last): `menu_item_order` (`interface.cpp:1611`) is a non-static global; port code could assign it at start-up (`extern std::array<int, iAbout> menu_item_order;`), which is an engine-data dependency but no engine edit. Otherwise the list follows the engine's cycle order
(Preferences, Quit, Credits, About at the end).

Preference to turn it off ("Main Menu: Bottom screen / Classic") would be one more entry in Graphics (PATCHES 58 + `preferences.cpp`); not required.

Estimated size: **M** (about two sessions plus critic rounds); the mocks cover the look, the risk is in the ownership hand-off and the touch route.

---

## 5. Visual styles (320x240 bottom screen, mocked on Marathon 2's theme)

Mocks: `mock-m2-styleA.png`, `mock-m2-styleB.png` (top + bottom at 2x; the top is the "emblem kept" fill; the bottom background is the scenario picture, blurred and darkened; text/pills are the real theme bitmaps and font).
Entries: BEGIN NEW GAME, CONTINUE SAVED GAME, PREFERENCES, REPLAY SAVED FILM, REPLAY LAST FILM*, SAVE LAST FILM*, CREDITS, ABOUT, QUIT (\* greyed unless a last film exists; the two network items hidden).

### Style A — one column, theme pills

```
+--------------------------------------------+  320x240
|  (blurred scenario picture, darkened)      |
| >[ BEGIN NEW GAME            ]  <- white frame on the highlight
|  [ CONTINUE SAVED GAME       ]
|  [ PREFERENCES               ]   9 rows x 24 px + 2 px gaps = 232
|  [ REPLAY SAVED FILM         ]   pills 252 wide, theme bitmaps scaled to 24 high
|  [ REPLAY LAST FILM   (grey) ]   text: theme font (Squarish Sans 13 in M2)
|  [ SAVE LAST FILM     (grey) ]
|  [ CREDITS                   ]
|  [ ABOUT                     ]
|  [ QUIT                      ]
+--------------------------------------------+
```

D-Pad up/down (and left/right) = the engine's previous/next, wraps; A selects; a tap selects; the finger shows the theme's PRESSED look. Matches the engine's linear highlight exactly (no port cursor).
Cons: dense (24 px rows, ~4-5 mm on the panel, **UNVERIFIED**; fine with a stylus).

### Style B — primary button + two-column grid

```
+--------------------------------------------+
|  [          BEGIN NEW GAME            ]    | 288x38, the one most people want
|                                            |
|  [ CONTINUE ]   [ PREFERENCES ]            | 140x26 each, short labels
|  [ REPLAY SAVED ] [ REPLAY LAST (grey) ]   |
|  [ SAVE LAST (grey) ] [ CREDITS ]          |
|  [ ABOUT ]      [ QUIT ]                   |
|     D-PAD MOVE     A CHOOSE     OR  TAP    | hint line
+--------------------------------------------+
```

Bigger touch targets for the primary action, room for a hint line. Cons: D-Pad semantics get two-dimensional (up/down = row, left/right = column) which the engine's linear highlight does not do; either the port keeps the cursor and the engine's
D-Pad path is intercepted, or the engine order is used (left/right = previous/next, up/down = previous/next) and the grid is only visual. Longer labels are shortened ("CONTINUE", "REPLAY SAVED"), which departs from the scenario's wording.

**Recommendation: A**: it follows the engine's order and D-Pad exactly, shows the full wording, and needs no input interception. B is the better "touch app" look.

### Top screen

* **Scenario art with the buttons filled in, emblem kept** (recommended): the logo, the nebula and the Bungie/copyright corner as the artist left them; the emblem (the CREDITS button in M2/Infinity) stays as decoration (it is the Marathon mark, and without it the fill is a flat patch). Mocks: `mock-m2-top-emblem.png`, `mock-inf-top-emblem.png`. The badge moves to the ABOUT entry.
* Without the emblem: `mock-m2-top-noemblem.png`, `mock-inf-top-noemblem.png`.
* Marathon 1: `mock-m1-top-logoonly.png`.
* Note: tapping the emblem used to do something (credits in M2/Inf, a sound for M1's centre); that goes away with the top-screen touch.

### During the demo, intros, chapters

* **Demo (attract mode)**: leave as is. The top screen shows the replayed game at 400x240 and the bottom screen shows that game's HUD and map (it is a normal game frame, `bottom_frame`): the best use of both screens. Any button or tap returns to the menu. Nothing new to draw.
* Intro screens, the 10 s between-demo picture, credits, chapter screens: unchanged (legend on the bottom). Optionally the legend's text could say "Tap or press a button" on those (one line in `kLegend`'s caller; not needed).
* While a dialog is open: unchanged (legend, touch = pointer over the top).

### B and START at the menu

Today they do nothing (START is only "escape" inside dialogs). Options: **B**: nothing (recommended; avoids an accidental QUIT), or "jump the highlight to BEGIN NEW GAME". **START**: nothing, or = BEGIN NEW GAME (title-screen convention; needs a port-side
event rewrite of one controller button into `SDL_USEREVENT`, same H4 path). Optional: hold **Y** while confirming to set the cheat flag (`SDL_SetModState(KMOD_SHIFT|KMOD_CTRL)`): level select on BEGIN NEW GAME, film choice on REPLAY; **UNVERIFIED** (not tried).

---

## 6. Risks, open points, test plan

* **Fill quality** on third-party art: mitigated by the fallback; accept only scenarios where the picture is 640 wide, ≥ 8 rects are non-empty and inside the picture. The mock fill is a prototype, not the final algorithm.
* **Fade-in/-out of the bottom screen**: the top fades (1.5 s in, 0.5 s out); the bottom appears at once. A matching fade is possible (`interface_fade_finished()` is public) but not required.
* **Hand-off flicker**: the plan avoids per-present flips (3.2); the one-time legend flash at `begin_game()` is intentional (the legend/loading takes over).
* **Console performance**: static menu, nothing per frame after the first; the cached picture saves a decode per repaint. Console time of the first fill: **UNVERIFIED**.
* **GPU (C3D) build and Old 3DS**: not run (`build-3ds-release`, `build-3ds-c3d` not touched); bottom path is independent of citro3d. **UNVERIFIED**.
* **Three scenarios in Azahar** are enough to start: the same input script on M2, Infinity, M1 (the capture method used for this research: `scenario.txt` + a script with `screens`, `tap DOWN`; **Azahar boots to the menu in ~28 s here**, so scripts need `wait` margins and `--timeout 80-100`).
* Test plan for the build: (1) menu appears on M2/Inf/M1 with the right top/bottom; (2) D-Pad up/down/wrap, skip greyed; (3) A starts a game and the HUD/map take the bottom; (4) a tap on each entry; tap-and-slide-off cancels; (5) Preferences by touch: legend + pointer on the bottom, closing returns the menu; (6) HOME and sleep while the menu is up (and with a finger held); (7) wait for the demo, then any button; (8) a fallback scenario (rename a scenario's ID or break a rect) gets today's menu; (9) DSP notice (`--no-dspfirm`) is not overwritten; (10) `ppcheck.sh`, 0 new warnings, OFF-build `nm | grep -ciE 'citro|C3D_|a1_c3d'` = 0 (rule 6).

## 7. Decisions the user needs to make

1. **Visual style**: A (one column of theme pills, follows the engine's order and D-Pad exactly) or B (big BEGIN NEW GAME + 2-column grid, needs a 2-D cursor or a purely visual grid). Recommended: A.
2. **Entries and order**: the nine listed (network hidden; REPLAY LAST/SAVE LAST greyed when no film). Keep REPLAY LAST FILM and SAVE LAST FILM at all? Put QUIT last (the engine's cycle puts CREDITS and ABOUT after it; changing it is a one-line port-side assignment to `menu_item_order`). Show the "cheat" (level select) somehow (hold Y)?
3. **Top screen art**: keep the emblem (recommended) or fill it too; keep the Bungie/copyright corner (assumed yes); where the Aleph One credit lives (ABOUT only, or a small text line on the bottom screen). For Marathon 1, re-centre the logo vertically on the empty black (small extra work) or leave it top-aligned.
4. **During the demo**: unchanged (recommended) or something extra on the bottom screen.
5. **Fallback**: confirm "unknown scenarios get today's full picture + legend" (recommended), and whether to add a Preferences switch to force the classic menu for everyone (an extra prefs hunk).
6. **B / START / extras**: B = nothing; START = nothing or BEGIN NEW GAME; hold-Y cheat; reset the demo countdown while the user navigates (optional hunk H5).
7. **H4 vs the zero-patch touch route** (a one-line `SDL_USEREVENT` case in `shell.cpp`, recommended, versus synthesising a click on the old rectangle).
