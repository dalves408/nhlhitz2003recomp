package org.nhlhitz2003.recomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.view.InputDevice;
import android.view.MotionEvent;
import android.view.View;

/* The controls on the screen: a stick on the left that starts where the thumb lands, the Xbox buttons on the right. */
class TouchPad extends View {
    /* name, SDL gamepad button (-1, -2: the triggers), place from the right or left edge and the bottom, size: in parts
     * of the screen's height. Clear of the score panels in the upper corners and the turbo meters in the lower ones */
    private static final class Key {
        final String name; final int button, colour; final float x, y, r; final boolean left;
        float cx, cy;
        boolean down;
        Key(String n, int b, int c, boolean l, float x, float y, float r) { name = n; button = b; colour = c; left = l; this.x = x; this.y = y; this.r = r; }
    }
    private final Key[] mKeys = {
        new Key("A", 0, 0xff58c35a, false, .30f, .215f, .085f), new Key("B", 1, 0xffe0524d, false, .14f, .36f, .085f),
        new Key("X", 2, 0xff4d8fe0, false, .46f, .36f, .085f), new Key("Y", 3, 0xffe8c64a, false, .30f, .505f, .085f),
        new Key("L", -1, 0xffd0d4da, true, .21f, .725f, .085f), new Key("R", -2, 0xffd0d4da, false, .21f, .725f, .085f),
        new Key("BACK", 4, 0xffd0d4da, true, .46f, .90f, .055f), new Key("START", 6, 0xffd0d4da, false, .46f, .90f, .055f),
        new Key("FIRE", 10, 0xffff8a1e, false, .11f, .555f, .070f), new Key("HELP", 9, 0xffd0d4da, true, .62f, .90f, .055f),
    };
    private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int mStick = -1;                            /* the finger on the stick */
    private float mX0, mY0, mX, mY;
    private boolean mShown = true;

    /* HELP is for the menus: away from when a match loads until it is paused or over */
    private final long[] mSince = new long[32];
    private long mFirst;
    private int mHeld;                                  /* the buttons the game was last told of */
    private final Runnable mAgain = new Runnable() { @Override public void run() { send(); } };
    private boolean mPlaying;
    private long mStart;                                /* when START was touched last */
    private final Runnable mWatch = new Runnable() {
        @Override public void run() {
            int m = GameActivity.nativeMatch();
            long now = android.os.SystemClock.uptimeMillis();
            boolean p = m == 2 || m == 1 && mStart == 0;
            if (m != 1 && now - mStart > 1000) mStart = 0;
            if (p != mPlaying) { mPlaying = p; invalidate(); }
            postDelayed(this, 250);
        }
    };

    TouchPad(Context c) { super(c); setFocusable(false); }

    private boolean away(Key k) { return mPlaying && k.button == 9; }
    @Override protected void onAttachedToWindow() { super.onAttachedToWindow(); postDelayed(mWatch, 250); }
    @Override protected void onDetachedFromWindow() { removeCallbacks(mWatch); super.onDetachedFromWindow(); }

    /* The gear opens the settings. With a controller in use it is all there is, for four seconds after a touch */
    private static final float GEAR_X = .40f, GEAR_Y = .745f, GEAR_R = .055f;
    private final Path mGear = new Path();
    private float mGearX, mGearY;
    private boolean mGearDown, mPeek;
    private int mController = -1;
    private final Runnable mUnpeek = new Runnable() { @Override public void run() { mPeek = mGearDown = false; invalidate(); } };

    void controller(int device) { mController = device; show(false); }

    private boolean gear(MotionEvent e, int act, int i) {
        float dx = e.getX(i) - mGearX, dy = e.getY(i) - mGearY, r = GEAR_R * getHeight() * 1.35f;
        if (act != MotionEvent.ACTION_DOWN && act != MotionEvent.ACTION_POINTER_DOWN || dx * dx + dy * dy >= r * r) return false;
        mGearDown = true;
        GameActivity.settings();
        return true;
    }

    private void drawGear(Canvas c) {
        float q = GEAR_R * getHeight();
        mPaint.setStyle(Paint.Style.FILL);
        mPaint.setColor(mGearDown ? 0xaad0d4da : 0x44101418);
        c.drawCircle(mGearX, mGearY, q, mPaint);
        mPaint.setStyle(Paint.Style.STROKE);
        mPaint.setStrokeWidth(getHeight() * .006f);
        mPaint.setColor(0x99d0d4da);
        c.drawCircle(mGearX, mGearY, q, mPaint);
        mPaint.setStyle(Paint.Style.FILL);
        mPaint.setColor(0xccffffff);
        c.drawPath(mGear, mPaint);
    }

    void show(boolean on) {
        if (on == mShown) return;
        mShown = on;
        mStick = -1;
        mX = mY = 0;
        for (Key k : mKeys) k.down = false;
        send();
        invalidate();
    }

