/*
	Aleph One for the Nintendo 3DS: the bottom-screen main menu (docs/3ds/MENU.md, UX1 U2).

	For the three Marathon scenarios the main menu splits over both screens:

	- top: the scenario's menu picture with the buttons filled in (Marathon 2,
	  Infinity: each button rectangle interpolated from its surroundings, the
	  centre emblem kept) or recomposed without the button panel (Marathon 1);
	  the engine draws no highlight and no badge (hooks in interface.cpp);
	- bottom: a big BEGIN NEW GAME button and a two-column grid of the other
	  entries, skinned with the scenario's own dialog theme. The port owns the
	  cursor: D-Pad moves it, A chooses, a tap chooses on release.

	The engine brackets each repaint of the menu (update_interface_display) with
	menu_frame_begin/end: inside the bracket the 640x480 present keeps the bottom
	screen; after it the menu takes the screen (input_3ds.cpp
	bottom_take_for_menu) and presents its picture when it changed. Any other
	present (a dialog, the credits, a chapter, the demo's fade) hands the screen
	back to the legend as before (bottom_game(false)), and menu_bottom_lost()
	runs. A choice is sent as an SDL user event and carried out in the engine's
	event loop (menu_event, from shell.cpp), never from SDL's event filter.

	Any other scenario keeps today's menu: main_menu_custom() is false and every
	hook does nothing.

	This program is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 3 of the License, or
	(at your option) any later version.
*/
#include "a1_3ds_platform.h"

#include "cseries.h"
#include "FileHandler.h"
#include "images.h"
#include "interface.h"
#include "interface_menus.h"
#include "Scenario.h"
#include "screen_definitions.h"
#include "screen_drawing.h"
#include "sdl_dialogs.h"
#include "sdl_fonts.h"
#include "shell.h"

#include <SDL2/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

extern bool shapes_file_is_m1();   // RenderMain/shapes.cpp

