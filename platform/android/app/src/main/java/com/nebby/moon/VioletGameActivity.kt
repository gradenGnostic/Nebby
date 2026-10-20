package com.nebby.moon

import android.os.Bundle
import android.view.WindowManager
import com.nebby.nemo.sdl.SDLActivity

/** Nemo has a separate native process and SDL3 host from Moon's SDL2 runtime. */
class VioletGameActivity : SDLActivity() {
    private lateinit var controls: GameControlsView
    override fun getLibraries() = arrayOf("SDL3", "nemo")
    override fun setOrientationBis(w:Int,h:Int,resizable:Boolean,hint:String) {
        requestedOrientation=android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
    }
    override fun getArguments() = arrayOf(
        "--nebby-root", "$filesDir/nemo", "--launch", "$filesDir/nemo/game", "--low-memory"
    )
    override fun onCreate(state:Bundle?) {
        super.onCreate(state)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        controls=GameControlsView(this, object:ControlBackend {
            override val switchLayout = true
            private var rx=0f
            private var ry=0f
            override fun rightStick(x:Float,y:Float) { rx=x;ry=y }
            override fun pushInput(buttons:Int,x:Float,y:Float) = nativeInput(buttons,x,y,rx,ry)
            override fun releaseInput() { rx=0f;ry=0f;nativeInput(0,0f,0f,0f,0f) }
        }) {
            controls.release()
            android.app.AlertDialog.Builder(this).setTitle("Nebby · Violet")
                .setItems(arrayOf("Resume", "Touch controls", "Return to library")) { _, item ->
                    when(item) {
                        1 -> ControlSettings.show(this) { controls.reload() }
                        2 -> finish()
                    }
                }.show()
        }
        addContentView(controls,android.widget.FrameLayout.LayoutParams(-1,-1))
    }
    override fun onPause() {
        if(::controls.isInitialized) controls.release()
        super.onPause()
    }
    override fun onDestroy() {
        super.onDestroy()
        if(isFinishing) android.os.Process.killProcess(android.os.Process.myPid())
    }
    private external fun nativeInput(buttons:Int,x:Float,y:Float,rx:Float,ry:Float)
}
