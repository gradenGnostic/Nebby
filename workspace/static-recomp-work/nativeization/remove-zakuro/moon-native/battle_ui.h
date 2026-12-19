#pragma once
#include <stdint.h>
struct Context;
/* Title-owned native layout routing. No synthetic battle state/actions. */
void moon_battle_module(uint32_t base,uint32_t size);
void moon_battle_observer(void (*observer)(uint32_t));
void moon_battle_policy_query(uint32_t (*query)(void));
/* Low byte: verified native page role. Upper 24: selection, or 0xffffff.
 * Role zero clears the title snapshot on module unload/reload. */
void moon_battle_page_observer(void (*observer)(uint32_t));
/* Packed title observation: role[0:3], id[4:7], x[8:16], y[17:24],
 * valid[25]. No raw guest pointers cross the callback. */
void moon_battle_touch_observer(void (*observer)(uint32_t));
/* Packed Z-entry observation: active[0], entry-mask[1:4]. The entries are
 * native cards; the mask only follows which ones the retail page drew. */
void moon_battle_z_observer(void (*observer)(uint32_t));
void moon_battle_queue(struct Context *ctx);
int moon_battle_picture(struct Context *ctx);
int moon_battle_projection(struct Context *ctx,uint32_t core,float matrix[16]);
int moon_battle_pane_begin(struct Context*,uint32_t,uint32_t saved[12]);
void moon_battle_pane_end(struct Context*,uint32_t,const uint32_t saved[12]);
