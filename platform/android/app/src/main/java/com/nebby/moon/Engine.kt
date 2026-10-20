package com.nebby.moon

/**
 * JNI facade for the real native CTR engine (`moon-android-runtime`
 * staticlib, linked into libmoon_android.so with whole-archive so the
 * engine's symbols survive).
 *
 * [status] runs genuine engine code paths (input pipeline, guest memory
 * math, service namespace) and returns a bitmask: bit0 input, bit1 memory,
 * bit2 services. [pushInput] feeds overlay state into the same
 * PcInputState pipeline the desktop Moon build samples every frame.
 */
object Engine {
    fun status(): Int = nativeEngineStatus()

    fun pushInput(buttons: Int, circleX: Float = 0f, circleY: Float = 0f) {
        nativeEnginePushInput(buttons, circleX, circleY)
    }
    fun orbitCamera(x: Float, y: Float) = nativeCameraInput(x, y, 0)
    fun recenterCamera() = nativeCameraInput(0f, 0f, 1)
    fun cameraActive() = nativeCameraActive() != 0
    fun touch(x: Float, y: Float, down: Boolean) = nativeTouchInput(x, y, if(down)1 else 0)
    fun layout(mode: Int) = nativeLayout(mode)
    fun releaseInput() = nativeReleaseInput()
    private external fun nativeCameraInput(x: Float, y: Float, recenter: Int)
    private external fun nativeCameraActive(): Int
    private external fun nativeTouchInput(x: Float, y: Float, down: Int)
    private external fun nativeLayout(mode: Int)
    private external fun nativeReleaseInput()

    fun describe(status: Int): String {
        val parts = mutableListOf<String>()
        parts += "engine_input=" + (status and 1 != 0)
        parts += "engine_memory=" + (status and 2 != 0)
        parts += "engine_services=" + (status and 4 != 0)
        return parts.joinToString(" ")
    }

    private external fun nativeEngineStatus(): Int
    private external fun nativeEnginePushInput(buttons: Int, circleX: Float, circleY: Float)
}
