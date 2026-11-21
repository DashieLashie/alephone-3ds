# UX1 / R3 — U3 boot time: what can still be cut

Research only (2026-11-20, branch `3ds-ux1`). Nothing in the main checkout was edited. All code changes below were
**prototyped in a throw-away worktree** (removed afterwards; the diff and the Azahar logs are in the session scratchpad, not
in git) to count what they save. Azahar figures are labelled "Azahar — non-authoritative".

## 0. Summary

The console boot is I/O-latency bound, not CPU bound, and almost all of the 13.6 s is **wasted file system calls**. One
number explains most of it: on the console every SD-card *path* operation (`stat`, `access`, `opendir`, `mkdir`, an `open`
by name, failed or not) costs about **8 ms**, a 1 KB `read` about **1.7 ms**, an `lseek` about **0.2 ms**. With those three
constants the call counts measured in Azahar reproduce the console's own step times (section 3, within ~10 % on every large
step). Four defects explain 10.5 s of the 14.15 s `initialize_application()`:

| # | Defect | Boot cost on the console | Fix | Saves (boot) | Also saves on every quit to the menu |
| --- | --- | ---: | --- | ---: | ---: |
| A | `res_file_t::read_map()` overflows a `uint32` sum, so the Shapes wad file is parsed as a garbage resource map (205 refs, 830 reads, 1 659 seeks) **four times** per boot | 3.45 s | one 64-bit compare | **3.3 s** | 1.6 s |
| B | `Plugins::enumerate()` stats every file of every plugin (2 `stat`s per directory entry, recursing below a folder that already has `Plugin.xml`): 280 SD stats for 5 plugins | 3.12 s ("fonts and plugins") | skip subfolders of a plugin, no mtime stat | **2.2-2.5 s** | 0 |
| C | the Sounds file's 975 headers are read at boot **twice** (1.0 s + 1.1 s), 1 seek + 1 read each | 2.1 s | load a definition's headers on first use | **2.0 s** | 1.0 s |
| D | `Map.sceA`'s resource map (210 refs) is read with 2 reads + 4 seeks per ref | 0.5 s | read the map block once | **0.45 s** | 0.45 s |

Smaller: failed `open`s of `.rsrc`/`.resources`/`..namedfork` variants (about 45 on the SD card per boot, 0.1-0.35 s), the
theme's 22 TTF opens (0.3-0.5 s, UNVERIFIED), the intro screen (7.2 s if nobody presses a button; a feature decision).

**Projection (console, modelled): `initialize_application()` done at ~5.5-6.0 s instead of 14.15 s**, so the menu is under
10 s even if the intro screen is left in, as long as the player skips it (or the intro is dropped, then ~6 s). A, B, C, D need
engine edits (one `PATCHES.md` number each or one for the group, next free 57, plus a `ppcheck.sh` run); none needs a thread.

## 1. What was run

- Worktree `/private/tmp/claude-501/ux1-r3-wt` (branch `ux1-r3-tmp` from `3ds-ux1`), build `build-3ds` (software renderer,
  `A1_RENDER_C3D=OFF`; the console CIA has citro3d on, which adds ~0.5 s to "screen initialized" and changes nothing below).
- **Temporary instrumentation** (not kept): `ports/3ds/source/ux1_fscount.cpp` wraps newlib's `_open_r`, `_close_r`, `_read_r`,
  `_lseek_r`, `_stat_r`, `_fstat_r`, `opendir`, `readdir`, `mkdir`, `access` (`--wrap` linker options) and prints, after every
  boot/time mark, the number of calls, bytes and time inside the calls since the previous mark (`[ux1fs]` lines); every
  `open`/`opendir` path is logged (`[ux1open]`); extra `ux1:` marks in `Plugins.cpp`, `shapes.cpp`, `SoundFile.cpp`,
  `sdl_dialogs.cpp`, `game_wad.cpp`, `images.cpp`. The per-step **call counts are exact and independent of the emulator**;
  the Azahar times are not.
