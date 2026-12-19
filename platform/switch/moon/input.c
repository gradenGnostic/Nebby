/* pc_input_* uses 3DS HID bits: A B Select Start Right Left Up Down R L X Y.
 * GFL2 conversion remains in the existing generated hand/native_input.c. */
#include <switch.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#ifdef NEBBY_MOON_MODERN_CAMERA
#include "camera_input.h"
extern void modern_camera_host_stick(float,float,uint32_t,double);
extern void modern_camera_host_recenter(uint32_t);
#endif
#ifdef NEBBY_MOON_SINGLE_SCREEN
extern void nebby_single_screen_command(uint32_t);
#endif

extern void moon_log(const char *, ...);
static PadState pad;
static uint32_t buttons[4], vectors[2][4];
static uint16_t ages[3][12];
static float axes[2][2];
static uint32_t pending_buttons[4], pending_vectors[2][4];
static uint32_t frame_buttons[4], frame_vectors[2][4];
static float frame_axes[2][2];
static bool frame_valid;
static uint64_t frame_number;

// A presentation closes one input frame. Never consume a press in an individual
// getter: multiple GFL2 objects/masks must observe the same snapshot.
void moon_input_frame_end(void) { frame_valid = false; ++frame_number; }
static void input_frame(void) {
    if (frame_valid) return;
    memcpy(frame_buttons, pending_buttons, sizeof(frame_buttons));
    memcpy(frame_vectors, pending_vectors, sizeof(frame_vectors));
    memcpy(frame_axes, axes, sizeof(frame_axes));
    for (unsigned phase=1; phase<4; ++phase) {
        pending_buttons[phase]=0;
        for (unsigned kind=0; kind<2; ++kind) pending_vectors[kind][phase]=0;
    }
    frame_valid = true;
    static unsigned edge_logs;
    if ((frame_buttons[1] || frame_buttons[2]) && edge_logs++<64)
        moon_log("SWITCH_MOON_INPUT_FRAME frame=%llu held=%08x pressed=%08x released=%08x",
            (unsigned long long)frame_number,frame_buttons[0],frame_buttons[1],frame_buttons[2]);
}
static void accumulate(uint32_t *pending, const uint32_t *sample) {
    pending[0]=sample[0];
    for (unsigned phase=1; phase<4; ++phase) pending[phase] |= sample[phase];
}

#ifdef __SWITCH__
// libnx padUpdate only exposes the newest state. Recover short taps that took
// place during synchronous graphics work from the HID ring (at most 16 states).
static bool history_edges(u64 *pressed, u64 *released) {
    static u64 sequence[2], previous[2];
    static u32 styles[2];
    static unsigned overruns;
    const bool handheld=padIsHandheld(&pad);
    const unsigned slot=handheld ? 1 : 0;
    const HidNpadIdType id=handheld ? HidNpadIdType_Handheld : HidNpadIdType_No1;
    const u32 style=hidGetNpadStyleSet(id);
    HidNpadCommonState states[16];
    size_t count=0;
    if (style & HidNpadStyleTag_NpadHandheld) count=hidGetNpadStatesHandheld(id,states,16);
    else if (style & HidNpadStyleTag_NpadFullKey) count=hidGetNpadStatesFullKey(id,states,16);
    else if (style & HidNpadStyleTag_NpadJoyDual) count=hidGetNpadStatesJoyDual(id,states,16);
    else if (style & HidNpadStyleTag_NpadJoyLeft) count=hidGetNpadStatesJoyLeft(id,states,16);
    else if (style & HidNpadStyleTag_NpadJoyRight) count=hidGetNpadStatesJoyRight(id,states,16);
    if (!count) { sequence[slot]=0; return false; }
    if (!sequence[slot] || styles[slot]!=style || states[0].sampling_number<sequence[slot]) {
        sequence[slot]=states[0].sampling_number; previous[slot]=states[0].buttons;
        styles[slot]=style; return false; // Do not replay pre-launch/reconnect history.
    }
    if (states[count-1].sampling_number > sequence[slot]+1 && overruns++<8)
        moon_log("MOON_INPUT_HISTORY overrun previous=%llu oldest=%llu newest=%llu",
            (unsigned long long)sequence[slot], (unsigned long long)states[count-1].sampling_number,
            (unsigned long long)states[0].sampling_number);
    for (size_t i=count; i-- > 0;) {
        if (states[i].sampling_number<=sequence[slot]) continue;
        *pressed |= states[i].buttons & ~previous[slot];
        *released |= previous[slot] & ~states[i].buttons;
        previous[slot]=states[i].buttons; sequence[slot]=states[i].sampling_number;
    }
    return true;
}
#endif

