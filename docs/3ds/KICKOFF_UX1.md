# Paste this into a fresh Claude Code session started in the main checkout

(`/Users/dashielashie/Desktop/Aleph_3ds`, branch `3ds-port`. Written 2026-11-20 after release `0.1.0-beta1`
(`docs/3ds/RELEASE.md`). Earlier kickoffs of a similar shape: `KICKOFF_M9_FIX.md`, `KICKOFF_M6B.md`.)

---

This session works through **UX1**, three user-facing improvements to the Aleph One 3DS port, one after the other. It runs
in two phases:

- **Phase R (research):** launch **three Sonnet research agents in parallel**, one per item. Each writes its findings to a
  file. I then decide the open questions from their findings.
- **Phase I (implementation):** build the items **one at a time, in the order below**. Each item gets **at most two critic
  rounds**.

Do **not push**. Work on a new branch **`3ds-ux1`** made from `3ds-port`. It is merged back into `3ds-port` only when I say so.

| # | Item | One line |
| --- | --- | --- |
| U1 | **Deeper sky in 3D** | the sky (landscapes) sits further behind the screen than the farthest walls |
| U2 | **Custom main menu** | top screen: the scenario's usual menu background with only the logo; bottom screen: the menu buttons, driven by D-Pad/A and touch |
| U3 | **Boot time** | find out what can still be cut from the ~15 s to the main menu, and cut what measures well |

## Ground truth to start from

- **U1.** The M9 fix put every landscape at `kWLandStereo = kWMax` (32 767, `core/stereo.h`). The console's PICA draws no polygon
  whose vertices all carry `w` near 2^24 (CLAUDE.md "PICA vs Azahar"; design section 7, "M9 fix: the sky bleed"). The sky
  therefore shifts `P·(1 − w0/32767)` = 0.969 P, which is the depth of the farthest walls. The shift model is
  `shift = e · P · max(1 − w0/w, −near)`, so `w` cannot push the sky any deeper. A deeper sky needs **a landscape-only extra
  shift** (or a larger `stereo_k`, which moves everything). Interacts with:
  - `stereo_edge`: the polygons are extended past the view edge by the expected shift, and a larger sky shift needs a larger
    extension, or the per-eye edge strip comes back;
  - the ramp (`stereo_ramp`);
  - the gap fill (`stereo_fill`).

  My wish, from the M9 console check: the sky "a bit further back, if possible". Decisions D1-D4 (`KICKOFF_CONSOLE_M9.md`)
  stay as they are.
- **U2.** Today the main menu is the engine's 640x480 screen:
  - `interface.cpp` `display_screen(MAIN_MENU_BASE)`, :1363;
  - the pressed-button pictures are `MAIN_MENU_BASE + pressed`, :2526;
  - clicks go through `handle_interface_menu_screen_click()`, :3340;
  - existing 3DS fences at :208, :1354, :1374, :2414-2505 and :2815.

  The screen is halved onto the top screen. The bottom screen shows the libctru console legend, and a touch there acts as a
  mouse over the top screen's menu (`input_3ds.cpp`:491). The scenario's **Images** file holds the menu picture, and in
  Marathon 2 the buttons are painted into that picture. The menu demo (attract mode) and the chapter screens use the top screen.
  - **What I want:** the top screen shows the usual background with only the logo, no buttons. The bottom screen holds the
    menu: D-Pad up/down to move, A to choose, and a tap on an entry chooses it.
  - **Unchanged:** dialogs (Preferences, ...) stay 640x480 on the top screen with touch as today. The 400x240 menu layouts are
    a separate backlog item (`NEXT-SPRINT.md` B 10), not this one.
  - It must also work with **Marathon Infinity and Marathon 1** (`data/Scenarios/`, fetched 2026-11-17), whose menu pictures
    differ. A scenario the port cannot split must fall back to the full picture on the top screen.
