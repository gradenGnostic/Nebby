# Moon ARMv7 GLES frontend

`moon_gles_frontend.cpp` is a thin Moon ABI adapter over TriAevum's existing
PICA command decoder, draw-plan submission bridge and `GfxRenderingAPIOGL`.
It uses the current EGL context from `:k01e`, never a second renderer/context.
The GL backend accepts an explicit presentation extent when no SDL window exists.
Logical top-screen transfers are presented by default; the overlay can toggle
the lower screen. Input exposes native HID buttons and the circle pad. Audio
is silent on API21. Moon boots to its animated language menu on the real K01E;
D-pad navigation is verified. Full gameplay is untested.

Build: `bash platform/android/build-k01e.sh`. Requires the locally generated
`game-libs/armeabi-v7a/librecomp_android.a`. Game bytes are never in the APK.
The device needs its own decrypted Moon CXI at the K01E application's private
`files/moon.cxi`. The activity supplies an identity-checked Moon profile.

Unsupported PICA draws return an error through the production ABI; they are not
replaced by a demo. GLES3.0 Shadow2D producer and nontrivial logic ops retain the
explicit limitations documented in the platform README. Build success is not game proof;
record actual on-device command lists, draw counts and screenshots separately.
