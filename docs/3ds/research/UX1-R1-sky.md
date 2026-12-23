# UX1 R1: a deeper sky in stereo 3D (research)

Research agent R1, 2026-11-20, branch `3ds-ux1` (clean at `1228ad96d`). Read-only on the source; this file is the only write.
All paths are under `ports/3ds/render_c3d/` unless they start with `docs/`, `scripts/` or `/opt`. **No Azahar run was made**: every
question was answerable by reading. Nothing below is measured; every number is arithmetic on the code's constants, and every
claim about the hardware that the repo has not measured is marked **UNVERIFIED**.

## Summary

- The shift is applied in the vertex shader from one uniform `stereo = (e*P, w0, -near, 0)`, set per pass in `back/draw.cpp`.
  The shader moves a vertex by `stereo.x * max(1 - stereo.y/w, stereo.z)` pixels.
- **Best way to a landscape-only shift, with no shader change and `w` untouched: a per-draw uniform switch.** For a landscape
  draw, set `stereo = (e*P*s, 0, -near, 0)` (`w0' = 0`, so the bracket is exactly 1 for any `w >= 1`, and the sky moves exactly
  `s*P`); for every other draw set the normal value. The draw list already records one `DrawRec` per draw and replays it per
  eye; the record gets one flag (`sky`, from `key.cls == kLandscape`), the replay sets the uniform when the flag changes.
  Landscapes never merge with other classes (`cls` is part of `DrawKey`, `core/geometry.h:116-131`), so a run is clean.
- Uniform writes between draws of one frame are already used by the 4-pass replay and work on the console (T1 30/30, 2026-11-13).
- `stereo_edge`: the landscape's strips must reach `ceil(K*s)` pixels (K = 6): 7 / 8 / 9 for s = 1.15 / 1.3 / 1.5. This needs a
  second edge width for landscapes only (`land_edge_`), three call sites in `front/c3d_rasterizer.cpp`; nothing else uses the edge.
- Interactions are benign: the ramp scales the sky with everything else; mono frames and the P = 0 identity check are exactly
  unchanged (sky shift = 0 * s = 0, and flat frames set no sky uniform at all); the sky-bleed control `stereo_land_w` is
  orthogonal (it changes the vertex `w`, not the shift) and stays a valid control; the fill's centre pass is unshifted for the sky
  too, so a gap beside the sky shows sky shifted by up to `s*P` against the right place (a texture seam, judged by eye).
