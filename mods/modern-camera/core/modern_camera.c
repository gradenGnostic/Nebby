#include "modern_camera.h"
#include <math.h>

void mc_follow_reset(McFollow *state) { state->initialized = 0; }
void mc_orbit_input(McFollowConfig *c, float x, float y,
                    float mx, float my, float seconds,
                    float stick_speed, float mouse_speed, float deadzone,
                    int invert_y) {
    if (!c || !isfinite(x) || !isfinite(y) || !isfinite(mx) || !isfinite(my) ||
        !isfinite(seconds) || seconds < 0 || seconds > 1 ||
        !isfinite(stick_speed) || !isfinite(mouse_speed) ||
        !isfinite(deadzone) || deadzone < 0 || deadzone >= 1) return;
    float magnitude = hypotf(x,y);
    if (magnitude <= deadzone) { x = 0; y = 0; }
    else {
        float scale = (fminf(magnitude,1)-deadzone)/((1-deadzone)*magnitude);
        x *= scale; y *= scale;
    }
    c->yaw = remainderf(c->yaw + x * stick_speed * seconds + mx * mouse_speed,
                        6.28318530718f);
    float delta = y * stick_speed * seconds - my * mouse_speed;
    c->pitch = fmaxf(-1.2f,fminf(1.3f,c->pitch + (invert_y ? -delta : delta)));
}
int mc_follow_step(McFollow *state, const McFollowConfig *c,
                   McVec3 focus, float seconds, McPose *output) {
    if (!state || !c || !output || !isfinite(seconds) || seconds < 0 ||
        !isfinite(c->distance) || c->distance <= 0 || !isfinite(c->height) ||
        !isfinite(c->pitch) || !isfinite(c->yaw) ||
        !isfinite(c->smoothing_seconds) || c->smoothing_seconds < 0 ||
        !isfinite(focus.x) || !isfinite(focus.y) || !isfinite(focus.z)) return 0;
    McPose desired = {0};
    desired.target = focus;
    desired.target.y += c->height;
    desired.up.y = 1;
    float pitch = fmaxf(-1.4f, fminf(1.4f, c->pitch));
    float horizontal = c->distance * cosf(pitch);
    desired.position = (McVec3){desired.target.x + horizontal * sinf(c->yaw),
        desired.target.y + c->distance * sinf(pitch),
        desired.target.z + horizontal * cosf(c->yaw)};
    if (state->initialized && c->smoothing_seconds > 0) {
        float weight = -expm1f(-seconds / c->smoothing_seconds);
#define SMOOTH(field) desired.field = state->pose.field + weight * (desired.field - state->pose.field)
        SMOOTH(position.x); SMOOTH(position.y); SMOOTH(position.z);
        SMOOTH(target.x); SMOOTH(target.y); SMOOTH(target.z);
#undef SMOOTH
    }
    state->pose = desired;
    state->initialized = 1;
    *output = desired;
    return 1;
}
