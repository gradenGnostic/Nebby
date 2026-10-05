# Semantic camera discovery

Probe wraps retail AOT entry points, not renderer matrices. Names come from
local symbol tables; source comparison uses local USUM reference, not a claim
of binary equivalence. Generated code and retail assets remain outside mod.

0040D03C BaseCamera::SetPosition(Vector3 const&): verified guest writes at
this+0x70/74/78. Runtime interception confirmed menu camera owner14f154b0 and
callers00308dec/002fc374. Field camera ownership remains unverified.

0040D2F8 BaseCamera::SetupCameraLookAt(position,target,up): entry registers
r0=this,r1=position,r2=target,r3=up. Probe ignores resumed continuation entries.
FieldRo m040_base provides module-relative caller attribution once loaded.

No game state mutation; trace disabled unless NEBBY_MODERN_CAMERA_TRACE=1.

Field test /tmp/moon-camera-run4.log: rebuilt current native CTR source into
/tmp/moon-camera-ctr-build (both existing service binaries lacked working
birthday CFG block support). Save loaded Mount Lanakila Pokémon Center, walked
right briefly, quit normally. Screenshot /tmp/moon-camera-field.png.

FieldRo base006ac000; authoritative BaseCamera149f515c. LookAt callsites:
- module+3716c (LR+37170), enclosing m040_f_00036F18: follow subcontroller.
- module+33af8 (LR+33afc), enclosing m040_f_000338B0: area controller final pose.
Both ran300times and tracked movement. Position2248.525,231.006,3251.408,
target2248.525,136.238,2653.066; after right movement x2288.165.
Distance about606units; observed vertical separation94.768, z598.342.
Generated code106.c confirms area controller r4=this,r5=BaseCamera;
subcontroller pointer at this+44, target pointer at this+F4, target virtual
GetCameraTargetPosition slot30. Springs update at this+94 and this+B8.
Matches source semantic sequence; not renderer interception.

## Camera-relative input (Moon EUR v1.0)
- UiDeviceTranslator::CameraAngleCheckUpdate = FieldRo+35DEC.
- Entry reads mode byte at +4; DIRECT=1 returns true without stick-log updates.
- Manager pointer +1C verified against active CameraManager in live trace.
- Optional safe-field override returns true, refreshing retail camera-relative
  angle each tick rather than locking heading while movement stays held.
- Runtime evidence: /tmp/moon-camera-collision-trace.log and
  /tmp/moon-camera-wasd-relative.png. WASD walking while mouse orbiting worked.
- Probe launcher enables follow by default; C/V replace conflicting X/Y
  keyboard actions while WASD drives Circle Pad. Mod-off launcher unchanged.
- Generic collision response has unit coverage; NOT yet game-connected.
- Actual collision method found: FieldRo+6FC94 raycasts static mesh actors
  and writes nearest intersection to r3 output. Live GetIntersection caller
  FieldRo+6FD48 confirms source sequence; callback and scene owner tracing next.