- Comfort: no 3DS-specific limit was found (**UNVERIFIED**; Nintendo's developer documentation was not reachable). General
  stereo rules of thumb (1 degree of disparity, about 3 % of screen width) put today's sky at 2.9 % of the width and the
  candidates at 3.5 to 4.5 %; at a viewing distance of 35 cm (**UNVERIFIED** assumption) they are 0.4 to 0.6 degree, well inside
  1 degree. The whole depth range (pop-out limit to sky) reaches 0.94 degree at s = 1.5.
- Proposal: test key `stereo_sky N` (percent of P, 0..400, 0 = today's path), candidates **N = 115 / 130 / 150**, start the
  console comparison at 130.

## 1. Where the shift is applied

**Shader** (`shaders/world.v.pica`):
- The uniform is `.fvec stereo` with `x = e*P` (pixels, e = -1 left, +1 right), `y = w0`, `z = -near`; `(0, 1, 0, 0)` when flat
  (`:9`, repeated in the comment at `:21-24`).
- The sum, `:25-33`: `rcp r2.x, v0.z` (1/w); `mul r2.x, stereo.y, r2.x` (w0/w); `add r2.x, k.y, -r2.x` (1 - w0/w);
  `max r2.x, stereo.z, r2.x` (>= -near); `mul r2.x, stereo.x, r2.x` (pixels); `add r0.x, r0.x, r2.x`.
- Then the projection and `mul opos, r1, v0.zzzz` (`:37`): clip is scaled by `w`, which is why a constant `w` near 2^24 starves
  the PICA (CLAUDE.md "PICA vs Azahar"; `docs/3ds/CITRO3D_DESIGN.md` "M9 fix: the sky bleed", about line 4546).
- The float reference of the same sum is `stereo_shift` (`core/stereo.cpp:49-55`, declared `core/stereo.h:52-54`).

**Uniform location and values** (`back/draw.cpp`):
- The location is looked up once: `s_uloc_stereo = shaderInstanceGetUniformLocation(..., "stereo")` (`:186`); no uniform turns
  stereo off for the run (`:195-197`).
- The streamed pass is the first pass of the frame and is drawn while the engine's polygons arrive. Its uniform is set in
  `view_begin` (`:751-760`): with fill it is `(0, 1, 0, 0)` (the centre pass); without fill it is `(-P, w0, -near, 0)`
  (the left eye shifted).
- Every other pass is a replay: `replay_pass(target, x)` switches the target (`C3D_FrameDrawOn`), sets
  `C3D_FVUnifSet(GPU_VERTEX_SHADER, s_uloc_stereo, x, w0, -near, 0)` (`:1000`) and re-issues every `DrawRec` with
  `C3D_DrawElements` (`:1010-1030`).
- The pass order is `replay_stereo` (`:1035-1052`): with fill, `L shifted (-P)`, `R centre (0)`, `R shifted (+P)` after the
  streamed `L centre`; without fill, `R shifted` after the streamed `L shifted`.

**The draw list**: `struct DrawRec { first, count, tex, blend, mode }` (`:138-143`), filled by `issue_pending` (`:306`) for
every frame. The record is "sufficient" because everything else is per frame or rebuilt from `mode` (comment `:134-137`). The
state setters `set_blend` / `set_mode` are the existing pattern for per-draw state that the replay re-applies (`:1010-1020`).

**P and w0**: `opt.P = stereo_pixels(p, stereo_k)` = `p * stereo_k / 16` (`core/stereo.h:45-48`, `front/frame.cpp:1135`), where
`p` is the ramp's value (`frame.cpp:1031`, `core/stereo.cpp:18-42`); `opt.w0 = stereo_w0` (default 1024), `opt.near =
stereo_near/100`. Slider 1, `stereo_k` 96: `P = 6` pixels.

**How w is computed** (`core/stereo.h:59-68`, `core/stereo.cpp:67-80`): walls, floors, static polygons carry their geometric `w`
(clamped to `[16, 32767]`, `core/geometry.h:46-49`); rectangles their depth or the weapon's; landscapes the constant
`kWLandStereo = kWMax = 32767`. Set per vertex in `make` (`front/c3d_rasterizer.cpp:434-440`; the diagnostic override
`land_w_` at `:439-440`, fed by `front/frame.cpp:1193`). So the sky moves `P*(1 - 1024/32767) = 0.969 P` = 5.81 px per eye.

## 2. A landscape-only extra shift without touching `w`

The model saturates: `max(1 - w0/w, -near) <= 1` for every `w`, so no `w` gives more than `P`. The extra shift must come from
somewhere else. Four candidates.

### A. A per-draw uniform for landscape draws (recommended)

Idea. The existing `stereo` uniform is re-set per pass. Also re-set it per draw when the draw's class changes between
landscape and non-landscape. For a landscape draw send `(x_sky, 0, -near, 0)` with `x_sky = e*P*s`; the shader then computes
`max(-near, 1 - 0*(1/w)) = 1` and `x_sky * 1`. No shader edit, no vertex edit, `w` stays `kWMax`.

Why `w0' = 0` is safe: `rcp r2.x, v0.z` with `w` in `[16, 32767]` is finite, `0 * finite = 0`, `1 - 0 = 1`, `max(-near, 1) = 1`.
(For `stereo_land_w 16777216`, the negative control, `rcp` is still finite.) It also makes the sky independent of
`stereo_w0` (today `stereo_w0` moves the sky slightly through `1 - w0/32767`).

Code it touches (all in `ports/3ds/render_c3d/`):
- `core/config.h` / `core/config.cpp`: the key `stereo_sky` (section 6).
- `back/draw.h` `ViewOptions` (`:67-82`): one field, `float sky = 0` (percent / 100; 0 = off).
- `back/draw.cpp`:
  - `DrawRec` (`:138-143`) gets `bool sky`; `view_polygon` notes `key.cls == kLandscape` for the pending draw (the same place that
    sets `s_f.pkey`, `:821-824`); `issue_pending` stores it in the record (`:306`).
  - Streamed pass, only when it is a shifted pass (`!fill`, uniform `(-P, ...)`): before `C3D_DrawElements` at `:311`, if the
    draw's `sky` differs from the state, `C3D_FVUnifSet(.., -P*s, 0, -near, 0)` or the base values back; restore at `end` like
    `restore_state`. With fill the streamed pass is the centre pass (x = 0): nothing to do (`0 * s = 0`).
  - `replay_pass` (`:986-1030`): for `x != 0` track `cur_sky`; when `r.sky != cur_sky` set the uniform to `(x*s, 0, ...)` or
    `(x, w0, ...)` before the draw. The centre pass (`x == 0`) needs no switch. The pass's first draw starts from the base value
    (the existing set at `:1000`).
  - A flat frame or a mono frame (`!s_f.stereo`): no switch at all.
- `front/frame.cpp:1135-1138`: `opt.sky = cfg.stereo_sky / 100.0f`.

Cost and risk:
- **Uniform cost.** `C3D_FVUnifSet` only fills the CPU copy and sets a dirty flag (`/opt/devkitpro/libctru/include/c3d/uniforms.h:15-21`,
  `:53-60`). `C3D_DrawElements` calls `C3Di_UpdateContext` (disassembly of `libcitro3d.a`, `C3D_DrawElements+0x38`), which calls
  `C3D_UpdateUniforms` (`C3Di_UpdateContext+0x178/+0x188`); that routine reads `C3D_FVUnifDirty` (`C3D_UpdateUniforms+0x270`) and
  emits the changed vectors with `GPUCMD_Add`. So one uniform vector change costs a few command words in the next draw's
  flush; the exact count is **UNVERIFIED** (not disassembled further) and the `cmdbuf` line's `usage_max` (0.145 on the L01 film,
  `docs/3ds/PERF.md` "Stage 10 M9" T3 row) measures it. With `recs_max` 25-104 draws per frame (same row) and the sky a few
  runs, the added words are small. GPU-side a uniform change between draws needs no flush beyond what citro3d already does.
- **Proven path.** The 4-pass replay already changes this very uniform between draws of one frame, and the console showed the
  right result (T1 30/30, `docs/3ds/PERF.md` "Stage 10 M9 — console"). The per-draw variant uses the same mechanism more often.
- **Count of switches**: 2 per sky run per shifted pass, so up to `2 * 2 * runs` per frame with fill. Add a counter `sky_sets`
  to the `stereo final` line so the gate can bound it (UNVERIFIED how many runs the L0/L6/L20 sky produces: one landscape key per
  texture part, drawn in the engine's polygon order, which interleaves with walls).
- **Ordering risk**: the record holds the draw order, so nothing reorders; switches follow it.
- **Edge strips and spans** are issued through the same `view_polygon` with the same `key`, so they get the sky shift too
  (needed: strip and body must move together).

### B. A vertex flag read by the shader

Carry the sky in a spare vertex field and let the shader add an extra shift: no per-draw uniform, but the shader needs more
instructions, the Vertex is full (32 bytes, `core/geometry.h:38-44`: x, y, w, u0, v0, u1, v1, rgba), and the only free-looking
field, the colour, is live (`textures 0` draws the shape colour with alpha 255 for the alpha test, `back/draw.cpp` `C3D_AlphaTest(true,
GPU_GEQUAL, 128)` in `view_begin`). Encoding in the colour byte (for example `a = 254`) would touch the shader (`mul oclr, k.zzzz,
v3`, `:41`), `make`, and every consumer of the colour. **Not recommended**: more edits, more risk, and the gain over A is
only the saved uniform writes.

### C. A second shader program for landscapes

Binding another program per sky run reloads the shader (about hundreds of words) and the program record that
`program_recorded()` / `restore_state` track (`back/draw.cpp:635-651`). **Rejected**: far costlier than a uniform.

### D. Encode the extra shift in `w` above 32 767

Not "without touching `w`"; breaks the kickoff rule (CLAUDE.md, "Keep every constant-`w` primitive at `kWMax` or below"),
and the PICA's real limit is unknown (design, "the sky bleed"). **Rejected.**

### E. A larger `stereo_k`

Moves every depth (walls, weapon, pop-out) together. Not what the user asked for; mention only as the control "what if everything
were deeper". `stereo_k` is a live key (`core/config.cpp:236-237`, range 0..512).

## 3. What `stereo_edge` must cover

Today: `stereo_edge_px(stereo_k, stereo_near) = ceil(K * max(1, near))` = 6 with the defaults (`core/stereo.cpp:140-144`,
declared `core/stereo.h:76`), computed in `front/frame.cpp:1192` and passed as `set_stereo(.., edge_px)`; the member `edge_` is
used at: rectangles `front/c3d_rasterizer.cpp:107-113`; span polygons' strips `:565-566`, `:614` (the per-quad test); convex
polygons' strips `:655-674` (`stereo_edge_strip(.., edge_, ..)`).

The strip must be at least as wide as the largest shift of its surface. Landscapes shift only to the far side, by `s*P <= s*K`
at slider 1. The shift is `<= b` pixels exactly when `b >= ceil(s*K)`:

| s (sky, x P) | per eye (px) | `ceil(K*s)` |
| ---: | ---: | ---: |
| 0.969 (today) | 5.81 | 6 |
| 1.00 | 6.00 | 6 |
| 1.15 | 6.90 | 7 |
| 1.30 | 7.80 | 8 |
| 1.50 | 9.00 | 9 |

Change: a new pure function `stereo_edge_px_land(stereo_k, stereo_sky) = ceil(K * max(1, s))` next to `stereo_edge_px`
(`core/stereo.cpp:140`, host-testable like it), a second member `land_edge_` in `C3dRasterizer` (`set_stereo(on, weapon_w,
edge_px, land_edge_px)`, `front/c3d_rasterizer.h:58-63`), and a choice `const int b = landscape ? land_edge_ : edge_;` at
`:565-566`, `:614` and `:655-674` (all three are inside `polygon()` where `landscape` is in scope; rectangles are never
landscapes). A single global `b = max(both)` also works and is a one-line change, but makes every wall strip wider for no
reason (the ring budget watch: strips share the ring with the world, `kEdgeRingReserveV/I`, `:467-470`). Recommended:
landscape-only.

Room: the right-hand strips are drawn into the unused columns 400..511 of the 512-wide texture (design, "M9 fix: the edge strip"
"Where the strips land"), so `b` up to 112 fits; the left ones are clipped at x = 0 and are only needed up to the shift.

Floors/landscapes keep their strips inside their own rows (`strip_ylo/yhi = ymin/ymax` for `horizontal`, `:488`), unchanged.
The texture coordinates at the outer corners come from `landscape_attrs`, the plane function extrapolated, as today; 9 px
instead of 6 is the same kind of extrapolation (UNVERIFIED for texture wrap at the landscape texture's edge; the same code
handles the 6 px case, and the M9 fix console check saw no strip).

If `stereo_sky` is 0 (off), `land_edge_ = edge_` (today's behaviour).

## 4. Interactions

**The ramp** (`stereo_ramp`, `core/stereo.cpp:18-42`). `P` is the ramped value, and the sky's shift is `s*P`, so it ramps with
the rest at the same relative rate (the sky moves `s` times as fast in pixels per frame: 0.52 px/frame against 0.40 at slider 1
for s = 1.3, over `stereo_ramp 15`). No special case; a flat frame drops P to 0 at once and the sky with it.

**The gap fill** (`stereo_fill`). The centre pass is unshifted for every draw. The shifted passes now place the sky `s*P`
away, against `0.969 P` for the farthest walls and `-near*P` for the pop-out limit. Two consequences:
- *Relative shift at a sky/wall vertical edge.* The pixels between a wall's shifted edge and the sky's shifted edge are a gap or
  an overlap; the relative amount rises from `(0.969 - k) P` to `(s - k) P`: at the farthest wall by up to `(s - 0.969) P`
  (0.18 / 0.33 / 0.53 P for s = 1.15 / 1.3 / 1.5: 1.1 / 2.0 / 3.2 px at P = 6), at a wall at the pop-out limit from 1.969 P (11.8 px)
  to `(s + 1) P` (12.9 / 13.8 / 15.0 px). The worst case already exists in the design (a gap up to `P(1 + near)`, "What it does not fix"
  in the M9 fix text); the new worst case is `P(s + near)`, 15 px at s = 1.5 against 12.
- *What the fill shows there.* A gap shows the centre pass: sky unshifted, which differs from the shifted sky by `s*P` (7.8 px at
  s = 1.3), so a texture seam of that size appears in a gap beside the sky (today 5.8). Clouds and gradients hide it; a sky with
  a sharp structure may not. By eye on the console.
- *Overlaps* (sky polygon moving into a nearer neighbour's pixels) are resolved by draw order, as for every other pair of
  polygons ("the painter's order holds for strips as for polygons", design). Whether a sky region is drawn before or after an
  adjacent nearer wall in the polygon list is **UNVERIFIED**; the existing 0.969 P case has the same exposure, with a smaller
  differential.
- *Vertical edges only.* A horizontal shift moves a horizontal boundary onto itself; only vertical (or slanted) edges between
  a landscape and another polygon open the gap, as for walls.

**`stereo_check`** (`back/present.cpp:834-870`, used with `stereo_force 1` and slider 0): it compares the right framebuffer with
the left at P = 0. The sky shift is `e*P*s` with P = 0, exactly 0, and the uniform `(0, 0, -near, 0)` gives `0 * 1 = 0`. Identity
holds exactly. The check also covers the new path if the key is on (default off for the gate runs, then on).

**The sky-bleed control `stereo_land_w`** (`core/config.cpp:258-259`, `front/c3d_rasterizer.cpp:439-440`). It sets the sky's vertex
`w` (16 777 216 = M9's value, which the console does not draw). With the uniform approach the shift no longer depends on `w`, but
the clip scaling `mul opos, r1, v0.zzzz` still does, so the control still reproduces the bleed (magenta sky with `stereo_gaps 1`
on the console, 0 on Azahar). It is orthogonal and stays valid: run it once with `stereo_sky` on to be sure the new draw path
did not mask it. **Unaffected**: the console's limit on `w` is the only thing it tests.

**Mono frames and flat frames.** `s_f.stereo` is false: no sky logic runs, the command stream is identical to today (gate:
command-buffer counters equal, `direct_check` 100 %, `present_diff` as before).

**`stereo_cal` (T1)**: today five flat quads, none a landscape; the check expects 5 of 5 (`core/stereo.h:97-120`,
`core/stereo.cpp:83-138`). A sixth quad, drawn with a landscape key (`DrawKey{kLandscape, nullptr, ...}` in
`view_stereo_calibrate`, `back/draw.cpp:1080-1095`, flat, `w = kWMax`), at its own column (for example 300) tests the whole
sky path both eyes, through the streamed pass, the replays, the composite, the framebuffers and the textures, with
`stereo_cal_expect` extended to `e * kStereoCalP * s`. Designed value exact to the pixel (the pixel-centre rule is already in the
check). Recommended as the main gate for the shift; the real-level measurement (section 6) is the realism check.

**`stereo_gaps`, `stereo_fill 0`**: unaffected by construction (they only change what the textures hold before the draws and
how many passes). The edge gate (`m9fix-edge-film.cfg`: fill 0 + gaps) is the one that must be rerun at the new `b`.

**VRAM, draws, ring**: no new buffers; ring vertex use rises by nothing (strip vertex count is unchanged, only their width).
`DrawRec` gets one byte (padding likely absorbs it: `first, count, tex, blend, mode` are 4+4+4+4+4 on ARM32, so a `bool` is
12 more bytes at worst when aligned; capacity is `ring_indices / 3` records: **UNVERIFIED** size impact, trivial).

## 5. Comfort

Geometry used (Nintendo's published spec: top screen 3.53 inch and 400 x 240 per eye; 132 ppi is my calculation, not a
published figure; the viewing distance is an assumption and **UNVERIFIED**; no Nintendo document was reachable):
width `3.53 inch * 25.4 * 5/sqrt(34)` = 76.9 mm, pixel pitch 0.192 mm. Total disparity between the eyes for a point at the sky's
depth is `2 * s * P` (left shifted `-s*P`, right `+s*P`), uncrossed (behind the screen).

| s | per eye (px) | total (px) | total (mm) | % of width | degrees at 30 / 35 / 40 cm |
| ---: | ---: | ---: | ---: | ---: | ---: |
| 0.969 (today) | 5.81 | 11.6 | 2.24 | 2.9 | 0.43 / 0.37 / 0.32 |
| 1.00 | 6.00 | 12.0 | 2.31 | 3.0 | 0.44 / 0.38 / 0.33 |
| 1.15 | 6.90 | 13.8 | 2.65 | 3.5 | 0.51 / 0.43 / 0.38 |
| 1.30 | 7.80 | 15.6 | 3.00 | 3.9 | 0.57 / 0.49 / 0.43 |
| 1.50 | 9.00 | 18.0 | 3.46 | 4.5 | 0.66 / 0.57 / 0.50 |
| 2.00 | 12.00 | 24.0 | 4.61 | 6.0 | 0.88 / 0.76 / 0.66 |

Whole-scene depth range (the pop-out limit `-near*P` = 6 px crossed per eye, and the sky; the weapon at -50 % sits at 3 px
crossed): `2 * K * (1 + s)`: 23.6 px (today) / 25.8 / 27.6 / 30.0 px for s = 0.969 / 1.15 / 1.3 / 1.5, which is
0.74 / 0.81 / 0.87 / 0.94 degree at 35 cm and 0.87 / 0.95 / 1.01 / 1.10 at 30 cm.

Sources (general, not 3DS specific):
- *Causes of discomfort in stereoscopic content: a review* (arXiv 1703.04574, https://arxiv.org/pdf/1703.04574): a tolerance of up
  to one degree around the accommodated convergence angle; rules of thumb of the "3 % rule" and one degree of screen disparity,
  said to be "quite comparable".
- A patent citing the 3D Consortium guideline: comfortable parallax range 2.9 % of the screen width for a 16:9 HDTV viewed at
  three times its height (https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8842165 was in the same result set; the
  exact patent for this figure was not opened: **UNVERIFIED** attribution). Not valid for a handheld.
- One study: up to 27 arc minutes (0.45 degree) acceptable for short periods (cited in the same search result, not opened).

Reading: all candidates are inside 1 degree of disparity at any plausible viewing distance, and divergence (uncrossed disparity
above the eyes' separation, about 63 mm, 330 px here) is out of reach by a factor of 18. The 3 % rule is already reached by
today's sky (2.9 %), but it is a TV figure for the whole range on a screen viewed at 3 screen heights; the 3DS's top screen is 46 mm high and
viewed at about 35 cm (about 7.6 screen heights, **UNVERIFIED**), so it does not transfer. What the literature cannot say is
how the 3DS's parallax barrier (crosstalk grows with disparity, **UNVERIFIED** for this panel) and the 3D slider position change
the limit: the user's eyes decide. The slider scales everything linearly, so a user at 50 % sees half of every figure above.

Ceiling proposed: **s <= 1.5** (the whole range stays near 1 degree at 35 cm and 1.1 at 30 cm); above that, the range exceeds
1 degree for a near player.

## 6. Candidates, the key and the gates

**Key `stereo_sky N`** (test and tuning key, as `stereo_k`): unsigned, `0..400`, **default 0 while developing = off (the
sky keeps today's path through `w`, 0.969 P; bit-identical to M9 fix)**; N means the sky's per-eye shift is `N/100 * P`
(so 100 = the full P). After the user's decision the default becomes the chosen value. Where: `core/config.h:264-277` (field),
`core/config.cpp:236-263` (parse, `parse_unsigned(value, 0, 400, ...)`), `back/context.cpp:137-146` (the config echo line), the
doc comment `core/config.h:159-177`. The default does not depend on `cfg.stereo = gpu` (`core/config.cpp:310`); the preference
path (no `debug-c3d` file) gets the default.

**Candidates** (per eye at slider 1, total disparity, strip width):
1. **s = 1.15** (`stereo_sky 115`): 6.9 px, 13.8 px total, `b` 7. The cautious step: the sky 0.19 P further than now.
2. **s = 1.30** (`stereo_sky 130`): 7.8 px, 15.6 total, `b` 8. "A bit further back" read as 0.33 P (2 px per eye) deeper
   than the farthest walls; my first pick for the console.
3. **s = 1.50** (`stereo_sky 150`): 9.0 px, 18.0 total, `b` 9. The comfort ceiling above; shows whether it is too much.

Comparison method: one launch per value is enough (the key is read at boot), or a rebuild-free sweep: a debug-c3d file with the
three values, the same level, the same view, the slider at full. Reference: `stereo_sky 0` (today). If the user prefers one launch,
a **test-only** second key `stereo_sky_cycle 1` that rotates 0/115/130/150 on the START or a timer would need code (not
proposed; the extra keys are cheap but touch `frame.cpp`).

**Gates** (each a gate of the build, in the style of `PERF.md` "Stage 10 M9"; Azahar results labelled "Azahar — non-authoritative"):
1. *Designed disparity, synthetic.* The sixth calibration quad (a landscape-keyed flat quad), `stereo_cal 1`, each of 0, 115, 130,
   150: the quad's first and last column in the left and right textures and framebuffers equal `stereo_cal_expect` (exact). T1's
   existing five quads still 5 of 5, `cal_complete = cal_frames = 30`.
2. *Designed disparity, real level.* Slider 100, fill 1, L0 (a sky level) and one more with a sky: take the captures
   `screen-perf-L<n>-top.png` and `-top-right.png` (`scripts/3ds/tests/c3d/m9-t3.cfg:6-7`), pick a sky-only rectangle, find the
   horizontal offset that minimises the sum of absolute differences between the two eyes' crops: expect `2*s*P - 0 = 2*s*6` px
   `+-1` (11.6 at today's value, 13.8 / 15.6 / 18.0). Use a rectangle far from the sky's edges and away from the weapon. A small
   host script in `scripts/3ds/tests/` (Python `-I`).
3. *No edge strip.* `m9fix-edge-film.cfg` (fill 0 + `stereo_gaps 1`, L01 film) with each `stereo_sky` value: the average
   edge-column gap stays under 10 px per sample, median 0, `edge=N/0` with N > 0; the negative control is the same run with the
   landscape edge width forced to 6 (a test-only `stereo_sky_edge 0`, or simply `stereo_edge 0`, which already exists
   (`m9fix-edge-off-film.cfg`)) and should show the gap return for the sky at 130 and 150.
4. *Mono identity.* `stereo_sky` on, slider 0 (`stereo_force 1`, `stereo_check 30`, `m9-t2.cfg`): 0 differing pixels,
   `direct_check` 100 % within 1; `stereo 0` run: `direct_check` unchanged and the `cmdbuf final` word counts equal to the
   baseline of the same commit with `stereo_sky 0`.
5. *Sky-bleed control.* `stereo_land_w 16777216` with `stereo_gaps 1`, `stereo_sky 130`, fill 1: Azahar counts 0 uncovered (as
   M9 fix; on Azahar the control does not bleed, the console's result is the known one); the console run with the control is
   optional and reproduces the magenta sky (as 2026-11-15).
6. *No regressions in the replay.* `stereo final`: `replay_discards 0/0/0/0/0/0`, `w_low 0`, `edge=N/M` as before, `ring_hw_v`
   under 2 048 with the margin of the M9 fix gate, `cmdbuf usage_max <= 0.25`, `gx_high_water <= 24`, the new `sky_sets` counter
   inside a bound set by the L0/L6/L20 numbers.
7. *Speed.* @60 (`m9-bench-f1.cfg` style, `perf-bench.sh`) on L0/L6/L20 holds 59.6-59.7 fps in Azahar (the M9 figure); on the
   console `gpu_ms view` for 4 passes was 3.84 ms (`PERF.md` "Stage 10 M9 — console"): the added uniform writes are not
   pixel cost, so expect within noise; the console decides.
8. *Both backends* (Azahar hardware GPU and the software backend with `gxq_budget 3`, CLAUDE.md "Stage 10"), 0 compiler warnings,
   the OFF build unchanged (`nm ... | grep -ciE 'citro|C3D_|a1_c3d'` prints 0), host tests for `stereo_edge_px_land` and the
   extended `stereo_cal_expect`.
9. *Console, with the user.* Comfort at each candidate; the bleed and edge controls; the fill's seam beside the sky; whether the
   sky now reads as behind the farthest walls.

## 7. Implementation outline (for the later phase, not done here)

1. `core/config.h/.cpp`: key `stereo_sky` (default 0, range 0..400), echo line, comment.
2. `core/stereo.h/.cpp`: `stereo_edge_px_land(stereo_k, stereo_sky)`; `stereo_cal_*` extended for the sixth quad
   (`kStereoCalQuads` 6; the flat, 16x16, `w = kWMax`, colour, column).
3. `back/draw.h/.cpp`: `ViewOptions::sky`; `DrawRec::sky`; a `set_sky` state beside `set_blend`/`set_mode`; the streamed pass
   (when shifted) and `replay_pass`; the calibration's sixth quad with a landscape key; counters `sky_sets` in the `stereo final`
   text (`draw_stereo_text`, `:1184`).
4. `front/c3d_rasterizer.h/.cpp`: `land_edge_` and its use at the three strip sites; `front/frame.cpp` passes both widths
   (`:1192`) and `opt.sky` (`:1135`).
5. Host tests; the `m9-sky-*.cfg` test configs; docs: `CITRO3D_DESIGN.md` section 7 "U1: deeper sky"; `PERF.md`.

No engine edit (`Source_Files/` untouched), so no `PATCHES.md` entry and no ppcheck.

## 8. Open questions I could not answer by reading

- How many landscape draw runs a typical frame has, and so the real uniform-switch count (`sky_sets` will say).
- The exact command-word cost of one uniform switch (disassemble `C3D_UpdateUniforms` fully, or read `cmdbuf` before/after).
- Whether a sky polygon is drawn before or after an adjacent nearer wall in the engine's order (overlap direction).
- Nintendo's own recommended parallax limits for the 3DS, and the panel's crosstalk growth with disparity.
- Whether the PICA draws the sky correctly with `w0' = 0` in the uniform: expected (the bleed was about the vertex `w`, not
  the uniform; T1's quad 3 at w = 2^24 was drawn) but **UNVERIFIED on hardware**.

## Decisions the user needs to make

1. **The path:** per-draw uniform switch (recommended, section 2 A) or something else; confirm "no shader change".
2. **Which depths to build and compare:** 115 / 130 / 150 as proposed (my start: 130), or other values; whether 1.5 is the
   ceiling (comfort budget: the whole depth range near 1 degree at 35 cm).
3. **The default** after the comparison (it replaces `stereo_sky 0`), and whether the default is the same on the preference path
   (no `debug-c3d` file).
4. **Edge widths:** landscape-only `b = ceil(K*s)` (recommended) or one global `b` (simpler, wider strips for walls).
5. **Seam beside the sky:** accept the centre pass's unshifted sky in gaps (texture seam of up to `s*P` px) or ask for a
   follow-up (for example a partly shifted centre pass for the sky); decide after seeing it on the console.
6. **A sixth calibration quad** in T1 (recommended; changes `kStereoCalQuads` and the T1 docs/configs) or the real-level
   measurement only.
7. **Whether the sky should follow `stereo_w0`** (today a little; with the uniform path no): confirm decoupling.
