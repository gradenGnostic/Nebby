package com.nebby.moon

import android.content.Context
import android.os.Bundle
import android.util.Log
import android.view.SurfaceHolder
import android.view.ViewGroup
import android.view.WindowManager
import org.libsdl.app.SDLActivity
import org.libsdl.app.SDLSurface

/**
 * SDL game screen for native Moon. SDL owns surface/lifecycle/input; the
 * native bootstrap ([SDL_main] in libmoon_android.so) runs the same
 * composition as the desktop build against this surface.
 *
 * The setup/menu screen stays in [MoonActivity]; this activity only runs
 * the game. Boot arguments (CXI, profile, native library paths, storage)
 * arrive as intent extras from [MoonActivity].
 */
class MoonGameActivity : SDLActivity() {

    companion object {
        const val EXTRA_CXI = "cxi_path"
        const val EXTRA_PROFILE = "profile_path"
        const val EXTRA_GSP = "gsp_path"
        const val EXTRA_FRONTEND = "frontend_path"
        const val EXTRA_FS_LIB = "fs_lib_path"
        const val EXTRA_FS_ROOT = "fs_root"
        const val EXTRA_SAVE_ROOT = "save_root"
        const val EXTRA_LOG = "log_path"
        private const val TAG = "NebbyMoonGame"
        /** Cap the render buffer short edge (perf bound, SwiftShader/Mali). */
        private const val MAX_SHORT_EDGE = 720
    }

    override fun onCreate(state: Bundle?) {
        super.onCreate(state)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        addOverlay()
    }

    private lateinit var controls: GameControlsView
    private var recoveryLayout = 0

    private fun addOverlay() {
        controls = GameControlsView(this) { showGameMenu() }
        addContentView(controls, android.widget.FrameLayout.LayoutParams(-1, -1))
    }

    private fun showGameMenu() {
        controls.release()
        android.app.AlertDialog.Builder(this).setTitle("Nebby")
            .setItems(arrayOf("Resume", "Touch controls", "Mods (next launch)",
                "Recenter camera", if(recoveryLayout==1)"Restore single screen" else "Original dual screens",
                if(recoveryLayout==2)"Hide touch panel" else "Show touch panel", "Return to library")) { _, item ->
                when (item) {
                    1 -> ControlSettings.show(this) { controls.reload() }
                    2 -> ModSettings.show(this)
                    3 -> Engine.recenterCamera()
                    4 -> { recoveryLayout=if(recoveryLayout==1)0 else 1;Engine.layout(recoveryLayout) }
                    5 -> { recoveryLayout=if(recoveryLayout==2)0 else 2;Engine.layout(recoveryLayout) }
                    6 -> finish()
                }
            }.setNegativeButton("Close", null).show()
    }

    override fun onPause() {
        if (::controls.isInitialized) controls.release()
        super.onPause()
    }

    override fun onDestroy() {
        super.onDestroy()
        // Mod adapters cache their settings. End only this app's isolated
        // game process so the next Play starts with fresh native state.
        if(isFinishing) android.os.Process.killProcess(android.os.Process.myPid())
    }

    override fun setOrientationBis(w:Int,h:Int,resizable:Boolean,hint:String) {
        if(getSharedPreferences("nebby_mods",MODE_PRIVATE).getBoolean("single_screen",true))
            requestedOrientation=android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
        else super.setOrientationBis(w,h,resizable,hint)
    }

    override fun createSDLSurface(context: Context): SDLSurface {
        return CappedSurface(context)
    }

    override fun getLibraries(): Array<String> {
        return arrayOf("SDL2", "moon_android")
    }

    override fun getArguments(): Array<String> {
        val i = intent
        fun extra(key: String) = i.getStringExtra(key) ?: ""
        val files = filesDir.absolutePath
        val libDir = applicationInfo.nativeLibraryDir
        // Native library layout differs: stock Android extracts to
        // <pkg>/lib/<abi>/, this container to <pkg>/lib/. Probe both.
        fun lib(name: String): String {
            for (candidate in arrayOf(
                "$libDir/lib/x86_64/$name",
                "$libDir/lib/$name",
                "$libDir/$name",
            )) if (java.io.File(candidate).exists()) return candidate
            return "$libDir/lib/$name"
        }
        val saveRoot = extra(EXTRA_SAVE_ROOT).ifEmpty { "$files/moon-saves" }
        val mods = getSharedPreferences("nebby_mods",MODE_PRIVATE)
        return arrayOf(
            "moon",
            "--cxi", extra(EXTRA_CXI),
            "--profile", extra(EXTRA_PROFILE),
            "--gsp", extra(EXTRA_GSP).ifEmpty { lib("libctr_native_gsp.so") },
            "--frontend", extra(EXTRA_FRONTEND).ifEmpty { lib("libmoon_triaevum_frontend.so") },
            "--fs-lib", extra(EXTRA_FS_LIB).ifEmpty { lib("libctr_native_filesystem.so") },
            "--fs-root", extra(EXTRA_FS_ROOT).ifEmpty { "$files/moon-fs" },
            "--save-root", saveRoot,
            "--log", extra(EXTRA_LOG).ifEmpty { "$files/moon-boot.log" },
            "--modern-camera", if(mods.getBoolean("modern_camera",true))"1" else "0",
            "--single-screen", if(mods.getBoolean("single_screen",true))"1" else "0",
            "--camera-invert-x", if(mods.getBoolean("invert_x",false))"1" else "0",
            "--camera-invert-y", if(mods.getBoolean("invert_y",true))"1" else "0",
            "--camera-sensitivity", (mods.getInt("sensitivity",100)/100f).toString(),
        )
    }

    /** Surface with a bounded render buffer; view layout stays fullscreen. */
    private inner class CappedSurface(context: Context) : SDLSurface(context) {
        /** Set false to test whether buffer capping starves frame start. */
        private val capEnabled: Boolean =
            intent.getBooleanExtra("cap_surface", false)

        init {
            layoutParams = ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT,
            )
        }

        private fun fit(w: Int, h: Int): IntArray {
            if (!capEnabled || w <= 0 || h <= 0) return intArrayOf(w, h)
            val short = minOf(w, h)
            if (short <= MAX_SHORT_EDGE) return intArrayOf(w, h)
            val scale = MAX_SHORT_EDGE.toDouble() / short.toDouble()
            return intArrayOf((w * scale).toInt(), (h * scale).toInt())
        }

        override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
            super.onSizeChanged(w, h, oldw, oldh)
            val e = fit(w, h)
            holder.setFixedSize(e[0], e[1])
        }

        override fun surfaceChanged(holder: SurfaceHolder, format: Int, w: Int, h: Int) {
            val vw = if (width > 0) width else w
            val vh = if (height > 0) height else h
            val e = fit(vw, vh)
            if (w != e[0] || h != e[1]) {
                holder.setFixedSize(e[0], e[1])
                return // Don't start Vulkan against the transient buffer.
            }
            Log.i(TAG, "render surface ${w}x$h, view ${vw}x$vh")
            super.surfaceChanged(holder, format, w, h)
            mWidth = vw.toFloat()
            mHeight = vh.toFloat()
        }
    }
}