- **U3.** The console boot timeline (CIA, 2026-11-17, `build-3ds/hw/cia-0.1.0-beta1/log.txt`) reaches the end of
  "environment: sounds file" at **13.6 s**:

  | Step | Time |
  | --- | ---: |
  | platform → SDL_Init | 0.55 s |
  | scenario chooser | 0.6 s |
  | base MML | 0.46 s |
  | **fonts and plugins** | **3.1 s** |
  | preferences | 0.27 s |
  | sounds file opened | 1.0 s |
  | screen initialized | 0.5 s |
  | dialogs (theme) | 0.95 s |
  | **terminals, shape handler** | **1.73 s** |
  | environment: map | 0.5 s |
  | environment: **shapes file** | **1.72 s** |
  | environment: **sounds file** | **1.11 s** |

  It was 41.8 s before `PATCHES.md` 42-43 (`PERF.md` "Load times"; `NEXT-SPRINT.md` B 3). The marks are already in the log
  (`PATCHES.md` 41).

## Phase R: three research agents (parallel, Sonnet)

Launch them in **one message** with the Agent tool: `subagent_type: "general-purpose"`, `model: "sonnet"`, one per item. Each
prompt includes:
- the item's "Ground truth" paragraph above;
- the files to read first;
- the questions below;
- these rules:
  - **Read-only on the source.** Write only to its own file: `docs/3ds/research/UX1-R1-sky.md`, `-R2-menu.md`, `-R3-boot.md`.
  - No commits.
  - **Azahar runs only under the shared-card lock** (`mkdir ~/Applications/Azahar-2126.2/user/.run-lock` … `rmdir`). Move a
    stale `debug-c3d`, `debug-perf` or `scenario.txt` aside first and restore it after the run.
  - Label results "Azahar — non-authoritative".
  - Cite `file:line` for every claim. Mark anything unverified **UNVERIFIED**.
  - Never guess about citro3d/PICA: read `$DEVKITPRO/libctru/include`, `citro3d.h` and `c3d/*`.

The agents run on their own. When all three have reported, I read the files, and you summarise them for me with the decisions
each one needs.

**R1 (sky):**
- Where is the shift applied? (world shader `shaders/*.v.pica` uniforms, `back/stereo.cpp`, `core/stereo.h`)
- How can a landscape-only extra shift be done **without** touching `w`? Candidates: a separate uniform for landscape draws, or
  a per-draw shift in the replayed draw list.
- What does `stereo_edge` need to cover the larger shift?
- How does a deeper sky interact with the ramp, the fill passes, `stereo_check` and the sky-bleed negative control
  (`stereo_land_w`)?
- What is the comfort limit? Total parallax at slider 1 today is 6 px per eye (`stereo_k 96`). Are there 3DS guidelines? Cite a
  source or mark it **UNVERIFIED**.
- Propose 2-3 candidate depths and the test key to compare them.

**R2 (menu):**
- Map the whole main-menu flow:
  - drawing (`display_screen`, `draw_button`, the interface rectangles and whether MML can override them);
  - clicks and keys;
  - fades (`interface_fade_out(MAIN_MENU_BASE, …)`);
  - the demo timer and attract mode;
  - the return from a game, from dialogs and from HOME/sleep;
  - cheat keys;
  - which entries exist on 3DS (network ones are compiled out: `A1_NO_NETWORK`).
- Find out whether the buttons can be **removed from the top picture**. Options: a clean copy in the Images file, a crop of
  the logo region, drawing the background without the button layer, or MML or theme data. Answer for M2, Infinity and M1, with
  captures. Which scenarios need the full-picture fallback?