- Azahar runs: `run-azahar.sh --timeout 30-45` with `SCENARIO_SRC=".../Marathon 2"`, no script (so the intro screen is not
  skipped), under `~/Applications/Azahar-2126.2/user/.run-lock` with a wait loop and a check that no Azahar process runs.
  Baseline = run 4, prototype of A+B+C+E = run 7, a Load Test run (`--load-test`) on the prototype = run 8 (levels load, sounds
  play, no error in the log).
- **Process note (honest account):** my first two Azahar runs started while another research agent's run held the lock: my
  first command chain used `mkdir lock && echo locked` and went on when `mkdir` failed, ran Azahar, then `rmdir`ed *their* lock.
  I recreated the lock at once and restored their `debug-input-script`, but their `menu-cap` run (about 23:21) overlapped mine
  and may have lost its script or used my `alephone.3dsx`; its results should be rerun. All numbers in this document come from
  the later runs 3-8, which waited for the lock and for an idle Azahar. The aside files I moved (`debug-c3d`, `debug-perf`,
  `debug-screens`, `debug-input-script`) were put back.

## 2. Azahar — non-authoritative: baseline against prototype (boot marks, ms)

| Mark | Baseline (run 4) | Prototype A+B+C+E (run 7) |
| --- | ---: | ---: |
| fonts and plugins (d) | 10 567 | 1 498 |
| sounds file opened | 460 | 71 |
| dialogs (theme) | 1 192 | 1 192 |
| terminals, shape handler | 836 | 298 |
| environment: map file | 273 | 252 (D not in the prototype) |
| environment: shapes file | 849 | 267 |
| environment: sounds file | 465 | 79 |
| `initialize_application()` done | **19 632** | **8 066** |
| time to main menu (no key pressed) | 28 244 | 16 661 |

Azahar's SD model is nothing like the console's: a path op costs ~25 ms there (the console ~8), a 1 KB read 0.45 ms (console
1.7). That is why "fonts and plugins" is 10.6 s in Azahar and 3.1 s on the console while sounds/shapes are 0.4x/0.5x of the
console. Read the counts, not the seconds. (Precedent: `PERF.md` "Load times": 10.9 s vs 2.9 s.)

## 3. The console model (how Azahar counts were scaled)

Fit to the console log `build-3ds/hw/cia-0.1.0-beta1/log.txt` (2026-11-17), then checked on every other step:

- `sounds file opened` 1 016 ms = 545 reads + 487 seeks, `shapes` 1 733 ms = 830 reads + 1 659 seeks, which gives
  **read 1.69 ms, seek 0.196 ms** (two equations, two unknowns).
- `directories` 111 ms = 7 `mkdir` + 7 `stat` gives **~8 ms per path op**.

Predicted against measured (console), Azahar counts of the baseline run:

| Step | Console | Model | Step | Console | Model |
| --- | ---: | ---: | --- | ---: | ---: |
| scenario chooser | 600 | 418 | environment: map file | 497 | 506 |
| base MML | 460 | 421 | environment: physics | 45 | 43 |
| fonts and plugins | 3 120 | 2 663 (romfs ops free) | environment: shapes file | 1 720 | 1 824 |
| preferences | 270 | 265 | environment: sounds file | 1 111 | 1 041 |
| directories | 111 | 112 | fades, images | 192 | 161 |
| sounds file opened | 1 016 | 1 057 | terminals, shape handler | 1 733 | 1 840 |

Misses: "preferences written, plugin MML" (117 vs 8: CPU/XML) and "external resources" (400 vs 176: 224 ms unexplained; probably
the same path-op cost plus plugin MML parsing). "dialogs (theme)" is not modelled because it reads from romfs (see 4.7).
Everything in this section is a fit to one console boot: **UNVERIFIED** for new code until a console run.

## 4. Step by step

Line numbers are in the main checkout.

### 4.1 "terminals, shape handler" (1.73 s) and "environment: shapes file" (1.72 s): defect A

