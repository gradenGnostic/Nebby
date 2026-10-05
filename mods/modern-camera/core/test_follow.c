#include "modern_camera.h"
#include <assert.h>
#include <math.h>
static void close_to(float a, float b) { assert(fabsf(a-b)<0.002f); }
int main(void) {
    McFollow state = {0}; McPose pose;
    McFollowConfig config = {600, 0, 0, 0, 0.1f};
    McVec3 focus = {10, 20, 30};
    assert(mc_follow_step(&state, &config, focus, 1.f/30, &pose));
    close_to(pose.position.x,10); close_to(pose.position.y,20); close_to(pose.position.z,630);
    config.yaw = 1.57079632679f; mc_follow_reset(&state);
    assert(mc_follow_step(&state,&config,focus,1.f/30,&pose));
    close_to(pose.position.x,610); close_to(pose.position.z,30);
    McFollow once = state, twice = state; McPose a,b; focus.x += 100;
    assert(mc_follow_step(&once,&config,focus,1.f/30,&a));
    assert(mc_follow_step(&twice,&config,focus,1.f/60,&b));
    assert(mc_follow_step(&twice,&config,focus,1.f/60,&b));
    close_to(a.position.x,b.position.x);
    config.distance = NAN; assert(!mc_follow_step(&state,&config,focus,1.f/30,&pose));
    return 0;
}
