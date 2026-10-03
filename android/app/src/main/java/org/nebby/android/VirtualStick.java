package org.nebby.android;
import android.content.Context;
import android.graphics.*;
import android.view.*;
public final class VirtualStick extends View {
    public interface Sink {void axes(float x,float y);}
    private final Sink sink;
    private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
    private float x,y;
    public VirtualStick(Context context,Sink sink){super(context);this.sink=sink;setMinimumWidth(140);setMinimumHeight(140);}
    @Override protected void onDraw(Canvas canvas){float radius=Math.min(getWidth(),getHeight())*.45f;
        paint.setColor(0x80606090);canvas.drawCircle(getWidth()*.5f,getHeight()*.5f,radius,paint);
        paint.setColor(0xB0FFFFFF);canvas.drawCircle(getWidth()*.5f+x*radius,getHeight()*.5f-y*radius,radius*.3f,paint);}
    @Override public boolean onTouchEvent(MotionEvent event){
        if(event.getActionMasked()==MotionEvent.ACTION_UP||event.getActionMasked()==MotionEvent.ACTION_CANCEL){x=y=0;}
        else {float radius=Math.max(1,Math.min(getWidth(),getHeight())*.45f);x=(event.getX()-getWidth()*.5f)/radius;y=-(event.getY()-getHeight()*.5f)/radius;
            float magnitude=(float)Math.sqrt(x*x+y*y);if(magnitude>1){x/=magnitude;y/=magnitude;}if(magnitude<.15f)x=y=0;}
        sink.axes(x,y);invalidate();return true;
    }
}
