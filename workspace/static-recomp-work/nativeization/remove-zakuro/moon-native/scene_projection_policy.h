#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef void (*MoonSceneProjectionObserver)(float aspect);
void moon_scene_projection_host_aspect(float aspect);
void moon_scene_projection_observer(MoonSceneProjectionObserver observer);
int moon_scene_projection_resolve(float native_aspect,float *resolved_aspect);
/* Scene policy is observed per host/guest frame. HUD uses its own unchanged
 * native canvas fitted into that scene, not the perspective frustum. */
int moon_hud_projection_resolve(unsigned display,float projection[16]);
void moon_fit_battle_canvas(float projection[16]);
#ifdef __cplusplus
}
#endif
