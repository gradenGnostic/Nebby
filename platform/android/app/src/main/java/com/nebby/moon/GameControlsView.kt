package com.nebby.moon

import android.app.Activity
import android.app.AlertDialog
import android.content.Context
import android.graphics.*
import android.view.HapticFeedbackConstants
import android.view.MotionEvent
import android.view.View
import android.widget.LinearLayout
import android.widget.SeekBar
import android.widget.TextView
import kotlin.math.*

object ControlSettings {
    fun show(activity: Activity, changed: () -> Unit = {}) {
        val prefs=activity.getSharedPreferences("nebby_controls",Context.MODE_PRIVATE)
        val density=activity.resources.displayMetrics.density
        fun dp(v:Int)=(v*density).toInt()
        val content=LinearLayout(activity).apply { orientation=LinearLayout.VERTICAL;setPadding(dp(24),dp(12),dp(24),dp(8)) }
        var size=prefs.getInt("size",100)
        var opacity=prefs.getInt("opacity",65)
        fun slider(name:String,value:Int,min:Int,max:Int,update:(Int)->Unit) {
            val label=TextView(activity).apply { text="$name · $value%";setTextColor(Color.rgb(225,217,243));textSize=14f }
            content.addView(label)
            content.addView(SeekBar(activity).apply {
                this.max=max-min;progress=value-min
                setOnSeekBarChangeListener(object:SeekBar.OnSeekBarChangeListener {
                    override fun onProgressChanged(bar:SeekBar?,v:Int,user:Boolean) { label.text="$name · ${v+min}%";update(v+min) }
                    override fun onStartTrackingTouch(bar:SeekBar?) {}
                    override fun onStopTrackingTouch(bar:SeekBar?) {}
                })
            })
        }
        slider("Control size",size,75,125) {size=it}
        slider("Opacity",opacity,30,95) {opacity=it}
        val haptics=android.widget.Switch(activity).apply {text="Button haptics";isChecked=prefs.getBoolean("haptics",true);setTextColor(Color.WHITE)}
        content.addView(haptics)
        AlertDialog.Builder(activity).setTitle("Touch controls").setView(content)
            .setPositiveButton("Apply") {_,_->prefs.edit().putInt("size",size).putInt("opacity",opacity).putBoolean("haptics",haptics.isChecked).apply();changed()}
            .setNeutralButton("Reset") {_,_->prefs.edit().clear().apply();changed()}
            .setNegativeButton("Cancel",null).show()
    }
}

