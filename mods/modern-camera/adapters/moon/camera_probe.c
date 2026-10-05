/* Read-only semantic camera tracing. No guest camera state is modified. */
#include "recomp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "../../core/modern_camera.h"

extern uint32_t m040_base;
static struct { float x,y; uint32_t recenter; double seconds; } host_input;
static float mouse_x,mouse_y;
static double last_camera_time;
static int camera_active;
uint32_t modern_camera_capture_requested(void) {
    return camera_active && host_input.seconds >= last_camera_time &&
        host_input.seconds-last_camera_time < 0.1;
}
void modern_camera_host_mouse(float x,float y,uint32_t captured) {
    if (captured) { mouse_x+=x;mouse_y+=y; }
    else { mouse_x=0;mouse_y=0; }
}
/* Called by the same cooperative execution thread as game camera updates. */
void modern_camera_host_stick(float x,float y,uint32_t recenter,double seconds) {
    host_input.x=x;host_input.y=y;host_input.recenter=recenter;host_input.seconds=seconds;
}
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
/* Explicit stage-two experiment, not the finished mod toggle. The final
 * adapter must additionally prove free-roam ownership before enabling this. */
static void follow_probe(Context *ctx) {
    static int mode = -1;
    static uint32_t camera;
    static McFollow state;
    if (mode < 0) {
        const char *value = getenv("NEBBY_MODERN_CAMERA_FOLLOW_PROBE");
        mode = value && !strcmp(value, "1");
    }
    if (!mode || ctx->r[15] != 0x0040D2F8 || !m040_base ||
        ctx->r[14] != m040_base + 0x33AFC) return;
    camera_active=1;last_camera_time=host_input.seconds;
    float focus[3];
    if (!vector(ctx, ctx->r[2], focus) || !ctx->write_pages) return;
    /* Validate every destination before altering any byte. These are the
     * controller's live stack vectors consumed by BaseCamera::LookAt. */
    for (unsigned arg = 1; arg <= 2; ++arg) {
        uint32_t address = ctx->r[arg];
        if (address > UINT32_MAX - 11) return;
        for (unsigned i = 0; i < 12; ++i)
            if (!ctx->write_pages[(address + i) >> 12]) return;
    }
    if (camera != ctx->r[0]) { mc_follow_reset(&state); camera = ctx->r[0]; }
    /* ~606 units observed retail camera distance in the field trace. */
    static McFollowConfig config = {600, 0, 0.22f, 0.5f, 0.08f};
    static double previous_time;
    float seconds = previous_time && host_input.seconds >= previous_time ?
        (float)(host_input.seconds-previous_time) : 0;
    previous_time=host_input.seconds;
    if (seconds > 0.1f) seconds=0.1f;
    mc_orbit_input(&config,host_input.x,host_input.y,mouse_x,mouse_y,seconds,2.0f,0.0025f,0.15f,0);
    mouse_x=0;mouse_y=0;
    McPose pose;
    if (!mc_follow_step(&state, &config, (McVec3){focus[0],focus[1],focus[2]}, seconds, &pose)) return;
    const McVec3 *values[2] = {&pose.position, &pose.target};
    for (unsigned arg = 1; arg <= 2; ++arg)
        for (unsigned i = 0; i < 12; ++i) {
            uint32_t address = ctx->r[arg] + i;
            ctx->write_pages[address >> 12][address & 4095] = ((const uint8_t *)values[arg-1])[i];
        }
    static unsigned writes;
    if (++writes == 1) fprintf(stderr,"MODERN_CAMERA_FIXED_FOLLOW owner=%08x controller=%08x semantic=FieldRo.ControllerTypeArea.LookAt renderer_override=0\n",camera,ctx->r[4]);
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
        uint32_t owner = ctx->r[4], target_object = 0, target_vtable = 0, target_method = 0;
        if (owner <= UINT32_MAX - 0x100 && vector(ctx, owner + 0xF4, bytes)) {
            memcpy(&target_object, bytes, 4);
            if (vector(ctx, target_object, bytes)) memcpy(&target_vtable, bytes, 4);
            if (target_vtable <= UINT32_MAX-0x3C && vector(ctx, target_vtable+0x30, bytes)) memcpy(&target_method,bytes,4);
        }
        fprintf(stderr, " area_controller=%08x target_object=%08x target_vtable=%08x target_method=%08x", owner, target_object, target_vtable,target_method);
    }
    fputc('\n', stderr);
}
#define PROBE(symbol, address, name) \
    extern void __real_##symbol(Context *); \
    void __wrap_##symbol(Context *ctx) { trace(ctx,address,name); __real_##symbol(ctx); }
PROBE(f_0040D03C, 0x0040D03C, "BaseCamera.SetPosition")
extern void __real_f_0040D2F8(Context *);
void __wrap_f_0040D2F8(Context *ctx) {
    trace(ctx, 0x0040D2F8, "BaseCamera.SetupCameraLookAt");
    follow_probe(ctx);
    __real_f_0040D2F8(ctx);
}
extern void __real_m040_f_000338B0(Context *);
void __wrap_m040_f_000338B0(Context *ctx) {
    static unsigned samples;
    if (enabled() && ctx->r[15] == m040_base+0x338B0 && samples++ < 3)
        fprintf(stderr,"CAMERA_AREA_UPDATE controller=%08x camera=%08x caller=%08x r4=%08x r5=%08x r6=%08x\n",ctx->r[0],ctx->r[1],ctx->r[14],ctx->r[4],ctx->r[5],ctx->r[6]);
    __real_m040_f_000338B0(ctx);
}
