# Moon culling diagnostic

The remaining black regions after the outline fix are not explained by global
ambient/lighting or missing draw submission. A global cull inversion made the
scene worse: it removed front faces, the intro and Nurse Joy's face while
revealing only fragments at the top right. That rules out a single global
winding flip; it does not rule out a subset of background geometry being culled
under the default per-draw cull modes.

`MOON_DISABLE_CULLING=1` is a **diagnostic**, not a fix. It forces
`DkFace_None` for PICA draws, rendering both faces so we can see whether the
missing walls/ceiling appear without losing the counter. It is read once at
startup from the environment or `sdmc:/switch/nebby/MOON_DISABLE_CULLING`
(`0`/`1`); environment > file > default off. It does not skip draws, alter
geometry, lighting, depth, textures, alpha or guest timing. Rendering both
faces can cause z-fighting and makes closed meshes look inside-out; that is
expected for this diagnostic.

Deployment sets the file to `1` only for the culling experiment. If both the
walls and the counter appear, the cause is culling/winding of a subset of draws
and the next fix must correct the per-draw cull mode rather than globally
inverting. If the top half remains black, culling is not the cause and the next
step is missing/black geometry, clipping or another overlay.

Revert by setting the file to `0` or deleting it. No save, system, shader-pack
or firmware file is modified.