namespace a1_3ds {

double elapsed_ms();                     // a1_3ds_platform.cpp
bool bottom_take_for_menu();             // input_3ds.cpp
bool input_debug_enabled();              // input_3ds.cpp

namespace {

constexpr int kW = 320, kH = 240;

enum class Support { Unknown, Custom, Classic };
Support s_support = Support::Unknown;
bool s_m1 = false;

// The menu's entries: the engine's item, the label, the grid cell. Row 0 is
// the big button; rows 1-4 have two columns.
struct Entry
{
	short item;
	const char* label;
	int row, col;
};
constexpr Entry kEntries[] = {
	{iNewGame, "BEGIN NEW GAME", 0, 0},
	{iLoadGame, "CONTINUE", 1, 0},
	{iPreferences, "PREFERENCES", 1, 1},
	{iReplaySavedFilm, "REPLAY SAVED", 2, 0},
	{iReplayLastFilm, "REPLAY LAST", 2, 1},
	{iSaveLastFilm, "SAVE LAST", 3, 0},
	{iCredits, "CREDITS", 3, 1},
	{iAbout, "ABOUT", 4, 0},
	{iQuit, "QUIT", 4, 1},
};
constexpr int kEntryCount = sizeof kEntries / sizeof kEntries[0];
constexpr int kRows = 5;

// Interface rectangles whose painted buttons are filled in on the top picture
// (every menu button but the CREDITS emblem and the badge).
constexpr short kFilledItems[] = {iNewGame, iLoadGame, iGatherGame, iJoinGame, iPreferences,
                                  iReplayLastFilm, iSaveLastFilm, iReplaySavedFilm, iQuit};
constexpr int kFillMargin = 12;  // the painted pills (~3 px past their rectangles) and their dark halos

std::shared_ptr<SDL_Surface> s_clean;   // the top picture, buttons filled in
SDL_Surface* s_bottom = nullptr;        // the composed bottom screen
SDL_Surface* s_backdrop = nullptr;      // its background: the clean picture, blurred, darkened

bool s_bracket = false;   // inside menu_frame_begin/end
bool s_owned = false;     // the menu holds the bottom screen
bool s_dirty = true;
int s_cursor = 0;         // index into kEntries
int s_pressed = -1;       // the entry under a finger that went down on it
int s_col_memory = 0;     // the column to go back to when leaving row 0
bool s_enabled[kEntryCount];
Uint32 s_event_type = 0;

SDL_Rect cell_rect(int pill_h, const Entry& e)
{
	// 5 rows of pills, 12 px under the big one, 6 px between the others, then the hint line.
	const int block = 5 * pill_h + 12 + 3 * 6 + 8 + 16;
	const int top = (kH - block) / 2;
	if (e.row == 0)
		return SDL_Rect{16, top, kW - 32, pill_h};
	const int y = top + pill_h + 12 + (e.row - 1) * (pill_h + 6);
	return SDL_Rect{e.col == 0 ? 16 : 164, y, 140, pill_h};
}

// The theme's button images are used when their height suits the grid (20-32 px); otherwise the
// theme's colours draw the pills.
bool theme_caps_usable()
{
	if (!use_theme_images(BUTTON_WIDGET))
		return false;
	SDL_Surface* l = get_theme_image(BUTTON_WIDGET, DEFAULT_STATE, BUTTON_L_IMAGE);
	return l && l->h >= 20 && l->h <= 32;
}

int pill_height()
{
	if (SDL_Surface* l = theme_caps_usable() ? get_theme_image(BUTTON_WIDGET, DEFAULT_STATE, BUTTON_L_IMAGE) : nullptr)
		return l->h;
	return 26;
}

// get_theme_color maps into the dialogs' RGB555 surface (sdl_dialogs.cpp).
uint32_t theme_rgb(SDL_Surface* dst, int state, int which)
{
	const uint32 p = get_theme_color(BUTTON_WIDGET, state, which);
	const Uint8 r = static_cast<Uint8>(((p >> 10) & 31) * 255 / 31);
	const Uint8 g = static_cast<Uint8>(((p >> 5) & 31) * 255 / 31);
	const Uint8 b = static_cast<Uint8>((p & 31) * 255 / 31);
	return SDL_MapRGB(dst->format, r, g, b);
}

// --- The top picture -----------------------------------------------------------

SDL_Surface* new_surface(int w, int h)
{
	return SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_RGB888);
}

// Fills the pixels whose mask is 0 from the pixels whose mask is 1, by
// push-pull: a pyramid of premultiplied 2x2 averages, then each level's holes
// taken from the level above, bilinearly; then detail borrowed from elsewhere
// in the picture (below). Mask 2: kept as it is but not a source
// (the CREDITS emblem, whose yellow would tint the fill). Smooth over a nebula,
// black over black.
void fill_holes(SDL_Surface* s, const std::vector<uint8_t>& mask, int src_top)
{
	struct Level
	{
		int w, h;
		std::vector<float> c;   // premultiplied r, g, b
		std::vector<float> a;   // weight 0..1
	};
	std::vector<Level> lv;
	Level l0{s->w, s->h, std::vector<float>(3 * s->w * s->h), std::vector<float>(s->w * s->h)};
	for (int y = 0; y < s->h; ++y)
	{
		const Uint32* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch);
		for (int x = 0; x < s->w; ++x)
		{
			const int i = y * s->w + x;
			const float a = mask[i] == 1 ? 1.0f : 0.0f;
			Uint8 r, g, b;
			SDL_GetRGB(row[x], s->format, &r, &g, &b);
			l0.c[3 * i] = r * a;
			l0.c[3 * i + 1] = g * a;
			l0.c[3 * i + 2] = b * a;
			l0.a[i] = a;
		}
	}
	lv.push_back(std::move(l0));
	while (lv.back().w > 1 || lv.back().h > 1)
	{
		const Level& f = lv.back();
		Level n{(f.w + 1) / 2, (f.h + 1) / 2, {}, {}};
		n.c.assign(3 * n.w * n.h, 0.0f);
		n.a.assign(n.w * n.h, 0.0f);
		for (int y = 0; y < n.h; ++y)
			for (int x = 0; x < n.w; ++x)
			{
				float c[3] = {0, 0, 0}, a = 0;
				int k = 0;
				for (int dy = 0; dy < 2; ++dy)
					for (int dx = 0; dx < 2; ++dx)
					{
						const int fx = std::min(2 * x + dx, f.w - 1), fy = std::min(2 * y + dy, f.h - 1);
						const int i = fy * f.w + fx;
						c[0] += f.c[3 * i];
						c[1] += f.c[3 * i + 1];
						c[2] += f.c[3 * i + 2];
						a += f.a[i];
						++k;
					}
				const int i = y * n.w + x;
				n.c[3 * i] = c[0] / k;
				n.c[3 * i + 1] = c[1] / k;
				n.c[3 * i + 2] = c[2] / k;
				n.a[i] = a / k;
			}
		lv.push_back(std::move(n));
	}
	// The top level: normalise (an all-hole picture stays black).
	{
		Level& t = lv.back();
		for (int i = 0; i < t.w * t.h; ++i)
		{
			const float a = t.a[i] > 0 ? t.a[i] : 1.0f;
			for (int j = 0; j < 3; ++j)
				t.c[3 * i + j] /= a;
			t.a[i] = 1.0f;
		}
	}
	// Pull: each level's colour = its premultiplied colour + (1 - weight) x the coarser level, bilinear.
	for (int k = static_cast<int>(lv.size()) - 2; k >= 0; --k)
	{
		Level& f = lv[k];
		const Level& u = lv[k + 1];
		for (int y = 0; y < f.h; ++y)
		{
			const float uy = std::max(0.0f, std::min((y + 0.5f) / 2 - 0.5f, static_cast<float>(u.h - 1)));
			const int y0 = static_cast<int>(uy), y1 = std::min(y0 + 1, u.h - 1);
			const float fy = uy - y0;
			for (int x = 0; x < f.w; ++x)
			{
				const int i = y * f.w + x;
				const float w = std::min(1.0f, f.a[i]);
				if (w >= 1.0f)
				{
					for (int j = 0; j < 3; ++j)
						f.c[3 * i + j] /= f.a[i];
					f.a[i] = 1.0f;
					continue;
				}
				const float ux = std::max(0.0f, std::min((x + 0.5f) / 2 - 0.5f, static_cast<float>(u.w - 1)));
				const int x0 = static_cast<int>(ux), x1 = std::min(x0 + 1, u.w - 1);
				const float fx = ux - x0;
				for (int j = 0; j < 3; ++j)
				{
					const float top = u.c[3 * (y0 * u.w + x0) + j] * (1 - fx) + u.c[3 * (y0 * u.w + x1) + j] * fx;
					const float bot = u.c[3 * (y1 * u.w + x0) + j] * (1 - fx) + u.c[3 * (y1 * u.w + x1) + j] * fx;
					f.c[3 * i + j] = f.c[3 * i + j] + (1 - w) * (top * (1 - fy) + bot * fy);
				}
				f.a[i] = 1.0f;
			}
		}
	}
	// Texture: the pyramid gives the holes the right colours but no detail, and a
	// large hole then reads as a smudge. Each 48x48 block of hole borrows the
	// detail (picture minus its low-pass, the pyramid's 1/8 level) of a random
	// block of the picture with no hole in it: stars and mottling of the same
	// nebula.
	const Level& f = lv[0];
	const Level& low = lv[std::min<size_t>(3, lv.size() - 1)];
	const int scale = 1 << std::min<int>(3, static_cast<int>(lv.size()) - 1);
	auto lowpass = [&](int x, int y, int j) {
		const float ux = std::max(0.0f, std::min((x + 0.5f) / scale - 0.5f, static_cast<float>(low.w - 1)));
		const float uy = std::max(0.0f, std::min((y + 0.5f) / scale - 0.5f, static_cast<float>(low.h - 1)));
		const int x0 = static_cast<int>(ux), x1 = std::min(x0 + 1, low.w - 1);
		const int y0 = static_cast<int>(uy), y1 = std::min(y0 + 1, low.h - 1);
		const float fx = ux - x0, fy = uy - y0;
		const float t = low.c[3 * (y0 * low.w + x0) + j] * (1 - fx) + low.c[3 * (y0 * low.w + x1) + j] * fx;
		const float bt = low.c[3 * (y1 * low.w + x0) + j] * (1 - fx) + low.c[3 * (y1 * low.w + x1) + j] * fx;
		return t * (1 - fy) + bt * fy;
	};
	auto pixel_at = [&](int x, int y, Uint8 c[3]) {
		const Uint32* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch);
		SDL_GetRGB(row[x], s->format, &c[0], &c[1], &c[2]);
	};
	constexpr int kBlock = 32;
	uint32_t seed = 0x9e3779b9u;
	auto next = [&]() { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
	std::vector<Uint32> out(s->w * s->h, 0);
	for (int by = 0; by < s->h; by += kBlock)
		for (int bx = 0; bx < s->w; bx += kBlock)
		{
			const int bw = std::min(kBlock, s->w - bx), bh = std::min(kBlock, s->h - by);
			bool any = false;
			for (int y = by; y < by + bh && !any; ++y)
				for (int x = bx; x < bx + bw && !any; ++x)
					any = mask[y * s->w + x] == 0;
			if (!any)
				continue;
			// A source block of plain nebula: no hole, no emblem, under the logo
			// (src_top), not in the Bungie corner, and no high-contrast detail
			// (lettering).
			int sx = -1, sy = -1;
			for (int tries = 0; tries < 128 && sx < 0 && src_top < s->h - bh; ++tries)
			{
				const int cx = static_cast<int>(next() % static_cast<uint32_t>(s->w - bw + 1));
				const int cy = src_top + static_cast<int>(next() % static_cast<uint32_t>(s->h - bh - src_top + 1));
				bool clean = !(cx + bw > s->w * 3 / 4 && cy + bh > s->h * 7 / 8);
				for (int y = cy; y < cy + bh && clean; y += 2)
					for (int x = cx; x < cx + bw && clean; x += 2)
					{
						clean = mask[y * s->w + x] == 1;
						if (clean)
						{
							Uint8 q[3];
							pixel_at(x, y, q);
							const float l = 0.3f * (q[0] - lowpass(x, y, 0)) + 0.59f * (q[1] - lowpass(x, y, 1)) +
							                0.11f * (q[2] - lowpass(x, y, 2));
							clean = l < 90 && l > -90;
						}
					}
				if (clean)
				{
					sx = cx;
					sy = cy;
				}
			}
			for (int y = by; y < by + bh; ++y)
				for (int x = bx; x < bx + bw; ++x)
				{
					const int i = y * s->w + x;
					if (mask[i] != 0)
						continue;
					Uint8 c[3];
					float d[3] = {0, 0, 0};
					if (sx >= 0)
					{
						const int qx = sx + (x - bx), qy = sy + (y - by);
						Uint8 q[3];
						pixel_at(qx, qy, q);
						for (int j = 0; j < 3; ++j)
							d[j] = q[j] - lowpass(qx, qy, j);
					}
					for (int j = 0; j < 3; ++j)
						c[j] = static_cast<Uint8>(std::max(0.0f, std::min(255.0f, f.c[3 * i + j] + d[j])));
					out[i] = SDL_MapRGB(s->format, c[0], c[1], c[2]);
				}
		}
	for (int y = 0; y < s->h; ++y)
	{
		Uint32* row = reinterpret_cast<Uint32*>(static_cast<Uint8*>(s->pixels) + y * s->pitch);
		for (int x = 0; x < s->w; ++x)
			if (mask[y * s->w + x] == 0)
				row[x] = out[y * s->w + x];
	}
}

