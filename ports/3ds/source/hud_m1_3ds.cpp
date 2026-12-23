/*
	Aleph One for the Nintendo 3DS: the native Marathon 1 HUD (docs/3ds/M1_HUD.md).

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 3 of the License, or
	(at your option) any later version.

	Upstream has no C++ HUD for Marathon 1 (HUD_Class::update_everything draws nothing for M1
	shapes, commit 4447afdb6); its only HUD is the scenario's Lua plugin "Default HUD"
	(Plugins/Default HUD/Default_HUD_M1.lua), which costs ~220 ms per frame on the 3DS. This draws
	the same panel in C++, into HUD_Buffer at M1's own 640x480 coordinates, redrawing only what
	changed, like M2's HUD. The bottom screen then cuts the strip out of it
	(a1_3ds_m1_hud_layout.h).

	Reused as they are (M1's Scripts/Marathon.mml sets their rects, fonts, colors, weapon and ammo
	definitions): HUD_Class::update_inventory_panel, update_weapon_panel, update_ammo_display, and
	the software motion sensor (HUD_SW_Class::render_motion_sensor) once its shapes are M1's.
	M1-specific, after the Lua: the shape indices, the vertical bars, the respawn indicator.
	Not drawn: the blinker (not in the strip), the microphone and player name (network only).
*/

#include "a1_3ds_m1_hud.h"

#include <cstdio>
#include <cstring>
#include <memory>

#include <SDL2/SDL.h>

#include "cseries.h"
#include "FileHandler.h"     // LoadedResource
#include "HUDRenderer.h"
#include "images.h"
#include "interface.h"      // get_shape_bitmap_and_shading_table
#include "map.h"
#include "player.h"
#include "screen_drawing.h"
#include "textures.h"       // bitmap_definition

extern bool shapes_file_is_m1();
extern bool MotionSensorActive;
extern SDL_Surface* HUD_Buffer;

namespace a1_3ds {

namespace {

// Interface shapes (collection 0) of M1's Shapes file, from Default_HUD_M1.lua's list (index = position - 1).
// M2's enum (HUDRenderer.h) differs everywhere.
enum : short {
	kEmptyBar = 1,          // also oxygen's empty: M1 has no empty oxygen bar
	kEnergyBar = 3,
	kOxygenBar = 4,
	kEnergyTop = 5,
	kOxygenTop = 6,
	kRespawnOff = 11,
	kRespawnOn = 13,
	kSensorMount = 21,
	kSensorVirginMount = 22,
	kSensorAlien = 23,      // 23-28: intensity 0-5
	kSensorFriend = 29,     // 29-34
	kSensorHostile = 46,    // 46-51
	kDoubleBar = 54,
	kTripleBar = 55,
	kDoubleTop = 56,
	kTripleTop = 57,
};

constexpr int kPanelPict = 128;         // the full 640x480 panel picture
constexpr int kBarCap = 4;              // top_of_bar_width in the Lua
constexpr int kSensorSide = MOTION_SENSOR_SIDE_LENGTH;

shape_descriptor iface(short shape) { return BUILD_DESCRIPTOR(_collection_interface, shape); }

bool g_sensor_ok = false;               // M1's mount bitmaps checked (m1_motion_sensor_shapes)

} // namespace

// Friend of HUD_Class (HUDRenderer.h, PATCHES.md 61).
struct M1Hud {
	// A vertical bar filling from the bottom (Default_HUD_M1.lua draw_bar). filled is in pixels,
	// 0..height. The empty shape is drawn whole first, so no erase is needed.
	static void draw_bar(HUD_Class& hud, const screen_rectangle& r, int filled,
	                     short cap, short full, short empty)
	{
		const short w = r.right - r.left;
		const short h = r.bottom - r.top;
		filled = filled < 0 ? 0 : (filled > h ? h : filled);

		screen_rectangle dst = r;
		screen_rectangle src = { 0, 0, h, w };   // top, left, bottom, right
		hud.DrawShape(iface(empty), &dst, &src);

		if (filled > 2 * kBarCap) {
			// the cap's top rows at the top of the fill, the bar's bottom rows under it
			dst = { short(r.bottom - filled), r.left, short(r.bottom - filled + kBarCap), r.right };
			src = { 0, 0, short(kBarCap), w };
			hud.DrawShape(iface(cap), &dst, &src);
			dst = { short(r.bottom - filled + kBarCap), r.left, r.bottom, r.right };
			src = { short(h - filled + kBarCap), 0, h, w };
			hud.DrawShape(iface(full), &dst, &src);
		} else if (filled / 2 > 0) {
			// short fill: half cap, half bar
			const short half = short(filled / 2);
			dst = { short(r.bottom - filled), r.left, short(r.bottom - filled + half), r.right };
			src = { 0, 0, half, w };
			hud.DrawShape(iface(cap), &dst, &src);
			dst = { short(r.bottom - half), r.left, r.bottom, r.right };
			src = { short(h - half), 0, h, w };
			hud.DrawShape(iface(full), &dst, &src);
		}
	}

	// The shield: three tiers of 150, each drawn over the one below (Lua lines 117-133).
	static bool update_energy(HUD_Class& hud, short time_elapsed)
	{
		if (time_elapsed != NONE && !interface_state.shield_is_dirty)
			return false;
		const screen_rectangle& r = *get_interface_rectangle(_shield_rect);
		const int n = PLAYER_MAXIMUM_SUIT_ENERGY;
		const int e = current_player->suit_energy;
		const int h = r.bottom - r.top;
		if (e > 2 * n)
			draw_bar(hud, r, (e - 2 * n) * h / n, kTripleTop, kTripleBar, kDoubleBar);
		else if (e > n)
			draw_bar(hud, r, (e - n) * h / n, kDoubleTop, kDoubleBar, kEnergyBar);
		else
			draw_bar(hud, r, (e > 0 ? e : 0) * h / n, kEnergyTop, kEnergyBar, kEmptyBar);
		interface_state.shield_is_dirty = false;
		return true;
	}

