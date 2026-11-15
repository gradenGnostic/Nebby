#pragma once
#include <stdint.h>
#include <math.h>
/* libnx sticks use signed +/-32767; up is positive. The common camera core
 * also expects up-positive pitch velocity. Clamp malformed/outlying samples.
 * The core applies its radial 0.15 deadzone once, not once per axis here. */
static inline float moon_camera_axis(int32_t value) {
    float result=(float)value/32768.0f;
    return fmaxf(-1.0f,fminf(1.0f,result));
}