// Marathon 1: the menu is composed from collection 10 (images.cpp
// create_m1_menu_surfaces); the same composition without the button panel.
std::shared_ptr<SDL_Surface> compose_m1()
{
	std::shared_ptr<SDL_Surface> s(new_surface(640, 480), SDL_FreeSurface);
	if (!s)
		return nullptr;
	SDL_FillRect(s.get(), nullptr, SDL_MapRGB(s->format, 0, 0, 0));
	if (SDL_Surface* probe = get_shape_surface(0, 10))
		SDL_FreeSurface(probe);
	else
	{
		// The menu shapes are not loaded yet (as in create_m1_menu_surfaces).
		mark_collection_for_loading(10);
		load_collections(false, false);
	}
	const struct { int shape, x, y; } parts[] = {{0, 75, 0}, {19, 191, 466}};   // logo, copyright line
	for (const auto& p : parts)
		if (SDL_Surface* shape = get_shape_surface(p.shape, 10))
		{
			SDL_Rect dst = {p.x, p.y, shape->w, shape->h};
			SDL_BlitSurface(shape, nullptr, s.get(), &dst);
			SDL_FreeSurface(shape);
		}
	return s;
}

std::shared_ptr<SDL_Surface> clean_picture()
{
	const double t0 = elapsed_ms();
	if (s_m1)
		return compose_m1();
	LoadedResource rsrc;
	if (!get_picture_resource_from_images(MAIN_MENU_BASE, rsrc))
		return nullptr;
	auto pict = picture_to_surface(rsrc);
	if (!pict || pict->w != 640 || pict->h > 480)
		return nullptr;
	std::shared_ptr<SDL_Surface> s(SDL_ConvertSurfaceFormat(pict.get(), SDL_PIXELFORMAT_RGB888, 0), SDL_FreeSurface);
	if (!s)
		return nullptr;
	// The picture is centred in the 640x480 screen (images.cpp draw_picture_surface).
	const int oy = (480 - s->h) / 2;
	std::vector<uint8_t> mask(s->w * s->h, 1);
	int holes = 0;
	for (short item : kFilledItems)
	{
		const screen_rectangle* r = get_interface_rectangle(item - 1 + START_OF_MENU_INTERFACE_RECTS);
		if (r->right <= r->left || r->bottom <= r->top)
			continue;
		const int x0 = std::max(0, r->left - kFillMargin), x1 = std::min(s->w, r->right + kFillMargin);
		const int y0 = std::max(0, r->top - oy - kFillMargin), y1 = std::min(s->h, r->bottom - oy + kFillMargin);
		for (int y = y0; y < y1; ++y)
			for (int x = x0; x < x1; ++x)
				if (mask[y * s->w + x])
				{
					mask[y * s->w + x] = 0;
					++holes;
				}
	}
	// The CREDITS emblem stays, but its yellow must not tint the fill around it.
	{
		const screen_rectangle* r = get_interface_rectangle(iCredits - 1 + START_OF_MENU_INTERFACE_RECTS);
		const int x0 = std::max(0, static_cast<int>(r->left)), x1 = std::min(s->w, static_cast<int>(r->right));
		const int y0 = std::max(0, r->top - oy), y1 = std::min(s->h, r->bottom - oy);
		// Only its bright (gold) pixels are kept; the dark corners of its
		// rectangle, button ends and shadow, are filled like the buttons.
		for (int y = y0; y < y1; ++y)
		{
			const Uint32* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch);
			for (int x = x0; x < x1; ++x)
			{
				Uint8 cr, cg, cb;
				SDL_GetRGB(row[x], s->format, &cr, &cg, &cb);
				const bool gold = cr > 90 && cg > 70 && cr > cb + 40;
				if (!gold)
				{
					if (mask[y * s->w + x] == 1)
						++holes;
					mask[y * s->w + x] = 0;
				}
				else if (mask[y * s->w + x] == 1)
					mask[y * s->w + x] = 2;
			}
		}
	}
	// Gold anywhere (the logo and its glow) stays but is not a source either.
	for (int y = 0; y < s->h; ++y)
	{
		const Uint32* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s->pixels) + y * s->pitch);
		for (int x = 0; x < s->w; ++x)
			if (mask[y * s->w + x] == 1)
			{
				Uint8 cr, cg, cb;
				SDL_GetRGB(row[x], s->format, &cr, &cg, &cb);
				if (cr > 90 && cg > 70 && cr > cb + 40)
					mask[y * s->w + x] = 2;
			}
	}
	// Detail sources start under the logo: the first button row, less the margin.
	int src_top = s->h;
	for (short item : kFilledItems)
	{
		const screen_rectangle* r = get_interface_rectangle(item - 1 + START_OF_MENU_INTERFACE_RECTS);
		if (r->bottom > r->top)
			src_top = std::min(src_top, r->top - oy - kFillMargin);
	}
	fill_holes(s.get(), mask, std::max(0, src_top));
	printf("[3ds] +%.1f ms: menu: top picture cleaned (%dx%d, %d pixels filled, %.1f ms)\n", elapsed_ms(),
	       s->w, s->h, holes, elapsed_ms() - t0);
	return s;
}

