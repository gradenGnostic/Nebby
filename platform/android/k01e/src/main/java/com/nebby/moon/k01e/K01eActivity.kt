package com.nebby.moon.k01e

import android.app.Activity
import android.os.Bundle
import android.util.Log
import android.view.Gravity
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.WindowManager
import android.widget.FrameLayout
import android.widget.TextView

/**
 * Minimal ARMv7 host activity: one SurfaceView, one render thread, one native
 * GLES 3.0 context. There is no Vulkan, no SDL and no 64-bit assumption.
 *
 * The overlay reports the real GL strings and the engine self-test bitmask so
 * a screenshot or logcat proves what actually ran on the K01E.
 */
class K01eActivity : Activity(), SurfaceHolder.Callback {
    private lateinit var surfaceView: SurfaceView
    private lateinit var overlay: TextView
    private var renderThread: Thread? = null
    @Volatile private var running = false

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        val root = FrameLayout(this)
        surfaceView = SurfaceView(this)
        surfaceView.holder.addCallback(this)
        root.addView(surfaceView, FrameLayout.LayoutParams(-1, -1))

        overlay = TextView(this).apply {
            setTextColor(0xFFE8E4FF.toInt())
            setBackgroundColor(0x99000000.toInt())
            textSize = 11f
            setPadding(16, 12, 16, 12)
            typeface = android.graphics.Typeface.MONOSPACE
            text = "Nebby K01E — loading GLES 3.0…"
        }
        root.addView(overlay, FrameLayout.LayoutParams(-2, -2, Gravity.START or Gravity.TOP))
        root.addView(K01eControls(this) { finish() },FrameLayout.LayoutParams(-1,-1))
        setContentView(root)
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        Log.i(TAG, "surfaceCreated; starting render thread")
        running = true
        val surface = holder.surface
        renderThread = Thread(null, {
            val started = runCatching { GlBridge.nativeStart(surface) }.getOrElse {
                Log.e(TAG, "nativeStart threw", it)
                false
            }
            if (!started) {
                runOnUiThread { overlay.text = "GLES 3.0 start FAILED — see logcat (NebbyK01E)" }
                return@Thread
            }
            val info = runCatching { GlBridge.nativeInfo() }.getOrDefault("no GL info")
            val engine = runCatching { GlBridge.nativeEngineStatus() }.getOrDefault(-1)
            Log.i(TAG, "engine status bitmask = $engine (input=1 memory=2 services=4 32bit=8)")
            Log.i(TAG, "GL info:\n$info")
            runOnUiThread {
                overlay.text = "Nebby K01E · ARMv7 GLES 3.0\n" +
                    info + "\nengine_bits=" + engine
            }

            val game=java.io.File(filesDir,"moon.cxi")
            if(game.isFile && game.length()>0) {
                val profile=java.io.File(filesDir,"moon-profile.json")
                if(!profile.exists()) profile.writeText("""{"name":"Pokémon Moon","program_id":"0004000000175E00","region":"EUR","revision":"base v1.0","code_sha256":"fbe0ce6da21542542f49645fff78ba1b7e5e7cc172ce4daceeb5c26ab54adba1","stack_top":268435456}""")
                runOnUiThread { overlay.text="Nebby · Pokémon Moon · K01E" }
                val result=GlBridge.nativeBoot(applicationInfo.nativeLibraryDir,filesDir.absolutePath)
                runOnUiThread { overlay.text="Moon stopped: $result · see moon-boot.log" }
                GlBridge.nativeStop()
                return@Thread
            }
            val start = System.nanoTime()
            var frame = 0L
            while (running) {
                val seconds = (System.nanoTime() - start) / 1_000_000_000.0
                val ok = runCatching { GlBridge.nativeFrame(seconds.toFloat()) }
                    .getOrElse { Log.e(TAG, "nativeFrame threw", it); false }
                if (!ok) {
                    Log.e(TAG, "nativeFrame reported failure")
                    break
                }
                frame++
                if (frame % 60 == 0L) {
                    val stats = runCatching { GlBridge.nativeStats() }.getOrDefault("stats unavailable")
                    Log.i(TAG, "stats: $stats")
                    runOnUiThread {
                        overlay.text = "Nebby K01E · ARMv7 GLES 3.0\n" +
                            info + "\nengine_bits=" + engine + "\n" + stats
                    }
                }
                Thread.sleep(16)
            }
            GlBridge.nativeStop()
            Log.i(TAG, "render thread stopped")
        }, "NebbyK01EGL", 4L*1024*1024)
        renderThread?.start()
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        Log.i(TAG, "surfaceChanged ${width}x$height")
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        Log.i(TAG, "surfaceDestroyed; stopping render thread")
        running = false
        GlBridge.nativeRequestStop()
        renderThread?.join(2000)
        renderThread = null
    }

    override fun onDestroy() {
        running = false
        GlBridge.nativeRequestStop()
        renderThread?.join(2000)
        super.onDestroy()
    }

    companion object {
        private const val TAG = "NebbyK01E"
    }
}
