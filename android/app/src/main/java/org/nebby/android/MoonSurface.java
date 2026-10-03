package org.nebby.android;
import android.content.Context;
import android.view.MotionEvent;
import org.libsdl.app.SDLSurface;

/** Uses the renderer's shared transform; there is no independent Java layout guess. */
public final class MoonSurface extends SDLSurface {
    public interface TouchSink {void setTouch(int packed);}
    private final TouchSink sink;
    public MoonSurface(Context context,TouchSink sink){super(context);this.sink=sink;}
    @Override public void surfaceChanged(android.view.SurfaceHolder holder,int format,int width,int height){super.surfaceChanged(holder,format,width,height);NativeBridge.surface(mIsSurfaceReady?1:0);}
    @Override public void surfaceDestroyed(android.view.SurfaceHolder holder){NativeBridge.surface(0);sink.setTouch(0);super.surfaceDestroyed(holder);}
    @Override public boolean onTouch(android.view.View view,MotionEvent e){
        int action=e.getActionMasked();
        if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_CANCEL){sink.setTouch(0);return true;}
        sink.setTouch(NativeBridge.mapTouch(e.getX(),e.getY(),getWidth(),getHeight()));
        return true;
    }
}