// --- The bottom screen ---------------------------------------------------------------

// The clean picture as it sits in the 640x480 screen, box-averaged to 80x60,
// bilinearly enlarged to 320x240 and darkened.
void make_backdrop()
{
	s_backdrop = new_surface(kW, kH);
	if (!s_backdrop)
		return;
	SDL_FillRect(s_backdrop, nullptr, SDL_MapRGB(s_backdrop->format, 0, 0, 0));
	if (!s_clean)
		return;
	constexpr int sw = 80, sh = 60, k = 8;
	std::vector<float> small(3 * sw * sh, 0.0f);
	const int oy = (480 - s_clean->h) / 2;
	for (int y = 0; y < s_clean->h; ++y)
	{
		const Uint32* row = reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(s_clean->pixels) + y * s_clean->pitch);
		const int sy = (y + oy) / k;
		for (int x = 0; x < s_clean->w; ++x)
		{
			Uint8 r, g, b;
			SDL_GetRGB(row[x], s_clean->format, &r, &g, &b);
			float* p = &small[3 * (sy * sw + x / k)];
			p[0] += r;
			p[1] += g;
			p[2] += b;
		}
	}
	constexpr float kDarken = 0.45f / (k * k);
	for (int y = 0; y < kH; ++y)
	{
		Uint32* row = reinterpret_cast<Uint32*>(static_cast<Uint8*>(s_backdrop->pixels) + y * s_backdrop->pitch);
		const float uy = std::max(0.0f, std::min((y + 0.5f) / 4 - 0.5f, static_cast<float>(sh - 1)));
		const int y0 = static_cast<int>(uy), y1 = std::min(y0 + 1, sh - 1);
		const float fy = uy - y0;
		for (int x = 0; x < kW; ++x)
		{
			const float ux = std::max(0.0f, std::min((x + 0.5f) / 4 - 0.5f, static_cast<float>(sw - 1)));
			const int x0 = static_cast<int>(ux), x1 = std::min(x0 + 1, sw - 1);
			const float fx = ux - x0;
			Uint8 c[3];
			for (int j = 0; j < 3; ++j)
			{
				const float t = small[3 * (y0 * sw + x0) + j] * (1 - fx) + small[3 * (y0 * sw + x1) + j] * fx;
				const float b = small[3 * (y1 * sw + x0) + j] * (1 - fx) + small[3 * (y1 * sw + x1) + j] * fx;
				c[j] = static_cast<Uint8>(std::min(255.0f, (t * (1 - fy) + b * fy) * kDarken));
			}
			row[x] = SDL_MapRGB(s_backdrop->format, c[0], c[1], c[2]);
		}
	}
}

