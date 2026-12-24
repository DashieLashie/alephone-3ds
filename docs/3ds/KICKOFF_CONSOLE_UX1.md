# Paste this into a fresh Claude Code session started in the main checkout

(`/Users/dashielashie/Desktop/Aleph_3ds`, branch **`3ds-port`**. Written 2026-11-30 after UX1 was built and Azahar-gated
(`KICKOFF_UX1.md`, `research/UX1-DECISIONS.md`); **brought up to date 2026-12-24**, after the Marathon 1 session.)

## Where things stand (2026-12-24)

**Done on 2026-12-23** (all on `3ds-port`; UX1 and Marathon 1 are merged and pushed to the fork):

- **Marathon 1's console check passed** (session M1): 60.5 fps on L0/L6/L20, save/load, Classic, level music. `M1_HUD.md` "Console".
- **The once-a-second stats hitch fixed** (`PERF.md` "The stats hitch in shipping builds"): without a `debug-c3d` file there are no
  once-a-second `[c3d]` stats lines. The final lines at exit are still written, and a `debug-c3d` file still has the stats unless it says
  `quiet 1`, so the checks below read what they always did.
- **`0.1.0-beta2` published**: beta1 plus that fix only (`RELEASE.md`). It has neither UX1, M1 nor the 60 fps default.
- **Framerate Target defaults to 60** on a New 3DS with the GPU renderer (`PATCHES.md` 67); no level music reload without sound (66).

**Next, in this order:**

1. *Small, optional:* the user installs the **beta2 CIA** with FBI over beta1: boot, sound, HOME > Close (that CIA has never run on
   a console). Record in `RELEASE.md`.
2. **Session B** (boot, menu, preference; recommended first: every player sees these). Ask whether to upload Infinity (56 MB,
   about 6 min at the 162 KiB/s measured) or to skip U2 step 3's Infinity half.
3. **Session S** (stereo), on another day.
4. **`0.1.0-beta3`**: the first release with M1, the new menu and the 60 fps default. Before it: the README
   (`release-readme.txt`) should say that Marathon 1 is supported; the user picks a banner chime or keeps silence.
5. Then the next milestone, bundled game data (`BUNDLE_DATA.md`: open choices at its end).

