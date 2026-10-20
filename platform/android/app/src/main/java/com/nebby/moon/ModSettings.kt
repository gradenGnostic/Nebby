package com.nebby.moon

import android.app.Activity
import android.app.AlertDialog
import android.content.Context
import android.graphics.Color
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.Switch
import android.widget.TextView

object ModSettings {
    fun show(activity:Activity) {
        val prefs=activity.getSharedPreferences("nebby_mods",Context.MODE_PRIVATE)
        val density=activity.resources.displayMetrics.density
        fun dp(n:Int)=(n*density).toInt()
        val content=LinearLayout(activity).apply {orientation=LinearLayout.VERTICAL;setPadding(dp(24),dp(8),dp(24),dp(8))}
        fun toggle(label:String,key:String,default:Boolean)=Switch(activity).apply {
            text=label;setTextColor(Color.WHITE);textSize=14f
            isChecked=prefs.getBoolean(key,default);setPadding(0,dp(8),0,dp(8));content.addView(this)
        }
        val single=toggle("Single screen","single_screen",true)
        val camera=toggle("Modern camera","modern_camera",true)
        content.addView(TextView(activity).apply {text="Swipe the right side of the scene to orbit. Tap ↻ to recenter. Menus keep their original camera.";textSize=12f;setTextColor(Color.rgb(177,166,198));setPadding(0,dp(4),0,dp(8))})
        val invertX=toggle("Invert camera X","invert_x",false)
        val invertY=toggle("Invert camera Y","invert_y",true)
        var sensitivity=prefs.getInt("sensitivity",100).coerceIn(25,300)
        val label=TextView(activity).apply {text="Camera sensitivity · $sensitivity%";setTextColor(Color.WHITE)}
        content.addView(label)
        content.addView(SeekBar(activity).apply {max=275;progress=sensitivity-25
            setOnSeekBarChangeListener(object:SeekBar.OnSeekBarChangeListener {
                override fun onProgressChanged(bar:SeekBar?,value:Int,user:Boolean) {sensitivity=value+25;label.text="Camera sensitivity · $sensitivity%"}
                override fun onStartTrackingTouch(bar:SeekBar?) {}
                override fun onStopTrackingTouch(bar:SeekBar?) {}
            })
        })
        content.addView(TextView(activity).apply {text="Changes apply next time you press Play. Use the in-game menu to show the original screens or touch panel.";textSize=12f;setTextColor(Color.rgb(177,166,198))})
        AlertDialog.Builder(activity).setTitle("Moon mods").setView(content)
            .setPositiveButton("Apply") {_,_->prefs.edit().putBoolean("single_screen",single.isChecked)
                .putBoolean("modern_camera",camera.isChecked).putBoolean("invert_x",invertX.isChecked)
                .putBoolean("invert_y",invertY.isChecked).putInt("sensitivity",sensitivity).apply()}
            .setNegativeButton("Cancel",null).show()
    }
}