void draw_label(const char* text, const SDL_Rect& r, uint32_t pixel)
{
	uint16 style = 0;
	const font_info* font = get_theme_font(BUTTON_WIDGET, style);
	if (!font)
		return;
	const int tw = text_width(text, font, style);
	const int base = r.y + (r.h + font->get_ascent() - font->get_descent()) / 2;
	draw_text(s_bottom, text, r.x + (r.w - tw) / 2, base, pixel, font, style);
}

void draw_pill(const SDL_Rect& r, int state)
{
	if (theme_caps_usable())
	{
		SDL_Surface* left = get_theme_image(BUTTON_WIDGET, state, BUTTON_L_IMAGE);
		SDL_Surface* right = get_theme_image(BUTTON_WIDGET, state, BUTTON_R_IMAGE);
		if (left && right)
		{
			const int cw = std::max(1, r.w - left->w - right->w);
			SDL_Surface* centre = get_theme_image(BUTTON_WIDGET, state, BUTTON_C_IMAGE, cw);   // ours to free
			SDL_Rect d = {r.x, r.y, left->w, left->h};
			SDL_BlitSurface(left, nullptr, s_bottom, &d);
			if (centre)
			{
				d = SDL_Rect{r.x + left->w, r.y, centre->w, centre->h};
				SDL_BlitSurface(centre, nullptr, s_bottom, &d);
				SDL_FreeSurface(centre);
			}
			d = SDL_Rect{r.x + left->w + cw, r.y, right->w, right->h};
			SDL_BlitSurface(right, nullptr, s_bottom, &d);
			return;
		}
	}
	// A theme without button images: its colours, a frame and a fill.
	SDL_FillRect(s_bottom, &r, theme_rgb(s_bottom, state, FRAME_COLOR));
	SDL_Rect in = {r.x + 1, r.y + 1, r.w - 2, r.h - 2};
	SDL_FillRect(s_bottom, &in, theme_rgb(s_bottom, state, BACKGROUND_COLOR));
}

