package com.nebby.moon

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.util.Log
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import androidx.documentfile.provider.DocumentFile
import java.io.File
import java.io.FileInputStream
import java.io.FileOutputStream

/**
 * Nebby native Moon Android entry point.
 *
 * Native static recompilation stays native: this Activity owns the Android
 * lifecycle (surface, pause/resume, input overlay, app-private storage) and
 * delegates execution to libmoon_android.so via JNI. There is no 3DS emulator
 * in this APK (no Citra/Azahar/Lime3DS/Zakuro code).
 *
 * Game content policy: the APK never bundles a CXI. A developer-only path
 * (local.dev.json, git-ignored) or a user-picked SAF document may point the
 * app at a decrypted dump already on the device; the file is copied into
 * app-private storage and its path is passed to native code. ROM bytes are
 * never committed, uploaded or redistributed.
 */
class MoonActivity : Activity(), SurfaceHolder.Callback {

    companion object {
        private const val TAG = "NebbyMoon"
        private const val PICK_CXI = 1001
        private const val BUNDLED_TITLE_PROFILE =
            "{\"name\":\"Pokémon Moon\",\"program_id\":\"0004000000175E00\"," +
            "\"region\":\"EUR\",\"revision\":\"base v1.0\"," +
            "\"code_sha256\":\"fbe0ce6da21542542f49645fff78ba1b7e5e7cc172ce4daceeb5c26ab54adba1\"," +
            "\"stack_top\":268435456}"

        init {
            System.loadLibrary("moon_android")
        }
    }

    private lateinit var surfaceView: SurfaceView
    private lateinit var statusView: TextView
    private var surfaceReady = false
    private var nativeRunning = false

