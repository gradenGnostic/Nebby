#pragma once
#include <stdint.h>
#include <math.h>
/* libnx sticks use signed +/-32767; up is positive. Normalize here; the Switch
 * caller corrects the physically verified retail orbit direction on both axes.
 * Clamp malformed/outlying samples.
 * The core applies its radial 0.15 deadzone once, not once per axis here. */
static inline float moon_camera_axis(int32_t value) {
    float result=(float)value/32768.0f;
    return fmaxf(-1.0f,fminf(1.0f,result));
}