void draw_bottom()
{
	if (!s_bottom)
		s_bottom = new_surface(kW, kH);
	if (!s_bottom)
		return;
	if (!s_backdrop)
		make_backdrop();
	if (s_backdrop)
		SDL_BlitSurface(s_backdrop, nullptr, s_bottom, nullptr);
	const int ph = pill_height();
	for (int i = 0; i < kEntryCount; ++i)
	{
		const SDL_Rect r = cell_rect(ph, kEntries[i]);
		int state = DEFAULT_STATE;
		if (!s_enabled[i])
			state = DISABLED_STATE;
		else if (i == s_pressed)
			state = PRESSED_STATE;
		else if (i == s_cursor)
			state = ACTIVE_STATE;
		draw_pill(r, state);
		draw_label(kEntries[i].label, r, theme_rgb(s_bottom, state, FOREGROUND_COLOR));
		if (i == s_cursor && s_pressed < 0)
		{
			// The cursor: a 2 px frame in the active text colour, as in the mock.
			const uint32_t c = theme_rgb(s_bottom, ACTIVE_STATE, FOREGROUND_COLOR);
			const SDL_Rect edges[] = {{r.x - 3, r.y - 3, r.w + 6, 2}, {r.x - 3, r.y + r.h + 1, r.w + 6, 2},
			                          {r.x - 3, r.y - 3, 2, r.h + 6}, {r.x + r.w + 1, r.y - 3, 2, r.h + 6}};
			for (const SDL_Rect& e : edges)
				SDL_FillRect(s_bottom, &e, c);
		}
	}
	const SDL_Rect last = cell_rect(ph, kEntries[kEntryCount - 1]);
	draw_label("D-PAD MOVE   A CHOOSE   OR TAP", SDL_Rect{0, last.y + last.h + 8, kW, 16},
	           theme_rgb(s_bottom, DISABLED_STATE, FOREGROUND_COLOR));
}

