package org.nhlhitz2003.recomp;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.MotionEvent;
import android.view.View;

/* The controls on the screen: a stick on the left that starts where the thumb lands, the Xbox buttons on the right. */
class TouchPad extends View {
    /* name, SDL gamepad button (-1, -2: the triggers), place from the right or left edge and the bottom, size: in parts
     * of the screen's height */
    private static final class Key {
        final String name; final int button, colour; final float x, y, r; final boolean left;
        float cx, cy;
        boolean down;
        Key(String n, int b, int c, boolean l, float x, float y, float r) { name = n; button = b; colour = c; left = l; this.x = x; this.y = y; this.r = r; }
    }
    private final Key[] mKeys = {
        new Key("A", 0, 0xff58c35a, false, .30f, .16f, .085f), new Key("B", 1, 0xffe0524d, false, .14f, .32f, .085f),
        new Key("X", 2, 0xff4d8fe0, false, .46f, .32f, .085f), new Key("Y", 3, 0xffe8c64a, false, .30f, .48f, .085f),
        new Key("L", -1, 0xffd0d4da, true, .18f, .80f, .085f), new Key("R", -2, 0xffd0d4da, false, .18f, .80f, .085f),
        new Key("BACK", 4, 0xffd0d4da, true, .46f, .90f, .055f), new Key("START", 6, 0xffd0d4da, false, .46f, .90f, .055f),
        new Key("FIRE", 10, 0xffff8a1e, false, .12f, .57f, .070f), new Key("HELP", 9, 0xffd0d4da, true, .62f, .90f, .055f),
    };
    private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
    private int mStick = -1;                            /* the finger on the stick */
    private float mX0, mY0, mX, mY;
    private boolean mShown = true;

    TouchPad(Context c) { super(c); setFocusable(false); }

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
    }

    private void send() {
        int b = 0;
        float lt = 0, rt = 0;
        for (Key k : mKeys) if (k.down) { if (k.button >= 0) b |= 1 << k.button; else if (k.button == -1) lt = 1; else rt = 1; }
        GameActivity.nativeTouch(mShown, b, mX, mY, lt, rt);
    }

    @Override
    public boolean onTouchEvent(MotionEvent e) {
        int act = e.getActionMasked(), i = e.getActionIndex(), h = getHeight();
        if (!mShown) { if (act == MotionEvent.ACTION_DOWN) show(true); return true; }
        boolean up = act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL;
        if ((act == MotionEvent.ACTION_DOWN || act == MotionEvent.ACTION_POINTER_DOWN) && mStick < 0
                && e.getX(i) < getWidth() * .45f && e.getY(i) > h * .35f) {
            mStick = e.getPointerId(i); mX0 = e.getX(i); mY0 = e.getY(i);
        }
        if (up || act == MotionEvent.ACTION_POINTER_UP && e.getPointerId(i) == mStick) { mStick = -1; mX = mY = 0; }
        for (Key k : mKeys) {
            k.down = false;
            for (int p = 0; !up && p < e.getPointerCount(); p++) {
                if (e.getPointerId(p) == mStick || act == MotionEvent.ACTION_POINTER_UP && p == i) continue;
                float dx = e.getX(p) - k.cx, dy = e.getY(p) - k.cy, r = k.r * h * 1.2f;
                if (dx * dx + dy * dy < r * r) k.down = true;
            }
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