    @Override
    protected void onSizeChanged(int w, int h, int ow, int oh) {
        for (Key k : mKeys) { k.cx = k.left ? k.x * h : w - k.x * h; k.cy = h - k.y * h; }
        mGearX = w - GEAR_X * h; mGearY = h - GEAR_Y * h;
        mGear.reset();
        mGear.setFillType(Path.FillType.EVEN_ODD);
        for (int i = 0; i < 32; i++) {          /* eight teeth of four points */
            double a = Math.PI * 2 * (i / 4 + new double[] {-.30, -.19, .19, .30}[i % 4]) / 8;
            float r = GEAR_R * h * (i % 4 == 1 || i % 4 == 2 ? .66f : .49f);
            float x = mGearX + r * (float) Math.cos(a), y = mGearY + r * (float) Math.sin(a);
            if (i == 0) mGear.moveTo(x, y); else mGear.lineTo(x, y);
        }
        mGear.close();
        mGear.addCircle(mGearX, mGearY, GEAR_R * h * .21f, Path.Direction.CW);
    }

    private void send() {
        int b = 0;
        float lt = 0, rt = 0;
        for (Key k : mKeys) if (k.down) { if (k.button >= 0) b |= 1 << k.button; else if (k.button == -1) lt = 1; else rt = 1; }
        /* A press lasts long enough for the game to see it, and the first one until it has found this new controller. */
        long now = android.os.SystemClock.uptimeMillis();
        if (mShown && mFirst == 0 && b != 0) mFirst = now;
        if (!mShown) { mFirst = 0; mHeld = 0; }
        int fresh = b & ~mHeld;
        for (int i = 0; i < 32; i++) {
            if ((fresh >> i & 1) != 0) mSince[i] = now;
            else if (mShown && (mHeld >> i & 1) != 0 && (b >> i & 1) == 0
                    && now - mSince[i] < (mSince[i] == mFirst ? 600 : 50)) b |= 1 << i;
        }
        mHeld = b;
        removeCallbacks(mAgain);
        for (Key k : mKeys) if (k.button >= 0 && !k.down && (b >> k.button & 1) != 0) { postDelayed(mAgain, 16); break; }
        GameActivity.nativeTouch(mShown, b, mX, mY, lt, rt);
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int act = e.getActionMasked(), i = e.getActionIndex(), h = getHeight();
        boolean up = act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL;
        if (up) mGearDown = false;
        if (!mShown) {
            if (act == MotionEvent.ACTION_DOWN) {
                if (InputDevice.getDevice(mController) == null) { mPeek = false; show(true); return true; }
                if (mPeek) gear(e, act, i);
                mPeek = true;
            }
            removeCallbacks(mUnpeek);
            postDelayed(mUnpeek, 4000);
            invalidate();
            return true;
        }
        if (gear(e, act, i)) { invalidate(); return true; }
        if ((act == MotionEvent.ACTION_DOWN || act == MotionEvent.ACTION_POINTER_DOWN) && mStick < 0
                && e.getX(i) < getWidth() * .45f && e.getY(i) > h * .35f) {
            mStick = e.getPointerId(i); mX0 = e.getX(i); mY0 = e.getY(i);
        }
        if (up || act == MotionEvent.ACTION_POINTER_UP && e.getPointerId(i) == mStick) { mStick = -1; mX = mY = 0; }
        for (Key k : mKeys) {
            k.down = false;
            if (away(k)) continue;
            for (int p = 0; !up && p < e.getPointerCount(); p++) {
                if (e.getPointerId(p) == mStick || act == MotionEvent.ACTION_POINTER_UP && p == i) continue;
                float dx = e.getX(p) - k.cx, dy = e.getY(p) - k.cy, r = k.r * h * 1.2f;
                if (dx * dx + dy * dy < r * r) k.down = true;
            }
            if (k.down && k.button == 6) mStart = android.os.SystemClock.uptimeMillis();
        }
        int s = mStick >= 0 ? e.findPointerIndex(mStick) : -1;
        if (s >= 0) {
            float r = h * .13f, dx = (e.getX(s) - mX0) / r, dy = (e.getY(s) - mY0) / r, n = (float) Math.hypot(dx, dy);
            mX = n > 1 ? dx / n : dx; mY = n > 1 ? dy / n : dy;
        }
        send();
        invalidate();
        return true;
    }

    @Override
    protected void onDraw(Canvas c) {
        if (mShown || mPeek) drawGear(c);
        if (!mShown) return;
        int h = getHeight();
        float r = h * .13f, x = mStick >= 0 ? mX0 : h * .30f, y = mStick >= 0 ? mY0 : h * .72f;
        mPaint.setStyle(Paint.Style.STROKE);
        mPaint.setStrokeWidth(h * .006f);
        mPaint.setColor(0x66ffffff);
        c.drawCircle(x, y, r, mPaint);
        mPaint.setStyle(Paint.Style.FILL);
        mPaint.setColor(0x55ffffff);
        c.drawCircle(x + mX * r, y + mY * r, r * .5f, mPaint);
        mPaint.setTextAlign(Paint.Align.CENTER);
        for (Key k : mKeys) {
            if (away(k)) continue;
            float q = k.r * h;
            mPaint.setColor(k.down ? k.colour & 0xffffff | 0xaa000000 : 0x44101418);
            c.drawCircle(k.cx, k.cy, q, mPaint);
            mPaint.setStyle(Paint.Style.STROKE);
            mPaint.setColor(k.colour & 0xffffff | 0x99000000);
            c.drawCircle(k.cx, k.cy, q, mPaint);
            mPaint.setStyle(Paint.Style.FILL);
            mPaint.setColor(0xccffffff);
            mPaint.setTextSize(k.name.length() > 1 ? q * .55f : q);
            c.drawText(k.name, k.cx, k.cy - (mPaint.ascent() + mPaint.descent()) / 2, mPaint);
        }
    }
}