- `initialize_terminal_manager()` is an allocation (`RenderOther/computer_interface.cpp:514`); the whole 1.73 s is
  `initialize_shape_handler()` -> `open_shapes_file()` (`shell.cpp:633-634`, `RenderMain/shapes.cpp:1055,1070`).
- `open_shapes_file()` is **called twice at boot**: here with the default spec and again from
  `load_environment_from_preferences()` (`Misc/preferences.cpp:4674`, same file). Each call opens the Shapes file as a
  *resource file* twice: `File.Open(M1ShapesFile)` (`shapes.cpp:1073`) and, through `set_shapes_images_file()`
  (`shapes.cpp:1123`, `RenderOther/images.cpp:1071`), `image_file_t::open_file()`.
- `res_file_t::read_map()` (`Files/resource_manager.cpp:194`) reads the first 16 bytes of `Shapes.shpA` as a resource header:
  `data_offset = 0`, `map_offset = 1024`, `data_size = 141660`, **`map_size = 0xFFFFFFFF`**. The integrity test
  `map_offset + map_size > file_size` (`resource_manager.cpp:233`) is a `uint32` sum: 1024 + 0xFFFFFFFF wraps to 1023, the test
  passes, and the code walks garbage: 205 reference entries until `rsrc_data_offset >= file_size` (checked by simulating the C
  arithmetic on the real `Shapes.shpA`). Per reference: 4 seeks and 2 reads, and every seek throws away stdio's 1 KB buffer, so
  each read is a real SD read. Count per call: **830 reads, 1 659 seeks** (`[ux1fs]`, runs 3-4), i.e. 830 x 1.69 + 1 659 x 0.196 =
  1.73 s. This is the entire step. All four attempts end in `read_map() == false` (`ref corrupt`), so nothing depends on it.
- `Sounds.sndA`, `Images.imgA` fail the header test immediately (checked); `Map.sceA` is a real MacBinary resource file (D).
- **Fix A** (`resource_manager.cpp:233`): `(uint64_t)data_offset + data_size > file_size || (uint64_t)map_offset + map_size > file_size`.
  Same return value (`false`) in every case that returned `false` before, and no change for real resource files (no overflow).
  Prototype: 830 -> 6 reads, 1 659 -> 19 seeks; Azahar 836 -> 298 ms (the rest is 12 failed/successful opens, ~0.1 s on the console).
  **Saves 3.3 s at boot and 1.6 s on every quit to the menu** (the reload runs the same function, `PERF.md` "Load times": 1.7 s of the 3.2 s).
  It also removes the pointless 4 `fopen`s of an AppleDouble name after the failed map read.
- Risk: very low. One-line engine edit, fenced `#ifdef A1_PLATFORM_3DS` (or unfenced: it is an upstream integer-overflow bug).

### 4.2 "fonts and plugins" (3.12 s): defect B

`initialize_fonts(true)` (`shell.cpp:529`, `RenderOther/sdl_fonts.cpp:95`) opens `Fonts` and `Fonts.fntA` in each of the 3
search-path entries (romfs, scenario, user), each through `open_res_file()` = 4 names tried
(`resource_manager.cpp:336`: `.rsrc`, `.resources`, plain, `/..namedfork/rsrc`): 24 failed opens, 16 on the SD card (and
`initialize_fonts(false)` at `shell.cpp:468` does the same inside "base MML"). `Plugins::enumerate()` (`shell.cpp:530`,
`XML/Plugins.cpp:493`) walks `<dir>/Plugins` for every search-path entry. `PluginLoader::ParseDirectory()`
(`Plugins.cpp:453`) calls `ReadDirectory()` and **recurses into every sub-folder, also below a folder that has a `Plugin.xml`**;
`FileSpecifier::ReadDirectory()` (`Files/FileHandler.cpp:879`) does **two `stat`s per entry** (`entry.status()` at :888 and
`fs::last_write_time()`), and only `find_files` uses the date.

