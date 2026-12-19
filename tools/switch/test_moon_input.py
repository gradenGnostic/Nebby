#!/usr/bin/env python3
"""Compile the real Switch input bridge against a minimal host libnx stub."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]


class InputTests(unittest.TestCase):
    def test_live_snapshot_and_phases(self):
        with tempfile.TemporaryDirectory() as folder:
            folder = Path(folder)
            (folder / "switch.h").write_text(r'''
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
typedef uint64_t u64;
typedef uint32_t u32;
typedef struct { int x,y; } HidAnalogStickState;
typedef struct { u64 held,previous; } PadState;
typedef unsigned HidNpadIdType;
typedef struct { u64 sampling_number,buttons; } HidNpadCommonState;
enum { HidNpadIdType_No1=0,HidNpadIdType_Handheld=32,
HidNpadStyleTag_NpadFullKey=1,HidNpadStyleTag_NpadHandheld=2,HidNpadStyleTag_NpadJoyDual=4,
HidNpadStyleTag_NpadJoyLeft=8,HidNpadStyleTag_NpadJoyRight=16 };
extern HidNpadCommonState mock_history[16];
extern size_t mock_history_count;
extern u32 mock_style;
static inline u32 hidGetNpadStyleSet(HidNpadIdType id) { (void)id;return mock_style; }
static inline size_t mock_states(HidNpadIdType id,HidNpadCommonState *out,size_t n) {
    (void)id; if(n>mock_history_count)n=mock_history_count;
    memcpy(out,mock_history,n*sizeof(*out));return n;
}
#define hidGetNpadStatesFullKey mock_states
#define hidGetNpadStatesHandheld mock_states
#define hidGetNpadStatesJoyDual mock_states
#define hidGetNpadStatesJoyLeft mock_states
#define hidGetNpadStatesJoyRight mock_states
enum { HidNpadButton_A=1, HidNpadButton_B=2, HidNpadButton_X=4,
HidNpadButton_Y=8, HidNpadButton_Minus=16, HidNpadButton_Plus=32,
HidNpadButton_Right=64, HidNpadButton_Left=128, HidNpadButton_Up=256,
HidNpadButton_Down=512, HidNpadButton_R=1024, HidNpadButton_L=2048,
HidNpadStyleSet_NpadStandard=1 };
enum { HidNpadButton_StickR=4096, HidNpadButton_ZL=8192, HidNpadButton_ZR=16384 };
extern HidAnalogStickState mock_left,mock_right;
static inline uint64_t armGetSystemTick(void) {return 2000000000ULL;}
static inline uint64_t armTicksToNs(uint64_t ticks) {return ticks;}
extern u64 mock_held;
extern unsigned updates;
static inline void padConfigureInput(unsigned n,unsigned s) { (void)n;(void)s; }
static inline void padInitializeDefault(PadState *p) { p->held=p->previous=0; }
static inline void padUpdate(PadState *p) { ++updates;p->previous=p->held;p->held=mock_held; }
static inline u64 padGetButtons(const PadState *p) { return p->held; }
static inline u64 padGetButtonsDown(const PadState *p) { return p->held & ~p->previous; }
static inline u32 padGetStyleSet(const PadState *p) { (void)p;return 1; }
static inline u32 padGetAttributes(const PadState *p) { (void)p;return 1; }
static inline bool padIsConnected(const PadState *p) { (void)p;return true; }
static inline bool padIsHandheld(const PadState *p) { (void)p;return mock_style==HidNpadStyleTag_NpadHandheld; }
static inline HidAnalogStickState padGetStickPos(const PadState *p,unsigned i) {
    (void)p; return i?mock_right:mock_left;
}
''')
            (folder / "test.c").write_text(r'''
#include <assert.h>
#include <stdarg.h>
#include "switch.h"
u64 mock_held;
u32 mock_style=HidNpadStyleTag_NpadHandheld;
HidAnalogStickState mock_left,mock_right;
static float camera_x,camera_y;
static unsigned camera_recenter,history_recenter;
static double camera_seconds;
static unsigned screen_panel,screen_dual;
void nebby_single_screen_command(uint32_t command){if(command==10)++screen_panel;if(command==9)++screen_dual;}
void modern_camera_host_stick(float x,float y,uint32_t r,double s){camera_x=x;camera_y=y;camera_recenter=r;camera_seconds=s;}
void modern_camera_host_recenter(uint32_t r){if(r)++history_recenter;}
unsigned updates;
HidNpadCommonState mock_history[16];
size_t mock_history_count;
unsigned logs;
void moon_log(const char *f,...) { (void)f; ++logs; }
void moon_input_init(void);
void moon_input_update(void);
void moon_input_frame_end(void);
const PadState *moon_input_pad(void);
uint32_t pc_input_buttons(uint32_t);
float pc_input_axis(uint32_t,uint32_t);
void pc_input_trace(uint32_t,uint32_t);
int main(void) {
    moon_input_init();
    mock_held=HidNpadButton_A|HidNpadButton_Plus;
    moon_input_update();
    assert(updates==1 && pc_input_buttons(0)==9 && pc_input_buttons(1)==9);
    assert(padGetButtons(moon_input_pad())==mock_held && updates==1);
    moon_input_frame_end(); moon_input_update();
    assert(pc_input_buttons(0)==9 && pc_input_buttons(1)==0);
    mock_held=0; moon_input_frame_end(); moon_input_update();
    assert(pc_input_buttons(0)==0 && pc_input_buttons(2)==9);
    mock_held=HidNpadButton_X|HidNpadButton_Y; moon_input_frame_end(); moon_input_update();
    assert(pc_input_buttons(0)==0xc00);
    assert(pc_input_buttons(99)==0);
    // A short tap survives multiple virtual samples until the game queries it.
    moon_input_frame_end(); mock_held=0;moon_input_update();
    (void)pc_input_buttons(0); moon_input_frame_end();
    mock_held=HidNpadButton_A;moon_input_update();
    mock_held=0;moon_input_update();moon_input_update();
    assert(pc_input_buttons(0)==0 && pc_input_buttons(1)==1 && pc_input_buttons(2)==1);
    assert(pc_input_buttons(1)==1); // Multiple consumers see the same edge.
    moon_input_update();assert(pc_input_buttons(1)==1); // Frozen inside this render frame.
    moon_input_frame_end();assert(pc_input_buttons(1)==0); // Not replayed next frame.
#ifdef __SWITCH__
    // A complete physical tap between padUpdate calls is recovered from HID history.
    mock_history_count=1; mock_history[0]=(HidNpadCommonState){1,0}; moon_input_update();
    mock_history_count=3;
    mock_history[0]=(HidNpadCommonState){3,0};
    mock_history[1]=(HidNpadCommonState){2,HidNpadButton_A};
    mock_history[2]=(HidNpadCommonState){1,0};
    moon_input_update();moon_input_frame_end();
    assert(pc_input_buttons(0)==0 && pc_input_buttons(1)==1 && pc_input_buttons(2)==1);
    moon_input_update();moon_input_frame_end();assert(pc_input_buttons(1)==0);
    // History sees a new HID tick before padUpdate's held state catches up.
    mock_history[0]=(HidNpadCommonState){4,HidNpadButton_A};
    mock_history[1]=(HidNpadCommonState){3,0};
    mock_history[2]=(HidNpadCommonState){2,HidNpadButton_A};
    moon_input_update();moon_input_frame_end();assert(pc_input_buttons(1)==1);
    mock_held=HidNpadButton_A;moon_input_update();moon_input_frame_end();
    assert(pc_input_buttons(0)==1 && pc_input_buttons(1)==0); // No duplicate press.
    mock_held=0;
#endif
#ifdef NEBBY_MOON_MODERN_CAMERA
    // Real input.c uses the right stick in handheld and detached-pair modes;
    // camera axes neither replace nor consume left-stick movement/buttons.
    for(unsigned style=0;style<2;++style) {
        mock_style=style?HidNpadStyleTag_NpadJoyDual:HidNpadStyleTag_NpadHandheld;
        mock_history_count=1;mock_history[0]=(HidNpadCommonState){100,0};
        mock_left=(HidAnalogStickState){-16384,8192};
        mock_right=(HidAnalogStickState){32767,-32768};
        mock_held=HidNpadButton_StickR|HidNpadButton_A;
        moon_input_frame_end();moon_input_update();
        assert(camera_x<-.999f && camera_y==1 && camera_recenter==1 && camera_seconds==2);
        assert(pc_input_axis(1,0)==-.5f && pc_input_axis(1,1)==.25f && pc_input_buttons(0)==1);
        mock_right=(HidAnalogStickState){-32768,32767};moon_input_update();
        assert(camera_x==1 && camera_y<-.999f); // left/up, opposite corrected directions
        unsigned prev=history_recenter;
        mock_held=0;mock_right=(HidAnalogStickState){0,0};
        mock_history_count=3;mock_history[0]=(HidNpadCommonState){102,0};
        mock_history[1]=(HidNpadCommonState){101,HidNpadButton_StickR};
        mock_history[2]=(HidNpadCommonState){100,0};
        moon_input_update();assert(history_recenter==prev+1 && !camera_recenter);
        assert(camera_x==0 && camera_y==0);
    }
#endif
#ifdef NEBBY_MOON_SINGLE_SCREEN
    mock_held=0;mock_history_count=1;mock_history[0]=(HidNpadCommonState){200,0};
    moon_input_update();
    mock_history_count=3;mock_history[0]=(HidNpadCommonState){202,0};
    mock_history[1]=(HidNpadCommonState){201,HidNpadButton_ZL};
    mock_history[2]=(HidNpadCommonState){200,0};
    moon_input_update();assert(screen_panel==1&&screen_dual==0);
    moon_input_update();assert(screen_panel==1); // history never replays toggle
    mock_history[0]=(HidNpadCommonState){203,HidNpadButton_ZR};moon_input_update();
    assert(screen_dual==1&&screen_panel==1);
    moon_input_frame_end();assert(pc_input_buttons(0)==0); // no invented guest action
#endif
    unsigned before=logs;
    pc_input_trace(0,123);
#ifdef NEBBY_MOON_PERFORMANCE
    assert(logs==before);
#else
    assert(logs==before+1);
#endif
    return 0;
}
''')
            binary = folder / "input-test"
            for flags in [[], ["-DNEBBY_MOON_PERFORMANCE=1"],
                          ["-DNEBBY_MOON_PERFORMANCE=1", "-D__SWITCH__=1"],
                          ["-DNEBBY_MOON_PERFORMANCE=1", "-D__SWITCH__=1", "-DNEBBY_MOON_MODERN_CAMERA=1"],
                          ["-DNEBBY_MOON_PERFORMANCE=1", "-D__SWITCH__=1", "-DNEBBY_MOON_MODERN_CAMERA=1", "-DNEBBY_MOON_SINGLE_SCREEN=1"]]:
                with self.subTest(flags=flags):
                    subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", *flags,
                                    "-I" + str(folder), str(ROOT / "platform/switch/moon/input.c"),
                                    str(folder / "test.c"), "-lm", "-o", str(binary)], check=True)
                    subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    unittest.main()
