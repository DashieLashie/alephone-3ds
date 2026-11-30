/*
	Aleph One for the Nintendo 3DS: the Marathon 1 HUD strip on the bottom screen
	(docs/3ds/M1_HUD.md, layout approved at gate 0 on 2026-11-30: "plaque").

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 3 of the License, or
	(at your option) any later version.

	M1's panel is drawn at its own 640x480 coordinates into HUD_Buffer. The bottom screen cuts
	these groups out of it into a 640x160 strip, then halves the strip to 320x80 (2x2 average),
	like M2's HUD rows 320-480. Every destination and size is even so that halving never blends
	a group's edge with its neighbour.

	scripts/3ds/tests/m1-hud-mockup.py --layout reads this array (one "{ sx, sy, w, h, dx, dy },"
	per line): keep that form when editing, and re-render the mockup after any change.
*/
#ifndef A1_3DS_M1_HUD_LAYOUT_H
#define A1_3DS_M1_HUD_LAYOUT_H

namespace a1_3ds {

struct M1HudGroup {
	short sx, sy;   // source, top-left in the 640x480 panel
	short w, h;     // size
	short dx, dy;   // destination, top-left in the 640x160 strip
};

constexpr int kM1StripW = 640;
constexpr int kM1StripH = 160;

constexpr M1HudGroup kM1HudGroups[] = {
	{  22, 304, 136, 160,   0,  0 },  // motion sensor and its bezel
	{  74, 136,  92, 160, 136,  0 },  // oxygen (left) and shield (right) bars, labels, respawn indicator
	{ 232, 304, 374,  48, 246,  2 },  // "U.E.S.C. MARATHON" plaque
	{ 210, 355, 412, 106, 228, 54 },  // inventory (left) and weapon display (right)
};

constexpr bool m1_group_ok(const M1HudGroup& g)
{
	return g.sx >= 0 && g.sy >= 0 && g.sx + g.w <= 640 && g.sy + g.h <= 480
		&& g.dx >= 0 && g.dy >= 0 && g.dx + g.w <= kM1StripW && g.dy + g.h <= kM1StripH
		&& ((g.dx | g.dy | g.w | g.h) & 1) == 0;
}

static_assert(m1_group_ok(kM1HudGroups[0]) && m1_group_ok(kM1HudGroups[1])
	&& m1_group_ok(kM1HudGroups[2]) && m1_group_ok(kM1HudGroups[3]),
	"M1 HUD group outside the panel or the strip, or not even-aligned");

} // namespace a1_3ds

#endif