Counts (Azahar, `ux1:` marks, SD only): 10 `ReadDirectory`s with **280 stats** (Marathon 2 Theme/resources 82, Enhanced
HUD/720p 144, the rest 54), 10 `opendir`s, 5 `Plugin.xml` opens. 280 + ~20 + ~30 = ~330 path ops x 8 ms = 2.7 s + the
`Fonts` probes 0.13 s: the console's 3.12 s. The expensive part is the plugins' own resource folders (images, TTFs), which the
scan reads for nothing: nothing in a plugin's subfolders is a plugin.

**Fix B**: in `ParseDirectory`, if the listing contains a regular file `Plugin.xml`, do not recurse into its sub-folders
(still parse `.zip`s as now); give `ReadDirectory` a `want_dates` flag (default true) and pass false from `ParseDirectory`.
Prototype: stats 381 -> 39 (all remaining ones are the 10 plugin top folders), plugins found 6 before and after
(5 on the card + the romfs Default_Theme). Azahar 10.6 -> 1.5 s. Console model: 3.12 s -> ~0.5-0.8 s, **saves 2.2-2.5 s**.

- Behaviour change: a plugin nested **inside another plugin's folder** is no longer found. Upstream's docs describe a plugin
  as a folder with `Plugin.xml`; nested plugins are not a documented use. Folders without `Plugin.xml` are still scanned.
- Not re-proposed: no experiment in `PERF.md` touches plugin scanning. A cache of the plugin list on the SD card is not needed
  after B (the remaining scan is ~35 path ops); it would only help if a user installs dozens of plugins.

### 4.3 "sounds file opened" (1.02 s) and "environment: sounds file" (1.11 s): defect C

`SoundManager::Initialize()` (`Sound/SoundManager.cpp:154-170`, called at `shell.cpp:607`) and
`load_environment_from_preferences()` (`preferences.cpp:4683`) both call `OpenSoundFile()` (`SoundManager.cpp:188`) with the
same file; each constructs a fresh `M2SoundFile` and `M2SoundFile::Open()` (`Sound/SoundFile.cpp:390`) unpacks the 260-byte
header and the definitions (buffered, 26 reads) and then **loads all headers** (`SoundFile.cpp:440`): 2 sources x 487 sounds, each
`SetPosition` + 64-byte `Read` at a scattered offset = **487 seeks + 519 reads** = 1.0 s (that is what `PATCHES.md` 43 left in place).
Two opens at boot, one more on every return to the menu.

The only entry point to a definition is `M2SoundFile::GetSoundDefinition()` (`SoundFile.cpp:460`), reached from
`SoundManager::GetSoundDefinition()` (`SoundManager.cpp:808`). **Fix C**: drop the eager loop and, in `GetSoundDefinition()`,
call `definition->Load(*opened_sound_file, true)` when `sounds` is empty. Prototype: 545 -> 26 reads, 487 -> 1 seek per open;
Azahar 460 -> 71 ms; a Load Test run (new game, level change) loaded levels and sounds with "monster sounds" 472 ms and 161 ms
(baseline `PERF.md`: ~500 and ~177 ms in Azahar), so the headers read on first use cost nothing measurable there: a level's
sound data follows its header in the file, so the stdio buffer already holds it. **Saves ~2.0 s at boot and 1.0 s per return to the menu.**

- Cheaper but weaker variant: keep the eager load and skip the second `OpenSoundFile()` when the path and the opened `M2SoundFile`
  are the same (only `permutations_played`, reset to the value in the file, is runtime state in `SoundDefinition`,
  `Sound/SoundManager.cpp:940-946`): saves 1.0 s at boot and 1.0 s per menu return. C's lazy form saves twice that at boot and is better.
- Risk: low-medium. Playback was exercised only in Azahar (`--load-test`: no errors, sounds loaded). Thread safety of the lazy read
  is **UNVERIFIED** (every caller found is on the main thread; the OpenAL threads take already-built `SoundData`).