	// Oxygen: redrawn at most every 2 s unless dirty, as HUD_Class::update_suit_oxygen does.
	static bool update_oxygen(HUD_Class& hud, short time_elapsed)
	{
		static short delay = 0;
		if (time_elapsed != NONE && !interface_state.oxygen_is_dirty && (delay -= time_elapsed) >= 0)
			return false;
		const screen_rectangle& r = *get_interface_rectangle(_oxygen_rect);
		const int o = MIN(current_player->suit_oxygen, PLAYER_MAXIMUM_SUIT_OXYGEN);
		draw_bar(hud, r, (o > 0 ? o : 0) * (r.bottom - r.top) / PLAYER_MAXIMUM_SUIT_OXYGEN,
		         kOxygenTop, kOxygenBar, kEmptyBar);
		delay = DELAY_TICKS_BETWEEN_OXYGEN_REDRAW;
		interface_state.oxygen_is_dirty = false;
		return true;
	}

	// "On" when the player can respawn now (the Lua's respawn_duration == 0).
	static bool update_respawn(HUD_Class& hud, short time_elapsed)
	{
		static int shown = -1;
		const bool on = PLAYER_IS_DEAD(current_player) && PLAYER_IS_TOTALLY_DEAD(current_player)
			&& (current_player->variables.action == _player_stationary || dynamic_world->player_count == 1)
			&& current_player->reincarnation_delay == 0;
		if (time_elapsed != NONE && shown == int(on))
			return false;
		const screen_rectangle& r = *get_interface_rectangle(_respawn_indicator_rect);
		hud.DrawShapeAtXY(iface(on ? kRespawnOn : kRespawnOff), r.left, r.top);
		shown = int(on);
		return true;
	}

	// The software sensor (blips composed into the mount bitmap, clipped to the circle), then the
	// mount onto the panel: HUD_SW_Class::update_motion_sensor with M1's mount shape.
	static bool update_motion_sensor(HUD_Class& hud, short time_elapsed)
	{
		if (!g_sensor_ok || (GET_GAME_OPTIONS() & _motion_sensor_does_not_work) || !MotionSensorActive)
			return false;
		if (!motion_sensor_has_changed() && time_elapsed != NONE)
			return false;
		hud.render_motion_sensor(time_elapsed);
		const screen_rectangle& r = *get_interface_rectangle(_motion_sensor_rect);
		hud.DrawShapeAtXY(iface(kSensorMount), r.left, r.top);
		return true;
	}

	static bool update(HUD_Class& hud, short time_elapsed)
	{
		const bool force = (time_elapsed == NONE);
		bool drawn = update_motion_sensor(hud, time_elapsed);
		hud.update_inventory_panel(force);
		hud.update_weapon_panel(force);
		hud.update_ammo_display(force);
		drawn |= update_energy(hud, time_elapsed);
		drawn |= update_oxygen(hud, time_elapsed);
		drawn |= update_respawn(hud, time_elapsed);
		return drawn || hud.ForceUpdate;
	}
};

bool m1_hud_update(HUD_Class& hud, short time_elapsed)
{
	return M1Hud::update(hud, time_elapsed);
}

void m1_draw_panel()
{
	static std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)> pict(nullptr, SDL_FreeSurface);
	static bool missing = false;
	if (!pict && !missing) {
		LoadedResource rsrc;
		if (get_picture_resource_from_images(kPanelPict, rsrc))
			pict = picture_to_surface(rsrc);
		if (!pict) {
			missing = true;
			printf("[3ds] M1 HUD: panel picture %d not found\n", kPanelPict);
		}
	}
	if (pict && HUD_Buffer) {
		SDL_Rect dst = { 0, 0, 640, 480 };
		SDL_BlitSurface(pict.get(), nullptr, HUD_Buffer, &dst);
	}
}

void m1_motion_sensor_shapes(uint16_t& mount, uint16_t& virgin_mount, uint16_t& aliens,
                             uint16_t& friends, uint16_t& enemies)
{
	// The software sensor path writes blips into the mount bitmap and assumes both mounts are
	// side x side (its asserts are compiled out under NDEBUG): check before using them.
	bitmap_definition* m = nullptr;
	bitmap_definition* v = nullptr;
	get_shape_bitmap_and_shading_table(iface(kSensorMount), &m, nullptr, NONE);
	get_shape_bitmap_and_shading_table(iface(kSensorVirginMount), &v, nullptr, NONE);
	g_sensor_ok = m && v && m->width == kSensorSide && m->height == kSensorSide
		&& v->width == kSensorSide && v->height == kSensorSide;
	if (!g_sensor_ok) {
		printf("[3ds] M1 HUD: motion sensor mounts not %dx%d (%dx%d, %dx%d): sensor off\n", kSensorSide, kSensorSide,
		       m ? int(m->width) : -1, m ? int(m->height) : -1, v ? int(v->width) : -1, v ? int(v->height) : -1);
		return;
	}
	mount = iface(kSensorMount);
	virgin_mount = iface(kSensorVirginMount);
	aliens = iface(kSensorAlien);
	friends = iface(kSensorFriend);
	enemies = iface(kSensorHostile);
}

bool m1_is_stock_hud_lua(const char* plugin_name, const char* hud_lua)
{
	return shapes_file_is_m1() && plugin_name && hud_lua
		&& std::strcmp(plugin_name, "Default HUD") == 0 && std::strcmp(hud_lua, "Default_HUD_M1.lua") == 0;
}

} // namespace a1_3ds
