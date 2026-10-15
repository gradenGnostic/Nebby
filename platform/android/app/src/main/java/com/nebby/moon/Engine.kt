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