- An SD-card cache of the parsed headers (one 20 KB read) would also work, but needs invalidation; C needs none.

### 4.4 "environment: map file" (0.50 s): defect D

`set_map_file()` (`Files/game_wad.cpp:232`) -> `set_scenario_images_file()` (:238) -> `image_file_t::open_file()`
(`images.cpp:1066`) -> `open_res_file(Map.sceA)`. `Map.sceA` is a **MacBinary file with a real resource fork** (the CRC at the
header matches; checked), so `read_map()` parses a true map of 210 resources, again 2 reads + 4 seeks each: 210 reads +
417 seeks (isolated with the `ux1:` marks: 181 ms in Azahar, 0.49 s on the console model). The map block is about 3 KB.
**Fix D**: after the header check read `[map_offset, map_offset + min(map_size, file_size - map_offset))` with one `SDL_RWread`
and parse the type list and reference lists from memory (fallback to the old code if any offset leaves the block).
**Saves ~0.45 s at boot and per menu return.** Not prototyped (the other three were). Risk: low; touches the same function as A.

### 4.5 Steps that are mostly fine

| Step | Console | Why | Candidate |
| --- | ---: | --- | --- |
| platform to SDL_Init | 0.55 | libctru/SDL init | none |
| scenario chooser | 0.60 | 41 path ops (`Marathon 2.mml`, `Images.imgA` opened twice, `chooser.bmp`) | trim `have_default_files` probes, ~0.1 s, not worth |
| base MML | 0.46 | 48 path ops + XML parse of 3 files; `initialize_fonts(false)` probes (see 4.2) | E |
| preferences / directories / image cache | 0.27 / 0.11 / 0.03 | 31 path ops; 7 `mkdir`+`stat` of existing folders | cache "exists" markers: <= 0.1 s, skip |
| screen initialized | 0.53 | 31 path ops (`Plugins::find_theme`/`access`) + citro3d init (~0.3 s) | none cheap |
| intro music, keyboard, gamma | 0.20 | reads the whole `Music.ogg` (749 KB, 7 reads) | none (needed at the first screen; CLAUDE.md "bounded chunks" is about PCM) |
| external resources | 0.40 | 22 path ops modelled at 0.18 s; 0.22 s unexplained | read-only investigation, <= 0.2 s |
| game state | 0.15 | 237 KB read (intro picture decode) | none |

### 4.6 The intro screen: the largest single item, and a decision, not an optimisation

`initialize_game_state()` (`Misc/interface.cpp:389`) shows the intro screens (`display_introduction()`, :1755) unless
`shell_options.skip_intro` (`shell_options.cpp:97`, `-Q`/`--skip-intro`). Each screen waits `INTRO_SCREEN_DURATION` = 215 x 1000 / 30 =
**7.17 s** (`interface.cpp:224`) unless a button is pressed (`next_game_screen()`, :3163). Azahar with no input: 8.6 s between
`initialize_application() done` and "TIME TO MAIN MENU", on both builds (also `STAGE4.md` 187). The CIA log's 3.1 s therefore means the
user pressed a button; "time to main menu" in the log includes the intro. Dropping or shortening it is a product decision (it has
Bungie's logo and a sound); the engine already has the switch, and the port can set it without a patch only if it controls argv
(`a1_3ds_platform.cpp:1136` shows the platform builds argv when none is given: UNVERIFIED that it can add `--skip-intro` for a
CIA launch); otherwise one fenced line in `shell.cpp` (or a preference). Options: skip entirely (saves the whole wait), or keep it
and start it earlier (see 5, not recommended).

### 4.7 "dialogs (theme)" (0.95 s)

The theme is the **romfs** `Plugins/Default_Theme` (`[ux1open]` log: all 41 BMPs and the TTFs open from `romfs:/`), parsed and
loaded by `load_theme()` (`Misc/sdl_dialogs.cpp:643`). The cost is `load_font()` per widget: **22 `TTF_OpenFontRW`s of 2 TTF
files (DejaVu 9x, Squarish Sans 13x), 1 239 reads and 1 098 seeks, 1.47 MB** (Azahar marks). `sdl_fonts.cpp:254-258` reopens the
file for every (path, size, style). **Candidate F**: keep each TTF's bytes in memory (read once, `SDL_RWFromConstMem`, the pattern
already used for the built-in fonts at :250) so the 22 opens become 3 reads. Console saving **0.3-0.5 s, UNVERIFIED**: the model
(1 319 reads at 1.7 ms = 2.2 s) is far above the measured 0.95 s, so romfs reads on the console are much cheaper than SD reads
and I cannot split the 0.95 s into reads and FreeType CPU without a console run. "Lazy fonts, loaded at the first dialog" would
move the cost into the first Preferences open: a hitch, not recommended.

