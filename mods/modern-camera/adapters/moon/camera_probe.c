/* Read-only semantic camera tracing. No guest camera state is modified. */
#include "recomp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

extern uint32_t m040_base;
static int enabled(void) {
    static int mode = -1;
    if (mode < 0) {
        const char *value = getenv("NEBBY_MODERN_CAMERA_TRACE");
        mode = value && !strcmp(value, "1");
    }
    return mode;
}
static int vector(Context *ctx, uint32_t address, float out[3]) {
    if (!ctx->read_pages || address > UINT32_MAX - 11) return 0;
    for (unsigned i = 0; i < 12; ++i) {
        uint32_t a = address + i;
        const uint8_t *page = ctx->read_pages[a >> 12];
        if (!page) return 0;
        ((uint8_t *)out)[i] = page[a & 4095];
    }
    return 1;
}
static void trace(Context *ctx, uint32_t entry, const char *name) {
    if (ctx->r[15] != entry || !enabled()) return;
    static struct { uint32_t owner, caller, entry; unsigned count; } seen[128];
    unsigned slot;
    for (slot = 0; slot < 128; ++slot) {
        if (!seen[slot].count || (seen[slot].owner == ctx->r[0] &&
            seen[slot].caller == ctx->r[14] && seen[slot].entry == entry)) break;
    }
    if (slot == 128) return;
    seen[slot].owner = ctx->r[0]; seen[slot].caller = ctx->r[14]; seen[slot].entry = entry;
    unsigned count = ++seen[slot].count;
    if (count > 3 && count % 300) return;
    float position[3], target[3];
    int p = vector(ctx, ctx->r[1], position);
    int t = entry == 0x0040D2F8 && vector(ctx, ctx->r[2], target);
    fprintf(stderr, "CAMERA_PROBE %s owner=%08x caller=%08x field_base=%08x field_offset=%08x count=%u",
        name, ctx->r[0], ctx->r[14], m040_base, ctx->r[14] - m040_base, count);
    if (p) fprintf(stderr, " position=(%.3f,%.3f,%.3f)", position[0],position[1],position[2]);
    if (t) fprintf(stderr, " target=(%.3f,%.3f,%.3f)", target[0],target[1],target[2]);
    if (entry == 0x0040D2F8 && m040_base && ctx->r[14] == m040_base + 0x33AFC) {
        float bytes[3];
        uint32_t owner = ctx->r[4], target_object = 0, target_vtable = 0;
        if (owner <= UINT32_MAX - 0x100 && vector(ctx, owner + 0xF4, bytes)) {
            memcpy(&target_object, bytes, 4);
            if (vector(ctx, target_object, bytes)) memcpy(&target_vtable, bytes, 4);
        }
        fprintf(stderr, " area_controller=%08x target_object=%08x target_vtable=%08x", owner, target_object, target_vtable);
    }
    fputc('\n', stderr);
}
#define PROBE(symbol, address, name) \
    extern void __real_##symbol(Context *); \
    void __wrap_##symbol(Context *ctx) { trace(ctx,address,name); __real_##symbol(ctx); }
PROBE(f_0040D03C, 0x0040D03C, "BaseCamera.SetPosition")
PROBE(f_0040D2F8, 0x0040D2F8, "BaseCamera.SetupCameraLookAt")