void present()
{
	draw_bottom();
	if (s_bottom)
		present_bottom(s_bottom->pixels, s_bottom->pitch);
	s_dirty = false;
}

void choose(int entry)
{
	if (entry < 0 || entry >= kEntryCount || !s_enabled[entry])
		return;
	SDL_Event e;
	SDL_zero(e);
	e.type = s_event_type;
	e.user.code = kEntries[entry].item;
	SDL_PushEvent(&e);
}

int entry_at(int row, int col)
{
	for (int i = 0; i < kEntryCount; ++i)
		if (kEntries[i].row == row && (row == 0 || kEntries[i].col == col))
			return i;
	return -1;
}

void move(int drow, int dcol)
{
	const Entry& cur = kEntries[s_cursor];
	int target = -1;
	if (dcol)
	{
		if (cur.row == 0)
			return;
		const int i = entry_at(cur.row, cur.col + dcol);
		if (i >= 0 && s_enabled[i])
			target = i;
	}
	else
	{
		const int col = cur.row == 0 ? s_col_memory : cur.col;
		for (int row = cur.row + drow; row >= 0 && row < kRows && target < 0; row += drow)
		{
			const int i = entry_at(row, col);
			if (i >= 0 && s_enabled[i])
				target = i;
			else if (row > 0)
			{
				const int other = entry_at(row, 1 - col);   // the other column of a row with a greyed cell
				if (other >= 0 && s_enabled[other])
					target = other;
			}
		}
	}
	if (target < 0 || target == s_cursor)
		return;
	if (kEntries[target].row > 0)
		s_col_memory = kEntries[target].col;
	s_cursor = target;
	s_dirty = true;
}

int hit(float tx, float ty)
{
	const int ph = pill_height();
	for (int i = 0; i < kEntryCount; ++i)
	{
		const SDL_Rect r = cell_rect(ph, kEntries[i]);
		if (tx >= r.x && tx < r.x + r.w && ty >= r.y && ty < r.y + r.h)
			return i;
	}
	return -1;
}

void decide_support()
{
	const std::string id = Scenario::instance()->GetID();
	s_m1 = shapes_file_is_m1();
	// debug-input logs on the bottom screen, so the menu cannot have it: the classic menu then.
	const bool known = !input_debug_enabled() && (id == "Marathon 2" || id == "Marathon Infinity" || (s_m1 && id == "Marathon 1.2"));
	bool rects_ok = true;
	if (known && !s_m1)
		for (const Entry& e : kEntries)
		{
			if (e.item == iAbout)
				continue;   // the badge's rectangle is set when the badge is first drawn
			const screen_rectangle* r = get_interface_rectangle(e.item - 1 + START_OF_MENU_INTERFACE_RECTS);
			if (r->right <= r->left || r->bottom <= r->top || r->left < 0 || r->right > 640 || r->top < 0 ||
			    r->bottom > 480)
				rects_ok = false;
		}
	s_support = known && rects_ok ? Support::Custom : Support::Classic;
	if (s_support == Support::Custom)
	{
		s_clean = clean_picture();
		if (!s_clean)
			s_support = Support::Classic;
	}
	if (s_support == Support::Custom)
		s_event_type = SDL_RegisterEvents(1);
	if (s_event_type == static_cast<Uint32>(-1))
		s_support = Support::Classic;
	if (s_support == Support::Custom)
		printf("[3ds] menu: theme button images %d, colours default %08lx active %08lx pressed %08lx disabled %08lx\n",
		       use_theme_images(BUTTON_WIDGET) ? 1 : 0,
		       static_cast<unsigned long>(get_theme_color(BUTTON_WIDGET, DEFAULT_STATE, FOREGROUND_COLOR)),
		       static_cast<unsigned long>(get_theme_color(BUTTON_WIDGET, ACTIVE_STATE, FOREGROUND_COLOR)),
		       static_cast<unsigned long>(get_theme_color(BUTTON_WIDGET, PRESSED_STATE, FOREGROUND_COLOR)),
		       static_cast<unsigned long>(get_theme_color(BUTTON_WIDGET, DISABLED_STATE, FOREGROUND_COLOR)));
	printf("[3ds] +%.1f ms: menu: scenario \"%s\"%s: %s main menu\n", elapsed_ms(), id.c_str(), s_m1 ? " (M1 shapes)" : "",
	       s_support == Support::Custom ? "bottom-screen" : "classic");
}

} // namespace