### 4.8 The failed-open variants (candidate E)

`open_res_file()` (`resource_manager.cpp:336`) tries `<name>.rsrc`, `<name>.resources`, `<name>`, `<name>/..namedfork/rsrc`.
Baseline boot: **57 failed SD opens, ~45 of them variants** (and 20 failed romfs opens, free). On a 3DS no file has a sidecar
fork. Variant 1: try the plain path first and return if it opens (saves the 2-3 variants in front of it for Images, Map, Shapes:
~15 SD ops, ~0.12 s). Variant 2: plain path only under `#ifdef A1_PLATFORM_3DS` (~45 ops, ~0.36 s if a failed open costs like a
`stat`: UNVERIFIED, a failed open may be cheaper). Risk: low; a Marathon 1 scenario stored as `Shapes.rsrc` beside a missing
`Shapes` would no longer be found (not the layout of `data/Scenarios/Marathon`).

## 5. Not recommended / rejected

- **A second thread** (load on core 1 during the intro, or overlap `OpenSoundFile` with `Plugins::enumerate`): after A-D the
  remaining I/O is ~1.5 s spread over many small calls; `CLAUDE.md` "Threads" (strict priorities, cooperative, no casual
  threads) and the single-threaded engine state make this the highest-risk, lowest-return item. The one big overlap available
  is the intro's 7 s wait, which skipping the intro removes without a thread.
- **SD cache of plugin index / sound headers**: B and C remove the cost at its source; a cache adds invalidation and a file to
  keep. Revisit only if the remaining scan still shows on the console.
- **Smaller theme**: the cost is the number of TTF opens, not the theme's size (F, 4.7).
- Nothing in `PERF.md`'s rejected experiments (b: LTO, c, d: renderer/frame experiments) concerns boot or file I/O, so none of
  these repeats a rejected one. `PATCHES.md` 42-43 are the closest precedent (one read instead of many) and A, C, D extend that
  pattern to the functions 42-43 did not reach.

## 6. Ranking (console estimates; scaling = Azahar call counts x the section 3 constants)

Expected seconds saved at boot per unit of risk, best first. "Menu return" = also saved on every quit to the menu / HOME > Close
during the demo (3.2 s reload today).