- Bottom screen:
  - who owns it during menus (`bottom_3ds.cpp`, `input_3ds.cpp` `bottom_game()`, the legend);
  - how to draw a list there (the port's own 320x240 framebuffer writes, as the HUD does; SDL_ttf with the theme font?);
  - how to give it back for dialogs, the demo, chapters, HOME and sleep.
- Which engine edits are unavoidable? Each one costs a `PATCHES.md` number and a ppcheck run. Prefer port code.
- Propose 2 visual styles (sketches as ASCII or a capture) for me to choose from.

**R3 (boot):**
- Read the console timeline above, then re-measure in Azahar with the existing marks.
- Split the three big steps further. Add **temporary** marks if needed and remove them afterwards.
  - "fonts and plugins": `Plugins::enumerate()`, the MML parse, the TTF loads;
  - "terminals, shape handler";
  - "shapes file" and "sounds file".
- For each step: what it does, whether it is needed before the menu, and one or more candidates with an estimated saving:
  - lazy loading after the menu shows;
  - one read instead of many (the pattern of `PATCHES.md` 42-43);
  - a cache on the SD card (for example a plugin index);
  - a parallel load on the second core, but no casual threads (CLAUDE.md "Threads");
  - a smaller theme.
- Check `PERF.md` for experiments that were already rejected.
- Rank the candidates by expected seconds saved per unit of risk. Say which need an engine edit.

## Decisions I make after Phase R (ask me in one message)

- **U1:** which candidate depth or depths to build and compare; the comfort ceiling.
- **U2:** the visual style; the entries and their order; what the top screen shows during the demo; the fallback per scenario;
  whether B or START does anything on the main menu.
- **U3:** the goal (my starting point: **the menu in under 10 s on the console**) and which candidates to build.

## Phase I: one item at a time (U1, then U2, then U3)

For each item:

1. Write a short spec section into the right doc:
   - U1 → `CITRO3D_DESIGN.md` section 7, "U1: deeper sky";
   - U2 → a new `docs/3ds/MENU.md`;
   - U3 → `PERF.md` "Boot time, UX1".

   The section includes the change, its gates, the negative controls and the console runbook.
2. Build it. For U1 use the `c3d-implementer` agent (it is a renderer change). Build U2 and U3 in this session.
3. **Critic, at most two rounds.** Run `c3d-critic` (effort medium) on the spec and the commit together.
   - Round 1: fix what it finds.
   - Round 2 is the last one. Anything still open goes to me as a recorded open point; there is no third round.
4. Run Azahar gates on both backends where they apply, with 0 warnings. On the OFF build (`A1_RENDER_C3D=OFF`),
   `arm-none-eabi-nm … | grep -ciE 'citro|C3D_|a1_c3d'` must print 0.
5. Commit `3DS port: UX1 <Un>: <summary>` on `3ds-ux1`. Add a console runbook to `NEXT-SPRINT.md`.
6. Run the console check with me, or leave it as a runbook if I am away. Then move to the next item.

**Gates per item (at least these; the specs add more):**

- **U1:**
  - every existing stereo gate still passes (`stereo_check`, the sky-bleed control `stereo_land_w 16777216`, the edge-strip
    control);
  - sky disparity measured from left/right captures equals the designed value ± 1 px;
  - no edge strip at the new depth;
  - mono frames are pixel-identical to before;
  - @60 holds on L0/L6/L20 in Azahar;
  - on the console, I judge comfort and the bleed and edge controls.
- **U2:**
  - the menu works with D-Pad/A alone and with touch alone;
  - every entry opens what it did before;
  - dialogs, the demo, chapters, HOME, sleep and return-from-game all leave both screens right;
  - M2, Infinity and M1 each show either a clean top screen or the fallback;
  - the Classic layout and the Software renderer are unaffected;
  - no stereo on menus (flat, as today).
- **U3:**
  - each change is measured before and after: Azahar, then the console (the console decides);
  - keep a change only if it saves at least 0.3 s on the console and changes nothing visible;
  - the boot log's marks stay in place.

## Rules that bite here

- Engine edits (anything under `Source_Files/`) are fenced with `#ifdef A1_PLATFORM_3DS`, get a `PATCHES.md` number (**next
  free: 57**), and pass `scripts/3ds/host-baseline/ppcheck.sh "<changed files>" "<TUs>"`. That needs Docker: check it with a
  plain `docker ps`; there is no `timeout` command on this Mac.
- Port code stays in `ports/3ds/`. Engine TUs never include `<3ds.h>`.
- Measure before and after (rule 1). Azahar does not model cache misses (it overstates `render`, understates copies), so the
  console decides speed and boot time.
- Keep every constant-`w` primitive at `kWMax` or below (the sky-bleed trap). A deeper sky must not come from a larger `w`.
- The menu runs on the main thread. Rendering and citro3d belong there; add no threads without a measurement that needs them.
- Delete `debug-*` files from the card (console and Azahar) at the end of every session.
- If I am away: Azahar work, code, tests and docs only. Write console work up as a runbook and ask nothing mid-run.
- Back up the bundle after approved commits (`STAGE5-PREREQS.md` section 8). Update the project memory.

## Afterwards

Report per item:
- what was built;
- the gates;
- the critic's open points, if any were left after round 2;
- the console result.

Then ask me about merging `3ds-ux1` into `3ds-port` and about a `0.1.0-beta2` (with the chime: candidates in
`build/release/chimes/`). Do not push.
