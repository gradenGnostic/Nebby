/* libnx entry for the integrated native Moon runtime and deko3d renderer. */
#include <switch.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "audio.h"
#include "single_screen.h"

#ifdef NEBBY_MOON_PARALLEL_PICA
int moon_render_allowed_core(void) {
    uint64_t allowed=0;
    if(R_FAILED(svcGetInfo(&allowed,InfoType_CoreMask,CUR_PROCESS_HANDLE,0)))return -1;
    return (allowed&4)?2:(allowed&2)?1:(allowed&1)?0:-1;
}
#endif

typedef struct {
    uint32_t buttons, pressed;
    float circle_x, circle_y;
    uint32_t touch_down;
    uint16_t touch_x, touch_y;
} NebbyPad;

extern int nebby_switch_moon_run(const char *game, const char *profile,
                                 const char *services_library, const char *filesystem_root,
                                 uint32_t seconds);
int nebby_switch_register_services(void);
void moon_input_init(void);
void moon_input_update(void);
const PadState *moon_input_pad(void);
uint32_t pc_input_buttons(uint32_t phase);
uint32_t pc_input_vector(uint32_t kind, uint32_t phase);
float pc_input_axis(uint32_t kind, uint32_t axis);
void pc_input_trace(uint32_t event, uint32_t value);

static FILE *log_file;
static Mutex log_mutex;
static PadState pad;
#ifndef NEBBY_MOON_GPU_RESOURCE_QUARANTINE_FRAMES
#define NEBBY_MOON_GPU_RESOURCE_QUARANTINE_FRAMES 1
#endif

/* Explicit 0/1 environment values override diagnostic build defaults. */
static void moon_flag_default(const char *name, const char *fallback) {
    const char *value=getenv(name);
    if (value && (value[0]=='0' || value[0]=='1') && value[1]=='\0') return;
    setenv(name,fallback,1);
}

void nebby_switch_log(const char *text, size_t length) {
    if (!text || !length) return;
    /* Audio output now reports from a worker. Serialize the shared flush tick
       and complete lines; worker shutdown precedes fclose below. */
    mutexLock(&log_mutex);
    svcOutputDebugString(text, length);
    svcOutputDebugString("\n", 1);
    if (log_file) {
        fwrite(text, 1, length, log_file);
        fputc('\n', log_file);
#ifdef NEBBY_MOON_PERFORMANCE
        static u64 last_flush;
        const u64 now = armGetSystemTick();
        if (armTicksToNs(now - last_flush) >= 2000000000ULL) {
            fflush(log_file);
            last_flush = now;
        }
#else
        fflush(log_file);
#endif
    }
    mutexUnlock(&log_mutex);
}

void moon_log(const char *format, ...) {
    char line[1024];
    va_list args;
    va_start(args, format);
    int length = vsnprintf(line, sizeof(line) - 1, format, args);
    va_end(args);
    if (length > 0) nebby_switch_log(line, (size_t)length < sizeof(line) - 1
                                           ? (size_t)length : sizeof(line) - 2);
}

