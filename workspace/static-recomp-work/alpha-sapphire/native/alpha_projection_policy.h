#pragma once
#include <math.h>
typedef struct {float native,applied;int valid;} AlphaAspect;
/* Preserve retail rounding (some cameras use1.67 rather than5/3).
 * Unknown/animated aspects and bottom-screen4:3 cameras stay untouched. */
static inline int alpha_aspect_resolve(AlphaAspect *state,float current,float wanted,float *out){
    if(!state||!out||!isfinite(current)||!isfinite(wanted))return 0;
    if(fabsf(wanted-5.f/3)>1e-5f&&fabsf(wanted-16.f/9)>1e-5f)return 0;
    if(fabsf(current-5.f/3)<.005f){state->native=current;state->valid=1;}
    else if(!state->valid||fabsf(current-state->applied)>1e-5f)return 0;
    *out=fabsf(wanted-5.f/3)<1e-5f?state->native:state->native*(16.f/15);
    state->applied=*out;
    return 1;
}
