// SPDX-License-Identifier: GPL-3.0-or-later
// Temporary headless build support for the Pokopia port on this host.
//
// ui/menu.cpp uses `#embed` (C23, clang 19+) and is still excluded from this image, which leaves
// its symbols unresolved; this file provides honest "not available" implementations for the menu.
// Audio is real: audio_mixer.c compiles and is linked (it only needed a newer clang for #embed in the
// menu and an SDL3 audio device at run time).
#include <stdint.h>
#include <stdio.h>
#include <vulkan/vulkan.h>

#include "audren.h"

// The menu overlay is not built in this image; its callers in gfx/input still reference these.
int menu_is_open(void) { return 0; }
int menu_font_check(void) { return 1; }
void menu_overlay_draw(VkCommandBuffer cb) { (void)cb; }

// ui/menu_sdl.cpp and the ov_* files are excluded from this headless image; their callers in gfx/input still
// reference these. None of them drive the first frame: the overlay stays off, the window keeps the
// defaults, and the movie path reports "not available" instead of pretending to play.
#include <SDL3/SDL_events.h>
#include "ui/menu.h"
#include "movie.h"
#include "input_sdl.h"
#include "host.h"

void menu_toggle(void) {}
void menu_perf_cycle(void) {}
void menu_event_key(int key, int down) { (void)key; (void)down; }
void menu_event_mouse_pos(float x, float y) { (void)x; (void)y; }
void menu_event_mouse_button(int button, int down) { (void)button; (void)down; }
void menu_event_wheel(float dx, float dy) { (void)dx; (void)dy; }
void menu_event_focus(int focused) { (void)focused; }
int menu_overlay_frame(uint64_t frame, const MenuTarget *t, const char **shot) {
    (void)frame; (void)t; (void)shot; return 0;
}
void menu_vk_release(void) {}

void movie_set_guest(const MovieGuest *g) { (void)g; }
void movie_set_clock(uint64_t (*clock)(void)) { (void)clock; }
int movie_quiet(uint64_t obj) { (void)obj; return 1; }

void menu_sdl_event(const SDL_Event *e) { (void)e; }
void movie_set_pace(int on) { (void)on; }
int movie_stats(uint64_t obj, MovieStats *out) { (void)obj; (void)out; return 0; }
const char *const movie_symbols[MOVIE_ENTRIES] = {0};
void movie_tick(Cpu *c) { (void)c; }