/** A pointer owns its control until release; two thumbs can move and press independently. */
interface ControlBackend {
    val continuousRedraw:Boolean get() = true
    val switchLayout:Boolean get() = false
    fun rightStick(x:Float,y:Float) {}
    fun pushInput(buttons:Int,x:Float,y:Float)
    fun releaseInput()
    fun touch(x:Float,y:Float,down:Boolean) {}
    fun cameraActive():Boolean = false
    fun orbitCamera(x:Float,y:Float) {}
    fun recenterCamera() {}
}
private object MoonControls : ControlBackend {
    override fun pushInput(buttons:Int,x:Float,y:Float) = Engine.pushInput(buttons,x,y)
    override fun releaseInput() = Engine.releaseInput()
    override fun touch(x:Float,y:Float,down:Boolean) = Engine.touch(x,y,down)
    override fun cameraActive() = Engine.cameraActive()
    override fun orbitCamera(x:Float,y:Float) = Engine.orbitCamera(x,y)
    override fun recenterCamera() = Engine.recenterCamera()
}
class GameControlsView(context:Context,private val backend:ControlBackend=MoonControls,private val openMenu:()->Unit):View(context) {
    private data class Touch(val kind:String,var x:Float,var y:Float)
    private data class Key(val label:String,val bit:Int,val bounds:RectF)
    private val touches=mutableMapOf<Int,Touch>()
    private val keys=mutableListOf<Key>()
    private val stick=PointF()
    private val rightStick=PointF()
    private var rightX=0f
    private var rightY=0f
    private val dpad=PointF()
    private val menu=RectF()
    private val recenter=RectF()
    private val modern=backend === MoonControls && context.getSharedPreferences("nebby_mods",Context.MODE_PRIVATE).getBoolean("modern_camera",true)
    private var touchX=0f
    private var touchY=0f
    private var stickRadius=0f
    private var padRadius=0f
    private var buttons=0
    private var axisX=0f
    private var axisY=0f
    private var scale=1f
    private var opacity=.65f
    private var haptics=true
    private val paint=Paint(Paint.ANTI_ALIAS_FLAG)
    private val density=resources.displayMetrics.density
    private fun dp(v:Float)=v*density
    init { contentDescription="Game controls: circle pad, directional pad, A B X Y, shoulders, Start and Select";isFocusable=false;reload() }
    fun reload() {
        val prefs=context.getSharedPreferences("nebby_controls",Context.MODE_PRIVATE)
        scale=prefs.getInt("size",100).coerceIn(75,125)/100f
        opacity=prefs.getInt("opacity",65).coerceIn(30,95)/100f
        haptics=prefs.getBoolean("haptics",true)
        layoutControls();invalidate()
    }
    override fun onSizeChanged(w:Int,h:Int,oldw:Int,oldh:Int) {super.onSizeChanged(w,h,oldw,oldh);release();layoutControls()}
    private fun layoutControls() {
        if(width==0||height==0)return
        val w=width.toFloat();val h=height.toFloat();val wide=w>h
        val s=dp(scale)
        stickRadius=43*s;padRadius=43*s
        stick.set(68*s,h-if(wide)100*s else 205*s)
        dpad.set(if(wide)181*s else 68*s,h-77*s)
        rightStick.set(w-190*s,h-100*s)
        keys.clear()
        fun key(label:String,bit:Int,cx:Float,cy:Float,r:Float=22*s,ratio:Float=1f) {
            keys.add(Key(label,bit,RectF(cx-r*ratio,cy-r,cx+r*ratio,cy+r)))
        }
        val cx=w-76*s;val cy=h-if(wide)100*s else 153*s;val gap=38*s
        key("A",MoonActivity.Hid.BUTTON_A,cx+gap,cy)
        key("B",MoonActivity.Hid.BUTTON_B,cx,cy+gap)
        key("X",MoonActivity.Hid.BUTTON_X,cx,cy-gap)
        key("Y",MoonActivity.Hid.BUTTON_Y,cx-gap,cy)
        key("L",MoonActivity.Hid.BUTTON_L,53*s,if(wide)35*s else h-299*s,18*s,1.6f)
        key("R",MoonActivity.Hid.BUTTON_R,w-53*s,if(wide)35*s else h-299*s,18*s,1.6f)
        if(backend.switchLayout) {
            key("ZL",1 shl 12,110*s,35*s,18*s,1.2f)
            key("ZR",1 shl 13,w-110*s,35*s,18*s,1.2f)
        }
        key(if(backend.switchLayout) "−" else "SELECT",MoonActivity.Hid.BUTTON_SELECT,w/2-38*s,h-25*s,14*s,2.1f)
        key(if(backend.switchLayout) "+" else "START",MoonActivity.Hid.BUTTON_START,w/2+38*s,h-25*s,14*s,2.1f)
        menu.set(w/2-25*s,dp(10f),w/2+25*s,dp(46f))
        recenter.set(w/2+45*s,dp(10f),w/2+85*s,dp(50f))
    }
    private fun hit(x:Float,y:Float):String? {
        if(menu.contains(x,y))return "menu"
        if(modern&&recenter.contains(x,y))return "recenter"
        if(hypot(x-stick.x,y-stick.y)<stickRadius*1.2f)return "stick"
        if(backend.switchLayout&&hypot(x-rightStick.x,y-rightStick.y)<stickRadius*1.2f)return "rightStick"
        if(abs(x-dpad.x)<=padRadius*1.1f&&abs(y-dpad.y)<=padRadius*1.1f)return "dpad"
        if(keys.any {it.bounds.contains(x,y)})return "key"
        if(modern&&x>width*.4f&&y<height*.65f&&backend.cameraActive())return "camera"
        return "screen"
    }
    override fun onTouchEvent(event:MotionEvent):Boolean {
        val action=event.actionMasked;val index=event.actionIndex;val id=event.getPointerId(index)
        when(action) {
            MotionEvent.ACTION_DOWN,MotionEvent.ACTION_POINTER_DOWN->{
                val kind=hit(event.getX(index),event.getY(index))
                if(kind==null&&touches.isEmpty())return false
                if(kind!=null) {
                    touches[id]=Touch(kind,event.getX(index),event.getY(index))
                    if(haptics)performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY)
                }
            }
            MotionEvent.ACTION_MOVE->for(i in 0 until event.pointerCount)touches[event.getPointerId(i)]?.let {
                if(it.kind=="camera") backend.orbitCamera(event.getX(i)-it.x,event.getY(i)-it.y)
                it.x=event.getX(i);it.y=event.getY(i)
            }
            MotionEvent.ACTION_UP,MotionEvent.ACTION_POINTER_UP->{
                val touch=touches.remove(id)
                if(touch?.kind=="menu"&&menu.contains(event.getX(index),event.getY(index))) {release();openMenu();return true}
                if(touch?.kind=="recenter"&&recenter.contains(event.getX(index),event.getY(index))) backend.recenterCamera()
                if(action==MotionEvent.ACTION_UP)touches.clear()
            }
            MotionEvent.ACTION_CANCEL->{release();return true}
        }
        publish();invalidate();return true
    }
    private fun publish() {
        buttons=0;axisX=0f;axisY=0f;rightX=0f;rightY=0f
        for(touch in touches.values)when(touch.kind) {
            "key"->keys.firstOrNull {it.bounds.contains(touch.x,touch.y)}?.let {buttons=buttons or it.bit}
            "dpad"->{
                val x=(touch.x-dpad.x)/padRadius;val y=(touch.y-dpad.y)/padRadius
                if(x<-.26f)buttons=buttons or MoonActivity.Hid.BUTTON_LEFT
                if(x>.26f)buttons=buttons or MoonActivity.Hid.BUTTON_RIGHT
                if(y<-.26f)buttons=buttons or MoonActivity.Hid.BUTTON_UP
                if(y>.26f)buttons=buttons or MoonActivity.Hid.BUTTON_DOWN
            }
            "rightStick"->{
                val x=(touch.x-rightStick.x)/stickRadius;val y=(rightStick.y-touch.y)/stickRadius
                val length=hypot(x,y)
                if(length>.12f) {val strength=((length-.12f)/.88f).coerceAtMost(1f);rightX=x/length*strength;rightY=y/length*strength}
            }
            "stick"->{
                val x=(touch.x-stick.x)/stickRadius;val y=(stick.y-touch.y)/stickRadius
                val length=hypot(x,y)
                if(length>.12f) {val strength=((length-.12f)/.88f).coerceAtMost(1f);axisX=x/length*strength;axisY=y/length*strength}
            }
        }
        backend.rightStick(rightX,rightY)
        backend.pushInput(buttons,axisX,axisY)
        val screen=touches.values.firstOrNull {it.kind=="screen"}
        if(screen!=null&&width>0&&height>0) {touchX=screen.x/width;touchY=screen.y/height}
        backend.touch(touchX,touchY,screen!=null)
    }
    fun release() {touches.clear();buttons=0;axisX=0f;axisY=0f;rightX=0f;rightY=0f;backend.releaseInput();invalidate()}
    override fun onDetachedFromWindow() {release();super.onDetachedFromWindow()}
    override fun onDraw(canvas:Canvas) {
        super.onDraw(canvas)
        val alpha=(opacity*255).toInt();val accent=Color.rgb(192,165,243)
        fun fill(color:Int) {paint.style=Paint.Style.FILL;paint.color=color;paint.alpha=alpha}
        fun outline() {paint.style=Paint.Style.STROKE;paint.strokeWidth=dp(1.2f);paint.color=accent;paint.alpha=(alpha*.8f).toInt()}
        fill(Color.rgb(27,25,46));canvas.drawCircle(stick.x,stick.y,stickRadius,paint)
        outline();canvas.drawCircle(stick.x,stick.y,stickRadius,paint)
        fill(if(axisX!=0f||axisY!=0f)accent else Color.rgb(106,94,136))
        canvas.drawCircle(stick.x+axisX*stickRadius*.5f,stick.y-axisY*stickRadius*.5f,stickRadius*.48f,paint)
        if(backend.switchLayout) {
            fill(Color.rgb(27,25,46));canvas.drawCircle(rightStick.x,rightStick.y,stickRadius,paint)
            outline();canvas.drawCircle(rightStick.x,rightStick.y,stickRadius,paint)
            fill(if(rightX!=0f||rightY!=0f)accent else Color.rgb(106,94,136))
            canvas.drawCircle(rightStick.x+rightX*stickRadius*.5f,rightStick.y-rightY*stickRadius*.5f,stickRadius*.48f,paint)
        }
        val arm=padRadius*.34f
        val cross=Path().apply {
            moveTo(dpad.x-arm,dpad.y-padRadius);lineTo(dpad.x+arm,dpad.y-padRadius);lineTo(dpad.x+arm,dpad.y-arm)
            lineTo(dpad.x+padRadius,dpad.y-arm);lineTo(dpad.x+padRadius,dpad.y+arm);lineTo(dpad.x+arm,dpad.y+arm)
            lineTo(dpad.x+arm,dpad.y+padRadius);lineTo(dpad.x-arm,dpad.y+padRadius);lineTo(dpad.x-arm,dpad.y+arm)
            lineTo(dpad.x-padRadius,dpad.y+arm);lineTo(dpad.x-padRadius,dpad.y-arm);lineTo(dpad.x-arm,dpad.y-arm);close()
        }
        fill(Color.rgb(27,25,46));canvas.drawPath(cross,paint);outline();canvas.drawPath(cross,paint)
        fun label(value:String,x:Float,y:Float,size:Float,color:Int=Color.WHITE) {fill(color);paint.typeface=Typeface.create("sans-serif-medium",Typeface.NORMAL);paint.textAlign=Paint.Align.CENTER;paint.textSize=dp(size)*scale;canvas.drawText(value,x,y-(paint.ascent()+paint.descent())/2,paint)}
        for((symbol,dx,dy,bit) in listOf(Quad("‹",-.7f,0f,MoonActivity.Hid.BUTTON_LEFT),Quad("›",.7f,0f,MoonActivity.Hid.BUTTON_RIGHT),Quad("⌃",0f,-.7f,MoonActivity.Hid.BUTTON_UP),Quad("⌄",0f,.7f,MoonActivity.Hid.BUTTON_DOWN)))
            label(symbol,dpad.x+dx*padRadius,dpad.y+dy*padRadius,19f,if(buttons and bit!=0)accent else Color.WHITE)
        for(key in keys) {
            val pressed=buttons and key.bit!=0
            fill(if(pressed)accent else Color.rgb(27,25,46));canvas.drawRoundRect(key.bounds,key.bounds.height()/2,key.bounds.height()/2,paint)
            outline();canvas.drawRoundRect(key.bounds,key.bounds.height()/2,key.bounds.height()/2,paint)
            label(key.label,key.bounds.centerX(),key.bounds.centerY(),if(key.label.length>1)9f else 18f,if(pressed)Color.rgb(25,20,40) else Color.WHITE)
        }
        fill(Color.rgb(27,25,46));canvas.drawRoundRect(menu,dp(16f),dp(16f),paint)
        label("•••",menu.centerX(),menu.centerY(),17f)
        if(modern) {
            fill(Color.rgb(27,25,46));canvas.drawRoundRect(recenter,dp(18f),dp(18f),paint)
            label("↻",recenter.centerX(),recenter.centerY(),22f)
        }
        // Keep translucent controls composited over SurfaceView letterboxing
        // as well as over the rendered scene on Android's Vulkan path.
        if(backend.continuousRedraw) postInvalidateOnAnimation()
    }
    private data class Quad(val symbol:String,val dx:Float,val dy:Float,val bit:Int)
}