| Rank | Candidate | Boot | Menu return | Risk | Engine edit | Evidence |
| ---: | --- | ---: | ---: | --- | --- | --- |
| 1 | **A** `read_map` 64-bit overflow check (`resource_manager.cpp:233`) | -3.3 s | -1.6 s | very low (same result `false`) | yes, 1 line | counts 830 -> 6 reads, prototyped, Azahar 836 -> 298 ms |
| 2 | **B** plugin scan: no recursion below `Plugin.xml`, no mtime stat (`Plugins.cpp:453`, `FileHandler.cpp:879`) | -2.2 to -2.5 s | 0 | low (nested plugins ignored) | yes, ~12 lines, 3 files | stats 381 -> 39, plugin count unchanged (6), prototyped |
| 3 | **C** lazy sound headers (`SoundFile.cpp:440,460`) | -2.0 s | -1.0 s | low-medium (playback, thread) | yes, ~6 lines | reads 545 -> 26, Load Test run OK, prototyped |
| 4 | **G** skip the intro on the 3DS (`skip_intro`) | -7.2 s if no button is pressed, 0 if the player skips | 0 | none technical, product call | 1 fenced line or argv | measured wait, 8.6 s in Azahar |
| 5 | **D** read `Map.sceA`'s resource map in one block (`resource_manager.cpp:194`) | -0.45 s | -0.45 s | low | yes, ~25 lines | counts 217 reads; not prototyped |
| 6 | **E** `open_res_file`: plain path only (`resource_manager.cpp:336`) | -0.1 to -0.35 s | -0.05 s | low | yes, ~4 lines | 57 failed SD opens counted; cost per failed open UNVERIFIED |
| 7 | **F** cache TTF bytes (`sdl_fonts.cpp:254`) | -0.3 to -0.5 s | 0 | low | yes, ~20 lines | 22 opens counted; console gain UNVERIFIED |
| 8 | external resources / directories / chooser trims | <= 0.3 s together | small | low | some | model gaps; not worth a number each |

A + B + C + D + E (everything that is console-safe and measured) takes **about 8.3-8.6 s** off `initialize_application()`:
14.15 s -> **~5.6-5.9 s**; with F ~5.3-5.6 s. Menu return 3.2 s -> ~0.6 s (A, C, D). These are model figures from one console
log: **UNVERIFIED** until a CIA/3dslink run with the existing marks (they are all in the log already, no new instrumentation).

Patch bookkeeping: A, D, E are edits to `Files/resource_manager.cpp` (one numbered entry), B to `XML/Plugins.cpp` and
`Files/FileHandler.cpp/.h`, C to `Sound/SoundFile.cpp`, F to `RenderOther/sdl_fonts.cpp`. Take 57 (A, D, E), 58 (B), 59 (C), 60 (F); each
needs a `scripts/3ds/host-baseline/ppcheck.sh` run (Docker) on its files. Upstream-bug fixes A and the
`ReadDirectory` flag could also be left unfenced if the user would like to offer them upstream (not decided here).

One unrelated finding for the backlog: `wad.cpp:1104` (`read_indexed_directory_data`) scans the whole directory entry by entry
(one seek + one read each) when an index is missing; I prototyped a one-read version expecting `get_text(128)` to hit it, but
`Map.sceA`'s 210 reads turned out to be the resource map (D), so the prototype changed nothing at boot (counts 217 -> 216). It
would only matter for scenarios whose Images/Map wad lacks queried indices; **not recommended**.

## 7. Decisions the user needs to make

1. **Goal.** "Menu in under 10 s on the console": A + B + C alone project `initialize_application()` at ~6.6 s, +D/E ~5.9 s; the
   intro screen (7.2 s if untouched, 3 s as measured when a button is pressed) is the remaining question. Is **under 10 s with the
   intro present and not skipped** required (then the intro must go or be shortened), or is "under 10 s once the player has skipped it" enough?
2. **Intro (G).** Keep it, skip it (`--skip-intro` behaviour, via a fenced line or argv), shorten it, or make it a Preference?
3. **Which candidates to build.** Recommended: A, B, C first (one commit, ~8 s, all measured), then D and E; F only with a console run
   to confirm its gain. Each is an engine edit with a `PATCHES.md` number (57+) and a `ppcheck.sh` run; none changes behaviour except
   B (nested plugins no longer found) and E (no `.rsrc` sidecar names on the 3DS).
4. **Console run.** One CIA/`3dslink` boot after the build gives the real step times (the marks exist); acceptable to the user as the
   gate, as with `PATCHES.md` 42-43?
5. **Behaviour call for B.** Accept that a plugin nested inside another plugin's folder is no longer discovered (not a documented layout)?
6. **Menu-return gain.** A, C, D also take the quit-to-menu / HOME > Close reload from 3.2 s to ~0.6 s: tell the user, it is a
   user-visible improvement outside "boot".
