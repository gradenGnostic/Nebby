#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef void (*MoonSceneProjectionObserver)(float aspect);
void moon_scene_projection_host_aspect(float aspect);
void moon_scene_projection_observer(MoonSceneProjectionObserver observer);
int moon_scene_projection_resolve(float native_aspect,float *resolved_aspect);
#ifdef __cplusplus
}
#endif
