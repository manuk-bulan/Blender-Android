package com.epai.oblender;

import android.app.Activity;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.PixelFormat;
import android.util.Log;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;

/** Mouse pointer drawn over the engine's window. It never takes touches itself. */
final class TouchCursor {
    private final Activity mActivity;
    private final Runnable mUpdate = this::update;
    private View mView;
    private WindowManager.LayoutParams mParams;
    private int mX, mY;
    private boolean mVisible, mPending;

    TouchCursor(Activity activity) {
        mActivity = activity;
    }

    /** Called from the engine thread. */
    synchronized void set(int x, int y, boolean visible) {
        mX = x;
        mY = y;
        mVisible = visible;
        if (!mPending) {
            mPending = true;
            mActivity.runOnUiThread(mUpdate);
        }
    }

    private void update() {
        int x, y;
        boolean visible;
        synchronized (this) {
            mPending = false;
            x = mX;
            y = mY;
            visible = mVisible;
        }
        if (mActivity.isFinishing() || mActivity.isDestroyed()) {
            return;
        }
        try {
            if (mView == null) {
                if (!visible || mActivity.getWindow().getDecorView().getWindowToken() == null) {
                    return;
                }
                int size = Math.round(26 * mActivity.getResources().getDisplayMetrics().density);
                mParams = new WindowManager.LayoutParams(size, size,
                        WindowManager.LayoutParams.TYPE_APPLICATION_SUB_PANEL,
                        WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                                | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
                                | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS,
                        PixelFormat.TRANSLUCENT);
                mParams.gravity = Gravity.TOP | Gravity.LEFT;
                mParams.x = x;
                mParams.y = y;
                View view = new Arrow(mActivity);
                mActivity.getWindowManager().addView(view, mParams);
                mView = view;
                return;
            }
            mView.setVisibility(visible ? View.VISIBLE : View.INVISIBLE);
            if (visible && (mParams.x != x || mParams.y != y)) {
                mParams.x = x;
                mParams.y = y;
                mActivity.getWindowManager().updateViewLayout(mView, mParams);
            }
        } catch (RuntimeException e) {
            Log.w("TouchCursor", "Cannot show the pointer", e);
        }
    }

    void remove() {
        if (mView != null) {
            mActivity.getWindowManager().removeViewImmediate(mView);
            mView = null;
        }
    }

    private static final class Arrow extends View {
        private final Paint mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path mPath = new Path();

        Arrow(Context context) {
            super(context);
            // The tip is the exact position, at the window's top left corner.
            float d = context.getResources().getDisplayMetrics().density;
            float[] p = {0, 0, 0, 17, 4, 13.2f, 7, 20, 10, 18.7f, 7.1f, 12, 12.5f, 12};
            mPath.moveTo(p[0], p[1]);
            for (int i = 2; i < p.length; i += 2) {
                mPath.lineTo(p[i] * d, p[i + 1] * d);
            }
            mPath.close();
            mPaint.setStrokeWidth(1.6f * d);
            mPaint.setStrokeJoin(Paint.Join.ROUND);
        }

        @Override
        protected void onDraw(Canvas canvas) {
            mPaint.setStyle(Paint.Style.FILL);
            mPaint.setColor(Color.WHITE);
            canvas.drawPath(mPath, mPaint);
            mPaint.setStyle(Paint.Style.STROKE);
            mPaint.setColor(Color.BLACK);
            canvas.drawPath(mPath, mPaint);
        }
    }
}