    // Touchscreen overlay state: HID bitmask shared with the native input
    // contract (runtime/src/platform/input.rs + gamepad.rs MAP bits).
    private var overlayButtons: Int = 0

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        val root = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL }

        surfaceView = SurfaceView(this)
        surfaceView.holder.addCallback(this)
        root.addView(surfaceView, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 0, 3f))

        statusView = TextView(this).apply {
            text = nativeBootReport() + "\n" + Engine.describe(Engine.status())
            setTextIsSelectable(true)
        }
        val scroll = ScrollView(this)
        scroll.addView(statusView)
        root.addView(scroll, LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.MATCH_PARENT, 0, 1f))

        val row = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        row.addView(gamepadButton("A", Hid.BUTTON_A))
        row.addView(gamepadButton("B", Hid.BUTTON_B))
        row.addView(gamepadButton("X", Hid.BUTTON_X))
        row.addView(gamepadButton("Y", Hid.BUTTON_Y))
        row.addView(gamepadButton("START", Hid.BUTTON_START))
        row.addView(gamepadButton("SELECT", Hid.BUTTON_SELECT))
        root.addView(row)

        val dpad = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        dpad.addView(gamepadButton("◀", Hid.BUTTON_LEFT))
        dpad.addView(gamepadButton("▶", Hid.BUTTON_RIGHT))
        dpad.addView(gamepadButton("▲", Hid.BUTTON_UP))
        dpad.addView(gamepadButton("▼", Hid.BUTTON_DOWN))
        dpad.addView(gamepadButton("L", Hid.BUTTON_L))
        dpad.addView(gamepadButton("R", Hid.BUTTON_R))
        root.addView(dpad)

        val importRow = LinearLayout(this).apply { orientation = LinearLayout.HORIZONTAL }
        val importBtn = Button(this).apply { text = "Import CXI (dev)" }
        importBtn.setOnClickListener { pickCxi() }
        val bootBtn = Button(this).apply { text = "Boot" }
        bootBtn.setOnClickListener { bootNative() }
        val sdlBtn = Button(this).apply { text = "Boot game (SDL)" }
        sdlBtn.setOnClickListener { bootGameActivity() }
        importRow.addView(importBtn)
        importRow.addView(bootBtn)
        importRow.addView(sdlBtn)
        root.addView(importRow)

        setContentView(root)
        Log.i(TAG, "onCreate: " + nativeBootReport())
    }

    private fun gamepadButton(label: String, bit: Int): Button {
        val b = Button(this).apply { text = label }
        b.setOnTouchListener { _: View, e: MotionEvent ->
            when (e.action) {
                MotionEvent.ACTION_DOWN -> {
                    overlayButtons = overlayButtons or bit
                    nativeSetButtons(overlayButtons)
                    Engine.pushInput(overlayButtons)
                }
                MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                    overlayButtons = overlayButtons and bit.inv()
                    nativeSetButtons(overlayButtons)
                    Engine.pushInput(overlayButtons)
                }
            }
            true
        }
        return b
    }

    private fun pickCxi() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).apply {
            addCategory(Intent.CATEGORY_OPENABLE)
            type = "*/*"
        }
        startActivityForResult(intent, PICK_CXI)
    }

    @Deprecated("startActivityForResult")
    override fun onActivityResult(requestCode: Int, resultCode: Int, data: Intent?) {
        super.onActivityResult(requestCode, resultCode, data)
        if (requestCode == PICK_CXI && resultCode == RESULT_OK) {
            val uri: Uri = data?.data ?: return
            contentResolver.takePersistableUriPermission(
                uri, Intent.FLAG_GRANT_READ_URI_PERMISSION)
            val dest = File(filesDir, "dev-import.cxi")
            contentResolver.openInputStream(uri)?.use { input ->
                FileOutputStream(dest).use { output -> input.copyTo(output) }
            }
            getSharedPreferences("nebby_dev", MODE_PRIVATE).edit()
                .putString("cxi_path", dest.absolutePath).apply()
            statusView.text = nativeBootReport()
        }
    }

    /** Resolve the developer CXI path: prefs override, else ignored dev config. */
    private fun devCxiPath(): String {
        getSharedPreferences("nebby_dev", MODE_PRIVATE)
            .getString("cxi_path", null)?.let { return it }
        // local.dev.json is git-ignored; see README.md.
        try {
            File(filesDir, "../local.dev.json").canonicalFile
            val cfg = File(getExternalFilesDir(null), "local.dev.json")
            if (cfg.exists()) {
                val text = cfg.readText()
                val m = Regex("\"cxi_path\"\\s*:\\s*\"([^\"]+)\"").find(text)
                if (m != null) return m.groupValues[1]
            }
        } catch (_: Exception) { }
        return ""
    }

    private fun nativeBootReport(): String {
        val storage = filesDir.absolutePath
        return nativeBootReport(devCxiPath(), storage)
    }

    private fun bootNative() {
        if (!surfaceReady) {
            statusView.text = "Waiting for surface; Boot retries on surfaceCreated."
            return
        }
        val report = nativeBoot(devCxiPath(), filesDir.absolutePath, surfaceView.holder.surface)
        nativeRunning = true
        statusView.text = report
        Log.i(TAG, "boot: $report")
    }

    /** Launch the SDL game screen; boot args travel as intent extras. */
    private fun bootGameActivity() {
        val cxi = devCxiPath()
        if (cxi.isEmpty()) {
            statusView.text = "No CXI configured; use Import CXI (dev) first."
            return
        }
        ensureBundledProfile()
        val intent = Intent(this, MoonGameActivity::class.java).apply {
            putExtra(MoonGameActivity.EXTRA_CXI, cxi)
            putExtra(MoonGameActivity.EXTRA_PROFILE, File(filesDir, "moon-profile.json").absolutePath)
        }
        startActivity(intent)
    }

    /** Title metadata ships inside the APK (no game bytes); materialize it
     * for native boot on fresh installs that never pushed a profile file. */
    private fun ensureBundledProfile() {
        try {
            val dest = File(filesDir, "moon-profile.json")
            if (dest.exists()) return
            dest.writeText(BUNDLED_TITLE_PROFILE)
        } catch (_: Exception) { }
    }

    override fun surfaceCreated(holder: SurfaceHolder) {
        surfaceReady = true
        nativeOnSurface(holder.surface)
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        nativeOnSurfaceChanged(width, height)
    }

    override fun surfaceDestroyed(holder: SurfaceHolder) {
        surfaceReady = false
        nativeOnSurfaceDestroyed()
    }

    override fun onPause() {
        super.onPause()
        nativeOnPause()
    }

    override fun onResume() {
        super.onResume()
        nativeOnResume()
    }

    override fun onDestroy() {
        if (nativeRunning) nativeShutdown()
        super.onDestroy()
    }

    // ---- JNI (implemented in app/src/main/cpp/moon_android_platform.cpp) ----
    private external fun nativeBootReport(cxiPath: String, storageDir: String): String
    private external fun nativeBoot(cxiPath: String, storageDir: String, surface: Any): String
    private external fun nativeOnSurface(surface: Any): Int
    private external fun nativeOnSurfaceChanged(width: Int, height: Int): Int
    private external fun nativeOnSurfaceDestroyed()
    private external fun nativeOnPause()
    private external fun nativeOnResume()
    private external fun nativeSetButtons(buttons: Int)
    private external fun nativeShutdown()

    /** HID bit contract shared with runtime/src/platform/{input,gamepad}.rs. */
    object Hid {
        const val BUTTON_A = 1 shl 0
        const val BUTTON_B = 1 shl 1
        const val BUTTON_SELECT = 1 shl 2
        const val BUTTON_START = 1 shl 3
        const val BUTTON_RIGHT = 1 shl 4
        const val BUTTON_LEFT = 1 shl 5
        const val BUTTON_UP = 1 shl 6
        const val BUTTON_DOWN = 1 shl 7
        const val BUTTON_R = 1 shl 8
        const val BUTTON_L = 1 shl 9
        const val BUTTON_X = 1 shl 10
        const val BUTTON_Y = 1 shl 11
    }
}
