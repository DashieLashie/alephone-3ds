/*
	Aleph One for the Nintendo 3DS: the native Marathon 1 HUD (docs/3ds/M1_HUD.md).
	Implementation: ports/3ds/source/hud_m1_3ds.cpp. Called from fenced engine hooks
	(PATCHES.md 61-65); everything here runs only when shapes_file_is_m1().

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 3 of the License, or
	(at your option) any later version.

	Deliberately free of <3ds.h> (included by engine translation units).
*/
#ifndef A1_3DS_M1_HUD_H
#define A1_3DS_M1_HUD_H

#include <cstdint>

class HUD_Class;

namespace a1_3ds {

// Friend of HUD_Class (patch 61): reaches its protected drawing helpers.
struct M1Hud;

// HUD_Class::update_everything for Marathon 1 (patch 61). Draws M1's panel elements into the current
// port (HUD_Buffer) at M1's own 640x480 coordinates; time_elapsed NONE redraws everything. Returns
// true when something was drawn (HUD_Class's ForceUpdate).
bool m1_hud_update(HUD_Class& hud, short time_elapsed);

// reset_motion_sensor (patch 65): sets the sensor's shape descriptors to Marathon 1's.
// initialize_motion_sensor runs at boot, before the shapes file is open, with M2's. Leaves them
// unchanged, and the sensor undrawn, if M1's mount bitmaps are not the 123x123 the
// software sensor path writes into.
void m1_motion_sensor_shapes(uint16_t& mount, uint16_t& virgin_mount, uint16_t& aliens,
                             uint16_t& friends, uint16_t& enemies);

// LoadHUDLua (patch 63): true for the scenario's stock "Default HUD" plugin when the shapes are M1's.
bool m1_is_stock_hud_lua(const char* plugin_name, const char* hud_lua);

// draw_panels (patch 62): blits M1's panel picture (PICT 128, a full 640x480 frame) over HUD_Buffer.
void m1_draw_panel();

} // namespace a1_3ds

#endif
