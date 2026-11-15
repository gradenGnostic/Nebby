#pragma once
#include <stddef.h>
#include <stdint.h>
int nebby_switch_audio_init(void);
void nebby_switch_audio_push(const int16_t* interleaved_stereo,size_t frames);
void nebby_switch_audio_exit(void);
