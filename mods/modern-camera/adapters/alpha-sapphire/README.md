# Alpha Sapphire camera adapter

Target: EUR Rev2, code SHA256
`b7f9ce60361f3709ed0ce879658afe10a712f7db060640fa72bba826301b7c16`.

Own MIT implementation; shared orbit/smoothing core is Nebby's Moon core.
Sango Plugin c0680987db9c3ba79f865c86719e8120eb7780ee was a reference for
class relationships only, not copied implementation:
https://github.com/David-Darras/sango-plugin . Its v1.4 addresses differ.
All game-facing addresses below were checked against the owner's local game.

- `00377984`: StereoCamera update; checked reciprocal Renderer/GameManager/
  MapManager ownership discovers the live field renderer without a fixed heap address.
- `DllField + 000D8E0C`: virtual camera-data getter; retain its actual return,
  not an assumed struct cast. Native test resolved owner161f1d38.
- `00195DD0`, called from315e68: view inverse boundary. Generated AOT routes
  this entry through bothf_0037797C/f_00377984; wrap both dispatch owners.
- Native view matrix at camera data+148, inverse+178. Replace the view BEFORE
  the game's own inverse computation, so both remain consistent.
- `001483A4`: actual61-instruction LookAt leaf. Execute with isolated CPU/VFP
  state and checked/restored scratch; no retail input vectors persist altered.

Player selection: model idFF, used flag, valid normalized facing and matching
world/draw positions. Typed manager links are checked each call. Free-field gate
requires active DllField process, running main handle without a child, no running
or pending game event and no requested map change. Stopped events may retain
their object pointer. Unknown state fails closed to the original camera.

Evidence: `alpha-modern3-{before-mouse,after-mouse,menu}.png` and
`/tmp/nebby-alpha-modern3.log` on the development machine. Real mouse60,12
changed yaw0 to-0.15 and visibly rotated the truck view. No battle/story testing.
