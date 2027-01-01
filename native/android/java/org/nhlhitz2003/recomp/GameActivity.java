package org.nhlhitz2003.recomp;

import android.content.Context;
import android.content.Intent;
import android.net.wifi.WifiManager;
import android.os.Bundle;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.ViewGroup;
import android.view.WindowManager;
import org.libsdl.app.SDLActivity;
import org.libsdl.app.SDLSurface;

/* The game's window: SDL's activity running libmain.so (android/src/app.c calls again()). */
public class GameActivity extends SDLActivity {
    private WifiManager.MulticastLock mMulticast;
    private TouchPad mPad;

    static native int nativeMatch();
    static native void nativeTouch(boolean on, int buttons, float lx, float ly, float lt, float rt);

    @Override
    protected String[] getLibraries() { return new String[] {"SDL3", "main"}; }

    /* SDL's surface without the accelerometer, which would only wake the app all the time */
    private static class Surface extends SDLSurface {
        Surface(Context c) { super(c); }
        @Override protected void enableSensor(int type, boolean enabled) { }
    }

    @Override
    protected SDLSurface createSDLSurface(Context c) { return new Surface(c); }

    @Override
    protected void onCreate(Bundle state) {
        WindowManager.LayoutParams lp = getWindow().getAttributes();
        lp.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        getWindow().setAttributes(lp);
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        /* else Android paints the hidden navigation bar's place black, over the controls */
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_DRAWS_SYSTEM_BAR_BACKGROUNDS);
        getWindow().setNavigationBarColor(0);
        if (mBrokenLibraries) return;
        screen60();
        if (mSurface != null) mSurface.setDefaultFocusHighlightEnabled(false);
        if (getPackageManager().hasSystemFeature("android.hardware.touchscreen")) {
            mPad = new TouchPad(this);
            mLayout.addView(mPad, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT,
                ViewGroup.LayoutParams.MATCH_PARENT));
        }
        WifiManager w = (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        if (w != null) {        /* the local network's games are found by broadcast */
            mMulticast = w.createMulticastLock("nhlhitz2003");
            mMulticast.acquire();
        }
    }

    @Override
    protected void onDestroy() {
        if (mMulticast != null && mMulticast.isHeld()) mMulticast.release();
        super.onDestroy();
    }

    /* The game makes at most 60 pictures a second: a faster screen only costs power. */
    private void screen60() {
        Display d = getWindowManager().getDefaultDisplay();
        Display.Mode now = d.getMode();
        WindowManager.LayoutParams lp = getWindow().getAttributes();
        for (Display.Mode m : d.getSupportedModes())
            if (m.getPhysicalWidth() == now.getPhysicalWidth() && m.getPhysicalHeight() == now.getPhysicalHeight()
                    && Math.abs(m.getRefreshRate() - 60) < 0.6f)
                lp.preferredDisplayModeId = m.getModeId();
        getWindow().setAttributes(lp);
    }

    /* A connected controller takes the controls off the screen; a touch then shows the settings' gear for a while. */
    private void padUsed(int source, int device) {
        InputDevice d = InputDevice.getDevice(device);
        if (mPad != null && d != null && !d.isVirtual() && (source & InputDevice.SOURCE_GAMEPAD) == InputDevice.SOURCE_GAMEPAD)
            mPad.controller(device);
    }

    @Override
    public boolean dispatchKeyEvent(KeyEvent e) {
        padUsed(e.getSource(), e.getDeviceId());
        return super.dispatchKeyEvent(e);
    }

    @Override
    public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if ((e.getSource() & InputDevice.SOURCE_JOYSTICK) == InputDevice.SOURCE_JOYSTICK
                && (Math.abs(e.getX()) > 0.5f || Math.abs(e.getY()) > 0.5f)) padUsed(InputDevice.SOURCE_GAMEPAD, e.getDeviceId());
        return super.dispatchGenericMotionEvent(e);
    }

    /* The settings open and close as with the device's Back button. */
    static void settings() {
        onNativeKeyDown(KeyEvent.KEYCODE_BACK);
        onNativeKeyUp(KeyEvent.KEYCODE_BACK);
    }

    /* native: this app again, once this process has ended (it ends itself) */
    void again() {
        startActivity(new Intent(this, RestartActivity.class).putExtra("pid", android.os.Process.myPid())
            .addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_NO_ANIMATION));
    }
}
