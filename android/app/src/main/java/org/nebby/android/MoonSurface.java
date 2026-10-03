package org.nebby.android;
import android.content.Context;
import android.view.MotionEvent;
import org.libsdl.app.SDLSurface;

/** Matches the native FitScreenSurface lower half, preserving black-bar rejection. */
public final class MoonSurface extends SDLSurface {
    public interface TouchSink {void setTouch(int packed);}
    private final TouchSink sink;
    public MoonSurface(Context context,TouchSink sink){super(context);this.sink=sink;}
    @Override public void surfaceChanged(android.view.SurfaceHolder holder,int format,int width,int height){super.surfaceChanged(holder,format,width,height);NativeBridge.surface(mIsSurfaceReady?1:0);}
    @Override public void surfaceDestroyed(android.view.SurfaceHolder holder){NativeBridge.surface(0);sink.setTouch(0);super.surfaceDestroyed(holder);}
    @Override public boolean onTouch(android.view.View view,MotionEvent e){
        int action=e.getActionMasked();
        if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_CANCEL){sink.setTouch(0);return true;}
        float width=getWidth(),height=getHeight()*.5f;
        float scale=Math.min(width/320f,height/240f),rw=320*scale,rh=240*scale;
        float left=(width-rw)*.5f,top=getHeight()*.5f+(height-rh)*.5f;
        float x=e.getX(),y=e.getY();
        if(scale>0&&x>=left&&x<left+rw&&y>=top&&y<top+rh){
            int gx=Math.min(319,(int)((x-left)/scale)),gy=Math.min(239,(int)((y-top)/scale));
            sink.setTouch(0x80000000|(gy<<16)|gx);
        }else sink.setTouch(0);
        return true;
    }
}
