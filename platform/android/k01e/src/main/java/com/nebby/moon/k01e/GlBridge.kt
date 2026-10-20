package com.nebby.moon.k01e

import android.view.Surface

/**
 * JNI surface for the ARMv7 GLES 3.0 foundation.
 *
 * `nativeEngineStatus` is exported by the Rust 32-bit CTR engine
 * (`k01e-jni`), not by the C++ file; both are linked into libmoon_k01e.so.
 */
object GlBridge {
    init {
        System.loadLibrary("moon_k01e")
    }

    external fun nativeToggleScreen():Int
    external fun nativeInput(buttons:Int,x:Float,y:Float)
    external fun nativeBoot(libraries:String,storage:String):Int
    external fun nativeRequestStop()
    external fun nativeStart(surface: Surface): Boolean
    external fun nativeStop()
    external fun nativeFrame(seconds: Float): Boolean
    external fun nativeInfo(): String
    external fun nativeStats(): String

    external fun nativeEngineStatus(): Int
    external fun nativeEnginePushInput(buttons: Int, circleX: Float, circleY: Float)
}
