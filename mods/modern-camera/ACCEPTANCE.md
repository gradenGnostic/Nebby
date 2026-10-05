# Moon EUR v1.0 acceptance

Verified against current native executable and local source, 2026-10-06.
Single Screen off throughout; one Moon process at a time. No saves written.

| Requirement | Evidence |
| --- | --- |
| Semantic game camera, not renderer override | FieldRo ControllerTypeArea final BaseCamera look-at hook; `/tmp/moon-camera-recovery-final.log` reports owner/controller and renderer_override=0 |
| Generic core / isolated Moon bindings | `core/modern_camera.h`, `adapters/moon/camera_probe.c`, README adapter contract |
| Controller yaw, pitch, moving while orbiting | `/tmp/moon-camera-controller-{yaw,pitch,walk}.png`, real gilrs virtual-controller test |
| R3 recenter | `/tmp/moon-camera-r3-confirmed.png`, `/tmp/moon-camera-recenter-run.log` heading/yaw |
| Relative mouse yaw/pitch and walking | `/tmp/moon-camera-mouse-{orbit,walk}.png`; SDL relative mode, focus-aware capture, no deadzone/drag |
| Camera-relative keyboard movement | `/tmp/moon-camera-fov50.log` identifies FieldRo+35DEC translator; WASD walking screenshots |
| Follow distance, height, FOV | `/tmp/moon-camera-fov50.log`: distance360, height60, FOV50 degrees; actual camera+AC write |
| Smoothing / input timing / invert Y | Strict C core tests, including equivalent 30/60 Hz controller integration and mouse delta inversion |
| Collision | Retail ground/wall ray queries; `/tmp/moon-camera-recovery-final2.png`, `recovery-walking.png`; checked neighboring-orbit recovery |
| Scripted ownership and return | `/tmp/moon-camera-dialogue-text.png`, `dialogue-choice.png`; recovery-final.log transitions events0→2→0 |
| Menu ownership and return | `/tmp/moon-camera-final-owned-menu.png`, collision-final.log events0→1→0 |
| Unsafe camera fail-safe | Current active-unit/controller/player identity, event/action and animation guards; unknown states do not receive writes |
| Settings UI and persistence | `/tmp/camera-settings-controls.png`; real UI distance350/recenterT persisted; core/desktop 14/11 tests |
| Normal Nebby launch / settings applied | `/tmp/moon-camera-nebby-enabled.png`, isolated profile launch plan and runtime log |
| Disabled original behavior | `/tmp/moon-camera-nebby-disabled.png`, `nebby-off-walk.png`; IJKL restored, no camera capture/polling |
| No Zakuro introduced | Uses existing native process/platform interfaces, unchanged AOT archive; adapter does not call Zakuro or GPU APIs |

Deeper battle/story testing is intentionally left to the user, as requested.
Battle/cutscene safety is guarded by semantic ownership rather than a list of
maps. Cutaway interiors have missing geometry from some viewing angles; this
mod does not fabricate that geometry or change renderer fidelity. Fully
enclosed collision can still require a close view. These limitations do not
disable tested free-roam controls, settings, or scripted camera takeover.
