package org.nebby.android;
public final class NativeBridge {
    static { System.loadLibrary("nebby_android_runtime"); }
    public static native String identify(String path);
    public static native void input(int buttons,float x,float y,int touch);
    public static native void pause(int paused);
    public static native void stop();
    public static native void surface(int ready);
    public static native int mapTouch(float x,float y,float width,float height);
}
