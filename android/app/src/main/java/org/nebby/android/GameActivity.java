package org.nebby.android;
import org.libsdl.app.SDLActivity;
import android.os.Bundle;
import android.view.*;
import android.widget.*;
import org.json.JSONObject;
import java.io.File;

/** SDL owns the Vulkan Surface lifecycle; native guest execution stays in-process. */
public final class GameActivity extends SDLActivity {
    private int held,touch,circleKeys;
    private float stickX,stickY;
    @Override protected org.libsdl.app.SDLSurface createSDLSurface(android.content.Context context){return new MoonSurface(context,value->{touch=value;publish();});}
    @Override protected String[] getLibraries(){return new String[]{"SDL2","moon_triaevum_frontend_native","nebby_android_runtime"};}
    @Override protected String[] getArguments(){try{
        JSONObject entry=new JSONObject(getIntent().getStringExtra("game"));
        File saves=new File(getFilesDir(),"saves/"+entry.getString("title_id")+"/default");saves.mkdirs();
        return new String[]{entry.getString("game_path"),saves.getAbsolutePath(),getApplicationInfo().nativeLibraryDir,Integer.toString(getIntent().getIntExtra("render_scale",1))};
    }catch(Exception e){return new String[0];}}
    @Override protected void onCreate(Bundle state){super.onCreate(state);getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        FrameLayout layer=new FrameLayout(this);
        addContentView(layer,new ViewGroup.LayoutParams(-1,-1));
        LinearLayout left=new LinearLayout(this);left.setOrientation(LinearLayout.VERTICAL);
        FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(-2,-2,Gravity.LEFT|Gravity.BOTTOM);layer.addView(left,lp);
        VirtualStick stick=new VirtualStick(this,(x,y)->{stickX=x;stickY=y;publish();});left.addView(stick,new LinearLayout.LayoutParams(140,140));
        control(left,"↑",64);LinearLayout row=new LinearLayout(this);left.addView(row);control(row,"←",32);control(row,"↓",128);control(row,"→",16);
        control(left,"L",512);control(left,"Select",4);
        LinearLayout right=new LinearLayout(this);right.setOrientation(LinearLayout.VERTICAL);
        layer.addView(right,new FrameLayout.LayoutParams(-2,-2,Gravity.RIGHT|Gravity.BOTTOM));
        control(right,"X",1024);LinearLayout face=new LinearLayout(this);right.addView(face);control(face,"Y",2048);control(face,"B",2);control(face,"A",1);
        control(right,"R",256);control(right,"Start",8);
    }
    private void publish(){NativeBridge.input(held,stickX,stickY,touch);}
    private void control(LinearLayout row,String label,int mask){Button b=new Button(this);b.setText(label);b.setAlpha(.65f);
        b.setOnTouchListener((view,event)->{int action=event.getActionMasked();if(action==MotionEvent.ACTION_DOWN){held|=mask;publish();}
            else if(action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_CANCEL){held&=~mask;publish();}return true;});row.addView(b);}
    @Override public boolean dispatchGenericMotionEvent(MotionEvent e){if((e.getSource()&InputDevice.SOURCE_JOYSTICK)!=0){
        float x=e.getAxisValue(MotionEvent.AXIS_X),y=-e.getAxisValue(MotionEvent.AXIS_Y);
        float hx=e.getAxisValue(MotionEvent.AXIS_HAT_X),hy=e.getAxisValue(MotionEvent.AXIS_HAT_Y);
        held&=~(16|32|64|128);if(hx>.5f)held|=16;if(hx<-.5f)held|=32;if(hy<-.5f)held|=64;if(hy>.5f)held|=128;
        stickX=Math.abs(x)<.15f?0:x;stickY=Math.abs(y)<.15f?0:y;publish();return true;}return super.dispatchGenericMotionEvent(e);}
    private int key(int k){switch(k){case KeyEvent.KEYCODE_BUTTON_A:case KeyEvent.KEYCODE_X:return 1;case KeyEvent.KEYCODE_BUTTON_B:case KeyEvent.KEYCODE_Z:return 2;
        case KeyEvent.KEYCODE_BUTTON_X:case KeyEvent.KEYCODE_S:return 1024;case KeyEvent.KEYCODE_BUTTON_Y:case KeyEvent.KEYCODE_A:return 2048;
        case KeyEvent.KEYCODE_DPAD_UP:return 64;case KeyEvent.KEYCODE_DPAD_DOWN:return 128;case KeyEvent.KEYCODE_DPAD_LEFT:return 32;case KeyEvent.KEYCODE_DPAD_RIGHT:return 16;
        case KeyEvent.KEYCODE_BUTTON_L1:case KeyEvent.KEYCODE_Q:return 512;case KeyEvent.KEYCODE_BUTTON_R1:case KeyEvent.KEYCODE_E:return 256;
        case KeyEvent.KEYCODE_BUTTON_START:case KeyEvent.KEYCODE_ENTER:return 8;case KeyEvent.KEYCODE_BUTTON_SELECT:case KeyEvent.KEYCODE_DEL:return 4;default:return 0;}}
    @Override public boolean dispatchKeyEvent(KeyEvent e){
        int circle=0;switch(e.getKeyCode()){case KeyEvent.KEYCODE_I:circle=1;break;case KeyEvent.KEYCODE_K:circle=2;break;case KeyEvent.KEYCODE_J:circle=4;break;case KeyEvent.KEYCODE_L:circle=8;break;}
        if(circle!=0){if(e.getAction()==KeyEvent.ACTION_DOWN)circleKeys|=circle;else circleKeys&=~circle;
            stickX=((circleKeys&8)!=0?1:0)-((circleKeys&4)!=0?1:0);stickY=((circleKeys&1)!=0?1:0)-((circleKeys&2)!=0?1:0);publish();return true;}
        int bit=key(e.getKeyCode());if(bit!=0){if(e.getAction()==KeyEvent.ACTION_DOWN)held|=bit;else held&=~bit;publish();return true;}return super.dispatchKeyEvent(e);
    }
    @Override protected void onPause(){held=touch=circleKeys=0;stickX=stickY=0;NativeBridge.pause(1);super.onPause();}
    @Override protected void onResume(){super.onResume();NativeBridge.pause(0);}
    @Override protected void onDestroy(){NativeBridge.stop();super.onDestroy();}
    @Override public void onBackPressed(){NativeBridge.stop();finish();}
}
