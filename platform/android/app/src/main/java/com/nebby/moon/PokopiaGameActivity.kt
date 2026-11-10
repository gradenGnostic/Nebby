package com.nebby.moon

import android.os.Bundle
import android.view.WindowManager
import com.nebby.nemo.sdl.SDLActivity

/** Pokopia shares Nebby's SDL3 lifecycle and controls; its guest runtime is separate. */
class PokopiaGameActivity : SDLActivity() {
    private lateinit var controls: GameControlsView
    override fun getLibraries() = arrayOf("SDL3", "pokopia")
    override fun setOrientationBis(w:Int,h:Int,resizable:Boolean,hint:String) {
        requestedOrientation=android.content.pm.ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
    }
    override fun getArguments() = arrayOf("$filesDir/pokopia")
    override fun onCreate(state:Bundle?) {
        super.onCreate(state)
        window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
        controls=GameControlsView(this, object:ControlBackend {
            override val switchLayout = true
            override val continuousRedraw = false
            private var rx=0f
            private var ry=0f
            override fun rightStick(x:Float,y:Float) { rx=x;ry=y }
            override fun pushInput(buttons:Int,x:Float,y:Float) = nativeInput(buttons,x,y,rx,ry)
            override fun releaseInput() { rx=0f;ry=0f;nativeResetInput() }
        }) {
            controls.release()
            android.app.AlertDialog.Builder(this).setTitle("Nebby · Pokopia")
                .setItems(arrayOf("Resume", "Render resolution (restart)", "Touch controls", "Return to library", "Graphics preset (restart)", "Shadows (restart)")) { _, item ->
                    when(item) {
                        5 -> {
                            val file=java.io.File(filesDir,"pokopia/runtime/no-shadows")
                            val off=file.exists() && file.readText().trim()=="1"
                            android.app.AlertDialog.Builder(this).setTitle("Shadows")
                                .setSingleChoiceItems(arrayOf("Enabled", "Disabled"),if(off)1 else 0) { dialog, choice ->
                                    file.parentFile?.mkdirs();file.writeText(if(choice==1)"1" else "0")
                                    dialog.dismiss()
                                    android.widget.Toast.makeText(this,"Saved. Restart Pokopia to apply.",android.widget.Toast.LENGTH_LONG).show()
                                }.show()
                        }

                        1 -> {
                            val values=arrayOf("0.25","0.3","0.5","1.0")
                            android.app.AlertDialog.Builder(this).setTitle("Render resolution")
                                .setItems(arrayOf("0.25× · 480×270", "0.3× · 576×324", "0.5× · 960×540", "1× · 1920×1080")) { _, choice ->
                                    java.io.File(filesDir,"pokopia/runtime/render-scale").writeText(values[choice])
                                    android.widget.Toast.makeText(this,"Saved. Press Play in the library to restart Pokopia.",android.widget.Toast.LENGTH_LONG).show()
                                    finish()
                                }.show()
                        }
                        2 -> ControlSettings.show(this) { controls.reload() }
                        3 -> finish()
                        4 -> android.app.AlertDialog.Builder(this).setTitle("Graphics preset")
                            .setItems(arrayOf("Low · 576×324, lower texture and model detail", "Balanced · 960×540, original texture and model detail")) { _, choice ->
                                java.io.File(filesDir,"pokopia/runtime/render-scale").writeText(if(choice==0) "0.25" else "0.5")
                                java.io.File(filesDir,"pokopia/runtime/low-graphics").writeText(if(choice==0) "1" else "0")
                                android.widget.Toast.makeText(this,"Saved. Press Play in the library to restart Pokopia.",android.widget.Toast.LENGTH_LONG).show()
                                finish()
                            }.show()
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
    private external fun nativeResetInput()
    private external fun nativeInput(buttons:Int,x:Float,y:Float,rx:Float,ry:Float)
}
