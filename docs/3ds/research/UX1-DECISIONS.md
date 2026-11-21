# UX1 decisions after Phase R (user, 2026-11-21)

Research: `UX1-R1-sky.md`, `UX1-R2-menu.md` (captures and host-made mocks in `r2-captures/`), `UX1-R3-boot.md`.

## U1 deeper sky
- Path: per-draw stereo uniform for landscape draws (`w0' = 0`), no shader or `w` change (R1 section 2 A).
- Build `stereo_sky` 115 / 130 / 150 for the console comparison; **default 130** on both paths; **150 is the comfort ceiling**.
- Edge widening for landscapes only; sixth T1 calibration quad; the sky no longer follows `stereo_w0`.
- The fill's seam beside the sky is judged on the console.
- Spec: `CITRO3D_DESIGN.md` section 7 "U1 — deeper sky".

## U2 custom main menu
- **Style B**: a large BEGIN NEW GAME button, the other entries in a 2-column grid, a hint line
  (`r2-captures/mock-m2-styleB.png`). D-Pad moves in the grid, A chooses, a tap chooses.
- Defaults accepted by the user (not objected to): entries in the engine's order, network entries hidden, last-film entries
  greyed when there is no film; the demo unchanged (its HUD and map on the bottom screen); B and START do nothing; the top screen
  keeps the centre emblem; the touch route with the engine hook (not the zero-patch route that flickers); scenarios the port
  cannot split fall back to today's full picture.

## U3 boot time
- Keep the intro screen. The goal (menu under 10 s on the console) is measured to `initialize_application()` done, with the
  intro skipped by a button press.
- Build R3's A (shapes resource-map overflow), B (plugin enumeration stats), C (sounds headers read once), then D (Map
  resource map in one read) and E (failed `.rsrc` opens). F (TTF cache) only after a console run.
- Default accepted: B stops discovering a plugin nested inside another plugin's folder.

## Process note
R3's first Azahar run overlapped R2's under the shared-card lock (R3 removed R2's lock, then recreated it and restored the
debug files). R2's captures date from after the overlap; they are retaken during U2's gates.