/* Generated hand overrides call these; they are the live pad snapshot. */
void nebby_switch_pad(NebbyPad *out) {
    if (!out) return;
    /* Generated GFL2 input overrides read pc_input_* rather than the HID
     * service. Refresh that snapshot during gameplay, not only after exit. */
    moon_input_update();
    const PadState *live_pad = moon_input_pad();
    u64 held = padGetButtons(live_pad);
    static const u64 keys[12] = { HidNpadButton_A, HidNpadButton_B, HidNpadButton_Minus,
        HidNpadButton_Plus, HidNpadButton_Right, HidNpadButton_Left, HidNpadButton_Up,
        HidNpadButton_Down, HidNpadButton_R, HidNpadButton_L, HidNpadButton_X, HidNpadButton_Y };
    uint32_t state = 0;
    for (unsigned i = 0; i < 12; ++i) if (held & keys[i]) state |= 1u << i;
    static uint32_t previous;
    out->buttons = state;
    out->pressed = state & ~previous;
    static unsigned input_logs;
    if (state != previous && input_logs++ < 32)
        moon_log("SWITCH_MOON_INPUT buttons=%08x pressed=%08x source=shared-pad",
                 state, out->pressed); // Logging must not consume a GFL2 frame snapshot.
    previous = state;
    HidAnalogStickState stick = padGetStickPos(live_pad, 0);
    out->circle_x = stick.x / 32768.0f;
    out->circle_y = stick.y / 32768.0f;
    HidTouchScreenState touch = {0};
    out->touch_down = 0;
    out->touch_x = out->touch_y = 0;
    hidGetTouchScreenStates(&touch, 1);
    if (touch.count) {
        out->touch_down = 1;
        out->touch_x = touch.touches[0].x;
        out->touch_y = touch.touches[0].y;
        if (nebby_single_screen_enabled()) {
            uint16_t x=0,y=0;
            out->touch_down=nebby_single_screen_touch(
                touch.touches[0].x,touch.touches[0].y,&x,&y);
            out->touch_x=x;out->touch_y=y;
        }
    }
    (void)pc_input_buttons; (void)pc_input_vector; (void)pc_input_axis;
}

/* std entropy and sysconf shims (libnx provides the real random service). */
ssize_t getrandom(void *buffer, size_t length, unsigned flags) {
    if ((flags & ~3u) || length > SSIZE_MAX) { errno = EINVAL; return -1; }
    randomGet(buffer, length);
    return (ssize_t)length;
}
long sysconf(int name) {
    switch (name) {
        case _SC_PAGESIZE: return 4096;
        default: errno = EINVAL; return -1;
    }
}

