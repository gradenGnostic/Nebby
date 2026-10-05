#ifndef NEBBY_MODERN_CAMERA_H
#define NEBBY_MODERN_CAMERA_H

typedef struct { float x, y, z; } McVec3;
typedef struct { McVec3 position, target, up; float fov_y; } McPose;
typedef struct {
    float distance, height, pitch, yaw, smoothing_seconds;
} McFollowConfig;
typedef struct { McPose pose; int initialized; } McFollow;

/* World axes: +Y up; yaw0 places the camera on target's +Z side.
 * Adapter supplies the game's authoritative focus point, in game units.
 * This core never accesses game memory or renderer objects. */
int mc_follow_step(McFollow *state, const McFollowConfig *config,
                   McVec3 focus, float seconds, McPose *output);
void mc_follow_reset(McFollow *state);
#endif