bool main_menu_custom()
{
	if (s_support == Support::Unknown)
		decide_support();
	return s_support == Support::Custom;
}

std::shared_ptr<SDL_Surface> menu_top_picture(int pict_resource_number)
{
	if (pict_resource_number != MAIN_MENU_BASE || !main_menu_custom())
		return nullptr;
	return s_clean;
}

void menu_frame_begin()
{
	s_bracket = main_menu_custom();
}

void menu_frame_end()
{
	if (!s_bracket)
		return;
	s_bracket = false;
	if (!s_owned)
	{
		if (!bottom_take_for_menu())
			return;
		s_owned = true;
		s_dirty = true;
		s_pressed = -1;
		for (int i = 0; i < kEntryCount; ++i)
			s_enabled[i] = enabled_item(kEntries[i].item);   // a stat for the films: once per taking
		if (!s_enabled[s_cursor])
			s_cursor = 0;
	}
	if (s_dirty)
		present();
}

bool menu_frame_active()
{
	return s_bracket;
}

void menu_bottom_lost()
{
	s_owned = false;
	s_pressed = -1;
}

void menu_force_redraw()
{
	s_pressed = -1;   // a press cut off by HOME or sleep never sees its release
	s_dirty = true;
}

void menu_displayed()
{
	s_cursor = 0;
	s_col_memory = 0;
	s_dirty = true;
}

// D-Pad and A belong to the menu: it is up and no dialog is open (the engine's highlight is not drawn,
// so the engine must not act on them either, even before the repaint takes the bottom screen).
bool menu_input_active()
{
	return s_support == Support::Custom && get_game_state() == _display_main_menu && top_dialog == nullptr;
}

bool menu_button(int controller_button)
{
	switch (controller_button)
	{
		case SDL_CONTROLLER_BUTTON_DPAD_UP: move(-1, 0); break;
		case SDL_CONTROLLER_BUTTON_DPAD_DOWN: move(1, 0); break;
		case SDL_CONTROLLER_BUTTON_DPAD_LEFT: move(0, -1); break;
		case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: move(0, 1); break;
		case SDL_CONTROLLER_BUTTON_A: choose(s_cursor); break;
		default: return false;
	}
	return true;
}

bool menu_touch(int phase, float tx, float ty)
{
	if (!s_owned)
		return false;
	const int i = hit(tx, ty);
	if (phase == 0)   // down
	{
		s_pressed = (i >= 0 && s_enabled[i]) ? i : -1;
		if (s_pressed >= 0)
		{
			s_cursor = s_pressed;
			if (kEntries[s_cursor].row > 0)
				s_col_memory = kEntries[s_cursor].col;
		}
		s_dirty = true;
	}
	else if (phase == 2)   // up: choose if the finger is still on the entry it went down on
	{
		const int was = s_pressed;
		s_pressed = -1;
		s_dirty = true;
		if (was >= 0 && was == i)
			choose(was);
	}
	else if (s_pressed >= 0 && i != s_pressed)   // slid off: the press is cancelled
	{
		s_pressed = -1;
		s_dirty = true;
	}
	return true;
}

bool menu_event(const SDL_Event& e)
{
	if (s_event_type == 0 || e.type != s_event_type)
		return false;
	if (get_game_state() == _display_main_menu && enabled_item(static_cast<short>(e.user.code)))
	{
		if (!interface_fade_finished())
			stop_interface_fade();   // as the engine's key and click paths do (shell.cpp, interface.cpp)
		do_menu_item_command(mInterface, static_cast<short>(e.user.code), false);
	}
	return true;
}

} // namespace a1_3ds