int main(void) {
    /* No consoleInit: its framebuffer window conflicts with the deko3d
     * swapchain (Ryujinx aborts dkSwapchainCreate). Logs use svcOutputDebugString. */
    fsdevMountSdmc();
    mkdir("sdmc:/switch", 0777);
    mkdir("sdmc:/switch/nebby", 0777);
    mkdir("sdmc:/switch/nebby/logs", 0777);
    log_file = fopen("sdmc:/switch/nebby/logs/moon-runtime.log", "a");
    // Explicit debug default; a one-byte SD setting allows the same executable
    // to run both halves of a manual A/B comparison without replacing it.
    int disable_outlines=0;
#ifdef NEBBY_MOON_DISABLE_OUTLINES
    disable_outlines=1;
#endif
    // Precedence: explicit environment > on-device file > build default.
    // Never overwrite a caller-provided environment value with the default.
    bool outline_env_set=false;
    const char* outline_env=getenv("MOON_DISABLE_OUTLINES");
    if(outline_env && (outline_env[0]=='0' || outline_env[0]=='1') && outline_env[1]=='\0') {
        disable_outlines=outline_env[0]=='1';
        outline_env_set=true;
    } else if(outline_env && outline_env[0]) {
        moon_log("MOON_OUTLINE_CONFIG invalid environment setting; using file/build default");
    }
    FILE* outline_setting=fopen("sdmc:/switch/nebby/MOON_DISABLE_OUTLINES", "r");
    if(outline_setting) {
        const int setting=fgetc(outline_setting);
        const int trailing=fgetc(outline_setting);
        if((setting=='0' || setting=='1') && (trailing==EOF || trailing=='\n' || trailing=='\r')) {
            if(!outline_env_set) disable_outlines=setting=='1';
        } else moon_log("MOON_OUTLINE_CONFIG invalid file setting; retaining previous");
        fclose(outline_setting);
    }
    setenv("MOON_DISABLE_OUTLINES",disable_outlines?"1":"0",1);
    moon_log("MOON_OUTLINE_CONFIG MOON_DISABLE_OUTLINES=%d scope=two-captured-stencil-edge-passes",disable_outlines);
    int disable_culling=0;
    bool culling_env_set=false;
    const char* culling_env=getenv("MOON_DISABLE_CULLING");
    if(culling_env && (culling_env[0]=='0' || culling_env[0]=='1') && culling_env[1]=='\0') {
        disable_culling=culling_env[0]=='1';
        culling_env_set=true;
    } else if(culling_env && culling_env[0]) {
        moon_log("MOON_CULLING_CONFIG invalid environment setting; using file/default");
    }
    FILE* cull_setting=fopen("sdmc:/switch/nebby/MOON_DISABLE_CULLING", "r");
    if(cull_setting) {
        const int setting=fgetc(cull_setting);
        const int trailing=fgetc(cull_setting);
        if((setting=='0' || setting=='1') && (trailing==EOF || trailing=='\n' || trailing=='\r')) {
            if(!culling_env_set) disable_culling=setting=='1';
        } else moon_log("MOON_CULLING_CONFIG invalid file setting; retaining previous");
        fclose(cull_setting);
    }
    setenv("MOON_DISABLE_CULLING",disable_culling?"1":"0",1);
    moon_log("MOON_CULLING_CONFIG MOON_DISABLE_CULLING=%d scope=diagnostic-both-faces",disable_culling);

#ifdef NEBBY_MOON_PERFORMANCE
    static char log_buffer[64 * 1024];
    if (log_file) setvbuf(log_file, log_buffer, _IOFBF, sizeof(log_buffer));
    setenv("NEBBY_MOON_PERFORMANCE", "1", 1);
#ifdef NEBBY_MOON_GPU_RESOURCE_QUARANTINE
    moon_flag_default("MOON_GPU_RESOURCE_QUARANTINE", "1");
#else
    moon_flag_default("MOON_GPU_RESOURCE_QUARANTINE", "0");
#endif
    /* Same explicit file-override mechanism as culling/outlines; never enable
       based merely on a present environment string ("0" means off). */
    FILE *quarantine_setting=fopen("sdmc:/switch/nebby/MOON_GPU_RESOURCE_QUARANTINE","rb");
    if (quarantine_setting) {
        char value[16]={0};
        if (fgets(value,sizeof(value),quarantine_setting)) {
            value[strcspn(value,"\r\n")]='\0';
            if ((value[0]=='0' || value[0]=='1') && value[1]=='\0')
                setenv("MOON_GPU_RESOURCE_QUARANTINE",value,1);
            else moon_log("MOON_QUARANTINE_CONFIG invalid file; retaining build default");
        }
        fclose(quarantine_setting);
    }
    char quarantine_frames[16];
    snprintf(quarantine_frames,sizeof(quarantine_frames),"%d",NEBBY_MOON_GPU_RESOURCE_QUARANTINE_FRAMES);
    setenv("MOON_GPU_RESOURCE_QUARANTINE_FRAMES",quarantine_frames,1);
    moon_log("MOON_QUARANTINE_CONFIG enabled=%s frames=%s readback=0 global_wait=0",
             getenv("MOON_GPU_RESOURCE_QUARANTINE"),quarantine_frames);
#ifdef NEBBY_MOON_CANONICAL_DEPTH
    moon_flag_default("MOON_CANONICAL_DEPTH","1");
#else
    moon_flag_default("MOON_CANONICAL_DEPTH","0");
#endif
    moon_log("MOON_CANONICAL_DEPTH_CONFIG enabled=%s range=18300000-18380000 compatible_views_only=1",
             getenv("MOON_CANONICAL_DEPTH"));
#ifdef NEBBY_MOON_RENDER_PROBE
    moon_flag_default("NEBBY_MOON_RENDER_PROBE", "1");
#else
    moon_flag_default("NEBBY_MOON_RENDER_PROBE", "0");
#endif
#ifdef NEBBY_MOON_RENDER_PROBE_OUTPUT
    moon_flag_default("NEBBY_MOON_RENDER_PROBE_OUTPUT", "1");
#else
    moon_flag_default("NEBBY_MOON_RENDER_PROBE_OUTPUT", "0");
#endif
#ifdef NEBBY_MOON_DEEP_TRACE
    moon_flag_default("MOON_DEEP_TRACE", "1");
    moon_log("SWITCH_MOON_DEEP_TRACE v1 every_top_draw_all_fills_all_transfers");
#else
    moon_flag_default("MOON_DEEP_TRACE", "0");
#endif
#ifdef NEBBY_MOON_DISABLE_SHADER_IDENTITY_CACHE
    moon_flag_default("NEBBY_MOON_SHADER_IDENTITY_CACHE", "0");
#else
    moon_flag_default("NEBBY_MOON_SHADER_IDENTITY_CACHE", "1");
#endif
#ifdef NEBBY_MOON_DISABLE_INDEX_RANGE_CACHE
    moon_flag_default("NEBBY_MOON_INDEX_RANGE_CACHE", "0");
#else
    moon_flag_default("NEBBY_MOON_INDEX_RANGE_CACHE", "1");
#endif
#ifdef NEBBY_MOON_RENDER_STAGES
    setenv("NEBBY_MOON_RENDER_STAGES", "1", 1);
    moon_log("SWITCH_MOON_RENDERING v4 GPU_stage_previews=scene-before-depth-effect,stencil,final CPU_image_readbacks=off");
#endif
    moon_log("SWITCH_MOON_PERFORMANCE v3 rust=release-O3-thinLTO generated=O2 cpu_gpu_timing=2s input=frame-latched-hid-history snapshots=bounded parser_history=off gpu_aliases=RGBA8-D24S8 outlines=opt-in");
    moon_log("SWITCH_MOON_GRAPHICS_FLAGS probe=%s probe_output=%s deep_trace=%s perf_log=1",
             getenv("NEBBY_MOON_RENDER_PROBE")?getenv("NEBBY_MOON_RENDER_PROBE"):"0",
             getenv("NEBBY_MOON_RENDER_PROBE_OUTPUT")?getenv("NEBBY_MOON_RENDER_PROBE_OUTPUT"):"0",
             getenv("MOON_DEEP_TRACE")?getenv("MOON_DEEP_TRACE"):"0");
    moon_log("SWITCH_MOON_CONVERSION_FLAGS shader_identity_cache=%s index_range_cache=%s",
             getenv("NEBBY_MOON_SHADER_IDENTITY_CACHE"),getenv("NEBBY_MOON_INDEX_RANGE_CACHE"));
#endif
#ifdef NEBBY_MOON_GPU_CAPTURE
    {
        char gpu_capture_dir[160];
        snprintf(gpu_capture_dir, sizeof(gpu_capture_dir),
                 "sdmc:/switch/nebby/logs/gpu-v28-%016llx",
                 (unsigned long long)armGetSystemTick());
        if (mkdir(gpu_capture_dir, 0777) == 0) {
            setenv("NEBBY_MOON_READBACK_DIR", gpu_capture_dir, 1);
            setenv("NEBBY_MOON_GPU_CAPTURE", "1", 1);
            moon_log("SWITCH_MOON_GPU_CAPTURE directory=%s max_gpu_bytes=100663296 validation=libdeko3dd timing=perturbed", gpu_capture_dir);
        } else {
            moon_log("SWITCH_MOON_GPU_CAPTURE disabled mkdir_errno=%d", errno);
        }
    }
#endif
#ifdef NEBBY_MOON_DIAGNOSTICS
    setenv("NEBBY_MOON_DIAGNOSTICS", "1", 1);
    moon_log("SWITCH_MOON_DIAGNOSTICS hardware-v1 input/save/CFG/readback bounded; applet_type=%u", (unsigned)appletGetAppletType());
    /* A fresh directory per launch preserves previous image evidence. */
    char capture_dir[160];
    snprintf(capture_dir, sizeof(capture_dir),
             "sdmc:/switch/nebby/logs/hwdiag-v1-%016llx",
             (unsigned long long)armGetSystemTick());
    if (mkdir(capture_dir, 0777) == 0) {
        setenv("NEBBY_MOON_READBACK_DIR", capture_dir, 1);
        moon_log("SWITCH_MOON_READBACK_DIR path=%s max_pairs=12", capture_dir);
    } else {
        moon_log("SWITCH_MOON_READBACK_DIR failed errno=%d; automatic captures disabled", errno);
    }
#endif
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    moon_input_init();
#ifdef NEBBY_MOON_SINGLE_SCREEN
    setenv("NEBBY_MOD_SINGLE_SCREEN","1",1);
    setenv("NEBBY_BATTLE_HUD","1",1);
    setenv("NEBBY_BATTLE_ORIGINAL_ART","1",1);
    nebby_single_screen_init();
#endif
#ifdef NEBBY_MOON_CPU_FAST
    moon_log("SWITCH_MOON_CPU_FAST version=43 interpreter_batch=deadline native_lookup_cache=4096 exact_keys=1 invalidate_on_module_place=1 wait_check_allocations=0 guest_clock_unchanged=1");
#endif
#ifdef NEBBY_MOON_MODERN_CAMERA
    setenv("NEBBY_MODERN_CAMERA_FOLLOW_PROBE","1",1);
    setenv("NEBBY_MODERN_CAMERA_COLLISION","1",1);
    setenv("NEBBY_MODERN_CAMERA_RELATIVE","1",1);
    setenv("NEBBY_MODERN_CAMERA_TRACE","0",1);
    moon_log("SWITCH_MOON_MODERN_CAMERA enabled=1 adapter=Moon-EUR-v1.0 right_stick=orbit stick_r=recenter left_stick=movement collision=retail-edge-rays ownership=free-roam-only joycons=handheld-and-paired renderer_override=0");
#endif
    nebby_switch_log("SWITCH_MOON_NRO integrated runtime entry", 37);
    if (nebby_switch_register_services() != 0) {
        nebby_switch_log("SWITCH_MOON_NRO service registry failed", 38);
            return 2;
    }
#ifdef NEBBY_MOON_AUDIO
    if (nebby_switch_audio_init()!=0)
        moon_log("SWITCH_MOON_AUDIO_UNAVAILABLE continuing graphics without host sound");
#endif
#ifdef NEBBY_MOON_PARALLEL_PICA
    moon_log("SWITCH_MOON_PARALLEL_PICA version=44 enabled=1 gpu_owner=worker ordered_batches=1 transfers=synchronous guest_timing=unchanged");
#endif
#ifdef NEBBY_MOON_SCHEDULER_FAST
    setenv("NEBBY_MOON_DETAIL","1",1);
    moon_log("SWITCH_MOON_SCHEDULER_FAST version=45 timer_min_cache=conservative_invalidation detail_profile=1 guest_timing=unchanged");
#endif
#ifdef NEBBY_MOON_LIVE_SCHEDULER
    moon_log("SWITCH_MOON_LIVE_SCHEDULER version=46 active_ids=1 single_pass_ready=1 indexed_timers=1 guest_timing=unchanged");
#endif
#ifdef NEBBY_MOON_CAPTURE_FAST
    moon_log("SWITCH_MOON_CAPTURE_FAST version=47 scoped_physical_views=1 checked_scalar=1 resolved_dispatch=1 guest_timing=unchanged");
#endif
#ifdef NEBBY_MOON_BATTLE_AUDIO_FIX
    moon_log("SWITCH_MOON_BATTLE_AUDIO_FIX version=48 stretch=off guest_timing=unchanged shader_pack=separate_candidate");
#endif
    int result = nebby_switch_moon_run(
        "sdmc:/switch/nebby/pokemon_moon/game.cxi",
        "sdmc:/switch/nebby/pokemon_moon/profile.json",
        "libctr_native_gsp.so",
        "sdmc:/switch/nebby/pokemon_moon/save",
        3600);
#ifdef NEBBY_MOON_PARALLEL_PICA
    extern void moon_triaevum_shutdown(void);
    moon_triaevum_shutdown(); /* join GPU owner before logger/resources close */
#endif
#ifdef NEBBY_MOON_AUDIO
    nebby_switch_audio_exit();
#endif
    char message[96];
    int length = snprintf(message, sizeof(message),
        "SWITCH_MOON_NRO run result=%d (0 only if guest exited)", result);
    nebby_switch_log(message, (size_t)length);
    if (log_file) fflush(log_file);
    while (appletMainLoop()) {
        padUpdate(&pad);
        moon_input_update();
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
        svcSleepThread(20000000);
    }
    if (log_file) fclose(log_file);
    return result;
}