**The console's card now** (restored and compared 2026-12-24): starts Marathon 2 (`scenario.txt` has no folder line); no `debug-*`
file; `/3ds/alephone.3dsx` is the user's copy from before the M1 session (**old: has the hitch, no M1 HUD**) and the installed CIA is
beta1; `Marathon 2 Preferences`: GPU, 60 fps, HUD + Map. New: `Marathon/` (M1's data), `Marathon Preferences` (60 fps) and one M1 save.
No Infinity data. Every 3dslink launch overwrites `/3ds/alephone.3dsx`: save it first, and ask what to leave there at the end.

---

This session runs **the pending console checks** of the Aleph One 3DS port with me at the console. Nothing here is built
from scratch: every check has a runbook in `docs/3ds/NEXT-SPRINT.md`, and this file says which ones, in what order, with
which binaries, and what has changed since each runbook was written. **Do not push** unless I say so.

## Read first

1. `CLAUDE.md` (rules, traps, "Testing on the console").
2. `docs/3ds/NEXT-SPRINT.md` "How to drive the console": netloader, `3dslink -a IP` under `script -q`, ftpd, stale processes.
3. The runbooks named below, in full, before the session that uses them.
4. The memory notes `ux1-status` and `m1-support-status`.

## What is being checked

UX1, built on `3ds-ux1` (HEAD `a46ab0b1b`), now part of `3ds-port`:

| Item | Commits | Critic | Azahar | Spec / results |
| --- | --- | --- | --- | --- |
| U1 deeper sky (`stereo_sky`, default 130) | `2c8b5f53d`, `c9e579605` | APPROVE r1 | all gates pass | `CITRO3D_DESIGN.md` 7 "U1", `PERF.md` "UX1 U1 - deeper sky" |
| U2 bottom-screen main menu (style B) | `746be9184`, `4d5dc0108` | APPROVE r2 | all gates pass | `MENU.md`, `PATCHES.md` 57 |
| U3 boot time (fixes A-E) | `681356ab9`, `a46ab0b1b` | APPROVE r2 | M2 init 19.7 -> 8.5 s | `PERF.md` "Boot time, UX1", `PATCHES.md` 58-60 |

Open points the console decides: U1's default and the seam beside the sky; U2's fill look and its boot cost (~0.6 s in Azahar:
an SD cache of the cleaned picture if the console shows > 0.3 s); U3's saving per fix and whether fix F (TTF cache) is needed.

## The checks (all in `NEXT-SPRINT.md`)

| # | Runbook | State | Time |
| --- | --- | --- | --- |
| 1 | "U1 console check" | not run | ~30 min, 9 launches + bench |
| 2 | "M9 fix console check", the "Still to run" list at its head | partly run 2026-11-15 | ~35 min |
| 3 | "U3 console check" | not run | ~20 min, 3-6 boots |
| 4 | "U2 console check" | not run | ~25 min, 4 launches |
| 5 | "M8 console check" | not run (deferred 2026-11-08) | ~15 min |
| 6 | "M6b console check" | not run (deferred 2026-11-08) | ~25 min |
| opt | M3 step 3 (L08 film), M4 step 3's software rerun + Classic, M5 static by eye | leftovers of checks marked run | ~15 min |
| skip | "B-b console runbook", "M1 console check" (full) | B-b is merged and M6 measured direct mode; M1's short check passed | - |

**Two sessions left** (I tire after about 75 min of stereo):

- **Session S (stereo): 1 then 2.** Both need the 3D slider and comfort judgement; U1's bench (step 4) and the M9 fix bench
  (step 3) can share launches only if the configs match, which they do not: run both.
- **Session B (boot, menu, preference): 3, 4, 5, 6.** U3 first, while the Preferences file is untouched (U3 compares boots); then
  U2; then M8 and M6b, which change the Preferences.
- **Session M1 (Marathon 1, ~40 min, 6 launches):** `NEXT-SPRINT.md` "M1 HUD console check", independent of the other two; it has
  its own builds, card setup and records. **Run 2026-12-23: passed.** M1's data is on the card now,
  so U2 step 3 only lacks Infinity's.

Ask me which session to start with. Before each launch, tell me which files go on the card and what to do with the console.

## Binaries (updated 2026-12-24)

The two C3D builds were made on 2026-12-23 from the code of **`779f5acfe`**, the last code change (later commits are docs). They hold
UX1, M1's HUD and patches 66-67; M1's hooks act only with M1 shapes, so the M2 paths are UX1's. Say so in the records.
**Before a session:** `git status --short -- Source_Files ports` and `git diff --stat 779f5acfe HEAD -- Source_Files ports` both print
nothing; otherwise rebuild those two and note the commit. (File dates mean nothing here: branches were switched since.)
**Do not rebuild `build-3ds-u3`:** it is the build of 2026-11-22, UX1 without M1, the matching partner of U3's frozen reference; a
rebuild would change one side of the comparison only. A frozen copy of its `.3dsx` is
`build-3ds/hw/ux1-ref/alephone-u3-frozen-2026-11-22.3dsx` (and in `~/Documents/Aleph_3ds-backups/ux1-ref/`).

| Build | Options | Used by |
| --- | --- | --- |
| `build-3ds-c3d-prof/alephone.3dsx` | C3D + profile | U1, M9 fix, M8, M6b, the M3-M5 leftovers (`$H/m1/run.sh`) |
| `build-3ds-u3/alephone.3dsx` | software, release | U3 (the U3 side), **U2 launches 1-3** |
| `build-3ds-c3d/alephone.3dsx` | C3D, release | U2 launch 4 |
| `build-3ds/hw/ux1-ref/alephone-u2-4d5dc0108.3dsx` | software, frozen, U2 without U3 | U3's reference only |

Corrections to the runbooks' build lines:

- **U2** names `build-3ds-u2`: do not use it (built before U2's critic fix `4d5dc0108`, then relinked with part of U3). Use
  `build-3ds-u3` (U2 + U3) for launches 1-3. The fill cost read there is the same code.
- **M9 fix, M8, M6b** name the tags they were written for (`port-stage10-M8`, ...): use `build-3ds-c3d-prof` at HEAD instead;
  everything they test is in it. The sky now sits at `stereo_sky 130` in every config that does not set it (all the
  `m9*` configs): the M9 fix figures are therefore with the deeper sky. Say so in the record.
- **U3**: the runbook says to rebuild `build-3ds-u3` first. **Don't** (above); check the reference before the session:
  `$DEVKITARM/bin/arm-none-eabi-nm -C build-3ds/hw/ux1-ref/alephone-u2-4d5dc0108.elf | grep -c 'ReadDirectory.*, bool)'` prints
  0, and the same on `build-3ds-u3/alephone.elf` prints at least 1 (the positive control). A copy of the reference is in
  `~/Documents/Aleph_3ds-backups/ux1-ref/`.
- **M8** was written when the Renderer preference defaulted to Software. Since `24e827ede` it defaults to GPU, so step 1
  ("switch on in the dialog") first needs Renderer = Software, ACCEPT, relaunch, then the switch to GPU as written. Step 3
  (Brightness) is obsolete: skip it, as the runbook says.

Helpers: `H=/Users/dashielashie/Desktop/Aleph_3ds/build-3ds/hw` (not in git). `$H/m1/run.sh BUILD TAG` (launch + transcript; until
2026-12-23 it sent the old `stage10-c3d` worktree's build, now the main checkout's; `W=DIR` overrides),
`$H/sprint8/debug-perf-L0` / `-L6` / `-L20` (benchmark flag files). C3D configs: `scripts/3ds/tests/c3d/*.cfg`, each copied to
the card as `/3ds/alephone/debug-c3d`. Plugins: `scripts/3ds/tests/plugins/` (Fade Test, Liquid Test, Terminal Test).
`$H/sprint8/launch.sh IP 3DSX TRANSCRIPT` is what it calls: run it in the background, it waits up to 10 min for the netloader.
Card access: `scripts/3ds/sd-ftp.sh IP ls|get|put|putdir|touch|rm|mv`. Keep logs and transcripts in `$H/ux1-console/`.

## Before the first launch of a session

1. Ask me for the console's IP (last known 192.168.100.72) and to start **ftpd** first (ftpd and the netloader cannot run at once).
2. **Save the card's own state** to `$H/ux1-console/card-before/`: `scenario.txt` (if present), every `* Preferences` file, and
   a listing of `/3ds/alephone/`. Any `debug-*` file already there: copy it aside, delete it, tell me.
3. **U2 step 3 needs Infinity and Marathon 1 data on the console's card** (folders `/3ds/alephone/MarathonInfinity/` and
   `/3ds/alephone/Marathon/`, the names `scenario.txt` points to). Marathon 1 is there since 2026-12-23; Infinity is not, and was only ever tested in Azahar. If one is missing,
   ask me before uploading (`sd-ftp.sh IP putdir "data/Scenarios/Marathon Infinity" /3ds/alephone/MarathonInfinity`, 56 MB;
   `data/Scenarios/Marathon` -> `/3ds/alephone/Marathon`, 33 MB; several minutes each), or skip step 3. Compare with the Azahar
   card (`~/Applications/Azahar-2126.2/user/sdmc/3ds/alephone/`) for the layout.
4. Then I close ftpd and press **Y** in the Homebrew Launcher for each launch.

## Recording

Results go where each runbook says, in the style of the existing console sections ("Stage 10 M9 fix — console"):

| Check | Record in |
| --- | --- |
| U1 | `PERF.md` "UX1 U1 - deeper sky", new sub-section "U1 - console"; the chosen default (if not 130, the runbook's End lists every place to change) |
| M9 fix | `PERF.md` "Stage 10 M9 fix — console"; tag `port-stage10-M9b` only if I agree both defects are fixed (tags are local; no push) |
| U3 | `PERF.md` "Boot time, UX1", new sub-section "console": per-step times for reference vs U3, the 0.3 s verdict per fix |
| U2 | `MENU.md`, new section "Console"; the fill's cost also in `PERF.md` "Boot time, UX1" |
| M8 / M6b | `PERF.md` "Stage 10 M8 — console" / "Stage 10 M6b — console", and the design's status lines |

Update each runbook's head line ("**Run on the console 2026-MM-DD** ..." or "Run partly ..."), as the earlier ones do. One
commit per finished check, subject `3DS port: UX1 console: <check> (<one-line result>)`, on `3ds-port`.

## Decisions to ask me (one message, after the check that raises them)

- U1: the default (115 / 130 / 150, or another); whether the seam beside the sky is acceptable.
- U2: does the fill read as part of the picture; touch targets big enough; if the fill costs > 0.3 s, build the SD cache now?
- U3: if init is still >= 10 s or a step dominates, build fix F (TTF cache) or something else?
- M9 fix: tag `port-stage10-M9b`?
- At the end of all checks: cut `0.1.0-beta3` (`RELEASE.md`)? Which chime (candidates A-D in `build/release/chimes/`; beta1 and
  beta2 shipped without one)?

A defect found on the console: record it, stop that check, tell me, and ask before fixing (a fix goes through the usual
implement -> critic (at most two rounds, effort medium) -> Azahar gates loop before it is rerun on the console).

## End of every session

- ftpd: delete every `/3ds/alephone/debug-*` file, test plugins put on the card, any `screen-*` files; put `scenario.txt` and the
  Preferences files back from `card-before/` (unless I chose to keep a setting) and `/3ds/alephone.3dsx` as I choose, then list the folder and compare.
- Kill stale `3dslink` processes and transcript monitors (`pgrep -fl '^/opt/devkitpro/tools/bin/3dslink'`).
- Azahar runs (if any): take the lock `~/Applications/Azahar-2126.2/user/.run-lock`, delete `debug-*` from its card too.
- After commits I approve: refresh the git bundle in `~/Documents/Aleph_3ds-backups/` (`STAGE5-PREREQS.md` section 8, restore-test it).
- Update the memory note `ux1-status` and `CLAUDE.md`'s state paragraph.
