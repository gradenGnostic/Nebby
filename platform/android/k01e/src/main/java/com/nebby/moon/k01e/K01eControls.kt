package com.nebby.moon.k01e

import android.content.Context
import android.graphics.*
import android.view.MotionEvent
import android.view.View
import kotlin.math.*

/** Multi-touch held buttons and circle pad, fed into the native HID pipeline. */
class K01eControls(context:Context,private val exit:()->Unit):View(context) {
    private data class Key(val label:String,val bit:Int,val x:Float,val y:Float,val radius:Float)
    private data class Touch(val stick:Boolean,var x:Float,var y:Float)
    private val fingers=mutableMapOf<Int,Touch>()
    private val keys=mutableListOf<Key>()
    private val paint=Paint(Paint.ANTI_ALIAS_FLAG)
    private var buttons=0
    private var ax=0f
    private var ay=0f
    private var sx=0f
    private var sy=0f
    private var radius=0f
    private var scale=1f
    private var lowerScreen=false
    override fun onSizeChanged(w:Int,h:Int,ow:Int,oh:Int) {
        release();scale=min(w/1280f,h/752f);val s=scale
        sx=100*s;sy=h-135*s;radius=64*s;keys.clear()
        fun key(t:String,b:Int,x:Float,y:Float,r:Float=32*s){keys.add(Key(t,b,x,y,r))}
        val x=w-125*s;val y=h-135*s;val gap=58*s
        key("A",1,x+gap,y);key("B",2,x,y+gap);key("X",1024,x,y-gap);key("Y",2048,x-gap,y)
        key("L",512,70*s,70*s);key("R",256,w-70*s,70*s)
        key("START",8,w/2f+65*s,h-35*s,28*s);key("SELECT",4,w/2f-65*s,h-35*s,28*s)
        key("↑",64,300*s,h-195*s);key("↓",128,300*s,h-85*s)
        key("←",32,245*s,h-140*s);key("→",16,355*s,h-140*s)
    }
    fun release(){fingers.clear();buttons=0;ax=0f;ay=0f;GlBridge.nativeInput(0,0f,0f);invalidate()}
    override fun onTouchEvent(e:MotionEvent):Boolean {
        val i=e.actionIndex;val id=e.getPointerId(i)
        when(e.actionMasked){
            MotionEvent.ACTION_DOWN,MotionEvent.ACTION_POINTER_DOWN->{
                if(abs(e.getX(i)-width/2f)<50*scale&&e.getY(i)<80*scale){release();exit();return true}
                if(abs(e.getX(i)-width/2f-150*scale)<85*scale&&e.getY(i)<80*scale){release();lowerScreen=GlBridge.nativeToggleScreen()!=0;invalidate();return true}
                fingers[id]=Touch(hypot(e.getX(i)-sx,e.getY(i)-sy)<radius*1.4f,e.getX(i),e.getY(i))
            }
            MotionEvent.ACTION_MOVE->for(n in 0 until e.pointerCount)fingers[e.getPointerId(n)]?.let{it.x=e.getX(n);it.y=e.getY(n)}
            MotionEvent.ACTION_UP,MotionEvent.ACTION_POINTER_UP->fingers.remove(id)
            MotionEvent.ACTION_CANCEL->{release();return true}
        }
        buttons=0;ax=0f;ay=0f
        for(t in fingers.values)if(t.stick){
            val x=(t.x-sx)/radius;val y=(sy-t.y)/radius;val length=hypot(x,y)
            if(length>.12f){ax=x/max(1f,length);ay=y/max(1f,length)}
        }else for(k in keys)if(hypot(t.x-k.x,t.y-k.y)<k.radius*1.2f)buttons=buttons or k.bit
        GlBridge.nativeInput(buttons,ax,ay);invalidate();return true
    }
    override fun onDraw(c:Canvas){
        fun circle(x:Float,y:Float,r:Float,active:Boolean=false){
            paint.color=if(active)0xAAC0A5F3.toInt() else 0x771B192E;paint.style=Paint.Style.FILL;c.drawCircle(x,y,r,paint)
            paint.color=0x99C0A5F3.toInt();paint.style=Paint.Style.STROKE;paint.strokeWidth=2f;c.drawCircle(x,y,r,paint)
        }
        circle(sx,sy,radius);circle(sx+ax*radius*.5f,sy-ay*radius*.5f,radius*.45f,ax!=0f||ay!=0f)
        for(k in keys){circle(k.x,k.y,k.radius,buttons and k.bit!=0);paint.style=Paint.Style.FILL;paint.color=Color.WHITE;paint.textAlign=Paint.Align.CENTER;paint.textSize=(if(k.label.length>1)11 else 23)*scale;c.drawText(k.label,k.x,k.y-(paint.ascent()+paint.descent())/2,paint)}
        paint.textSize=18*scale;paint.color=0xAAC0A5F3.toInt();c.drawText("EXIT",width/2f,40*scale,paint)
        paint.textSize=14*scale;c.drawText(if(lowerScreen) "SCREEN: LOWER" else "SCREEN: UPPER",width/2f+150*scale,40*scale,paint)
    }
    override fun onDetachedFromWindow(){release();super.onDetachedFromWindow()}
}
