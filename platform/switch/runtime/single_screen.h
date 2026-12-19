#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int nebby_single_screen_enabled(void);
void nebby_single_screen_init(void);
void nebby_single_screen_context(uint32_t context);
void nebby_single_screen_battle_module(uint32_t base,uint32_t size);
void nebby_single_screen_command(uint32_t command);
uint32_t nebby_single_screen_mode(void); /* 0 dual debug, 1 scene, 2 modal */
uint32_t nebby_single_screen_native_battle(void);
void nebby_single_screen_snapshot_present(int active);
int nebby_single_screen_snapshot_presenting(void);
int nebby_single_screen_touch(float x,float y,uint16_t* native_x,uint16_t* native_y);
#ifdef __cplusplus
}
#endif
