#include "alpha_projection_policy.h"
#include <assert.h>
int main(void){
    AlphaAspect state={0};float out=-1;
    assert(alpha_aspect_resolve(&state,1.67f,16.f/9,&out));
    assert(fabsf(out-1.67f*16.f/15)<1e-6f);
    const float wide=out;
    assert(alpha_aspect_resolve(&state,wide,16.f/9,&out)&&out==wide);
    assert(alpha_aspect_resolve(&state,wide,5.f/3,&out)&&fabsf(out-1.67f)<1e-6f);
    assert(!alpha_aspect_resolve(&state,4.f/3,16.f/9,&out));
    assert(!alpha_aspect_resolve(&state,NAN,16.f/9,&out));
    assert(!alpha_aspect_resolve(&state,1.67f,INFINITY,&out));
    AlphaAspect unknown={0};
    assert(!alpha_aspect_resolve(&unknown,16.f/9,16.f/9,&out));
    assert(!alpha_aspect_resolve(0,1.67f,16.f/9,&out));
    assert(!alpha_aspect_resolve(&state,1.67f,16.f/9,0));
}
