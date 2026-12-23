# Stage 10 renderer (citro3d)

Loaded when working under `ports/3ds/render_c3d/`. Moved from the root `CLAUDE.md` (2026-12-23); stage 10 was merged
into `3ds-port` on 2026-11-17.

Goal (user-confirmed 2026-10-16): **HUD + Map at Framerate Target 60 sustains >= 55 fps on L0/L6/L20 on a New 3DS**,
no regression at 30, Classic @60 no worse than 53.16 fps. At 30 fps the software renderer already idles over half the
frame, so "faster at 30" is not a goal. Order: P0 baseline -> P1 GPU present -> G0 (done) -> G1 (decided: build) -> plan A fixes (done) -> B zero-copy -> M0-M5
renderer in readback mode (no speedup) -> M6 direct mode (the payoff) -> M8 preference -> M9 stereo; M7 supersampling dropped 2026-11-17 (user). The design is
`docs/3ds/CITRO3D_DESIGN.md` (critic-approved round 3; section 10 is the "Needs console verification" list,
section 7 the milestones). Code layout under `ports/3ds/render_c3d/`: `core/` plain C++ (host-testable), `front/`
engine headers only, `back/` `<3ds.h>`/`<citro3d.h>` only, `shaders/*.v.pica` (picasso via CMake, no hand-embedded
binaries). Workflow for a milestone: `c3d-implementer` builds it, `c3d-critic` reviews the commit, max 2 revise rounds,
then tag. `docs/3ds/KICKOFF_PROMPT.md` is the original prompt.