void moon_input_init(void) {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
}
/* Both the CTR HID service and generated overrides use this one sample. */
const PadState *moon_input_pad(void) { return &pad; }
static void phases(uint32_t state, uint32_t *out, uint16_t *age, unsigned bits) {
    uint32_t previous = out[0];
    out[0] = state; out[1] = state & ~previous; out[2] = previous & ~state; out[3] = out[1];
    for (unsigned bit = 0; bit < bits; ++bit) {
        if (!(state & (1u << bit))) age[bit] = 0;
        else {
            if (age[bit] < UINT16_MAX) ++age[bit];
            if (age[bit] > 20 && (age[bit] - 21) % 5 == 0) out[3] |= 1u << bit;
        }
    }
}
void moon_input_update(void) {
    static const u64 keys[12] = { HidNpadButton_A, HidNpadButton_B, HidNpadButton_Minus,
        HidNpadButton_Plus, HidNpadButton_Right, HidNpadButton_Left, HidNpadButton_Up,
        HidNpadButton_Down, HidNpadButton_R, HidNpadButton_L, HidNpadButton_X, HidNpadButton_Y };
    padUpdate(&pad);
    u64 held = padGetButtons(&pad);
    static unsigned samples, logs;
    static u64 last_held;
    static u32 last_style, last_attributes;
    const u32 style = padGetStyleSet(&pad), attributes = padGetAttributes(&pad);
    ++samples;
    if (getenv("NEBBY_MOON_DIAGNOSTICS") && logs < 96 &&
        (samples == 1 || held != last_held || style != last_style ||
         attributes != last_attributes || samples % 300 == 0)) {
        moon_log("SWITCH_MOON_RAW_INPUT sample=%u connected=%u handheld=%u style=%08x attributes=%08x held=%016llx stick=%d,%d",
            samples, (unsigned)padIsConnected(&pad), (unsigned)padIsHandheld(&pad),
            style, attributes, (unsigned long long)held,
            padGetStickPos(&pad, 0).x, padGetStickPos(&pad, 0).y);
        ++logs;
    }
    last_held = held; last_style = style; last_attributes = attributes;
    uint32_t state = 0;
    for (unsigned i = 0; i < 12; ++i) if (held & keys[i]) state |= 1u << i;
    phases(state, buttons, ages[0], 12);
    u64 historical_pressed=0, historical_released=0;
#ifdef NEBBY_MOON_SINGLE_SCREEN
    u64 presentation_pressed=padGetButtonsDown(&pad);
#endif
#ifdef __SWITCH__
    if (history_edges(&historical_pressed, &historical_released)) {
#ifdef NEBBY_MOON_SINGLE_SCREEN
        presentation_pressed=historical_pressed;
#endif
        // History and padUpdate can straddle a HID tick. Use one authority for
        // edges, never OR two independently timed transitions across frames.
        buttons[3] &= ~buttons[1]; // Preserve true auto-repeat, not sample edges.
        buttons[1]=0; buttons[2]=0;
    }
#endif
    for (unsigned i=0; i<12; ++i) {
        if (historical_pressed & keys[i]) buttons[1] |= 1u << i;
        if (historical_released & keys[i]) buttons[2] |= 1u << i;
    }
    buttons[3] |= buttons[1];
#ifdef NEBBY_MOON_SINGLE_SCREEN
    /* ZL/ZR have no guest 3DS action binding. Do not consume R3 camera input. */
    if(presentation_pressed & HidNpadButton_ZL)nebby_single_screen_command(10);
    if(presentation_pressed & HidNpadButton_ZR)nebby_single_screen_command(9);
#endif
#ifdef NEBBY_MOON_MODERN_CAMERA
    /* Same real PadState as CTR input: handheld Joy-Cons, paired detached
       Joy-Cons and Pro controller. No synthetic input or guest C-stick alias.
       Read a fresh sample even while gameplay getters use a latched frame. */
    HidAnalogStickState camera_stick=padGetStickPos(&pad,1);
    uint32_t recenter=(held & HidNpadButton_StickR)!=0;
    /* Physical v40 test confirmed the retail orbit convention reverses both
       axes. Correct only camera input, never movement or touch coordinates. */
    modern_camera_host_stick(-moon_camera_axis(camera_stick.x),
        -moon_camera_axis(camera_stick.y),recenter,
        (double)armTicksToNs(armGetSystemTick())/1000000000.0);
    /* Preserve a short R3 press recovered from the HID history ring. */
    if(historical_pressed & HidNpadButton_StickR) {
        modern_camera_host_recenter(1);modern_camera_host_recenter(0);
    }
#endif
    accumulate(pending_buttons, buttons);
    axes[0][0] = !!(state & (1u << 4)) - !!(state & (1u << 5));
    axes[0][1] = !!(state & (1u << 6)) - !!(state & (1u << 7));
    HidAnalogStickState stick = padGetStickPos(&pad, 0);
    axes[1][0] = stick.x / 32768.0f; axes[1][1] = stick.y / 32768.0f;
    for (unsigned kind = 0; kind < 2; ++kind) {
        uint32_t direction = (axes[kind][0] < -0.5f ? 1u : 0u) |
            (axes[kind][0] > 0.5f ? 2u : 0u) | (axes[kind][1] > 0.5f ? 4u : 0u) |
            (axes[kind][1] < -0.5f ? 8u : 0u);
        phases(direction, vectors[kind], ages[kind+1], 4);
        accumulate(pending_vectors[kind], vectors[kind]);
    }
}
bool moon_input_exit(void) { return (padGetButtonsDown(&pad) & HidNpadButton_Plus) != 0; }
uint32_t pc_input_buttons(uint32_t phase) { input_frame(); return phase < 4 ? frame_buttons[phase] : 0; }
uint32_t pc_input_vector(uint32_t kind, uint32_t phase) { input_frame(); return kind < 2 && phase < 4 ? frame_vectors[kind][phase] : 0; }
float pc_input_axis(uint32_t kind, uint32_t axis) { input_frame(); return kind < 2 && axis < 2 ? frame_axes[kind][axis] : 0; }
void pc_input_trace(uint32_t event, uint32_t value) {
#ifdef NEBBY_MOON_PERFORMANCE
    (void)event; (void)value; // Hot generated-input callback, not a button event.
#else
    moon_log("MOON_INPUT event=%u value=%08x\n", (unsigned)event, (unsigned)value);
#endif
}
