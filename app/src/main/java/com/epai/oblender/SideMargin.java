package com.epai.oblender;

import android.app.Activity;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.os.Build;
import android.util.Log;
import android.view.DisplayCutout;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowManager;

/**
 * Keeps the right edge free, like the camera side on the left, so that the phone's back, home and
 * recent buttons do not cover Blender. The engine sizes itself by the activity's content view.
 */
final class SideMargin {
    private final Activity mActivity;
    private View mStrip;
    private int mWidth = -1;

    SideMargin(Activity activity) {
        mActivity = activity;
    }

    /** Call in onCreate, so that the engine starts with the right size. */
    void apply() {
        View decor = mActivity.getWindow().getDecorView();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            // The engine may read its size before the first insets arrive.
            update(mActivity.getWindowManager().getCurrentWindowMetrics().getWindowInsets());
        }
        decor.setOnApplyWindowInsetsListener((view, insets) -> {
            update(insets);
            return view.onApplyWindowInsets(insets);
        });
    }

    private void update(WindowInsets insets) {
        DisplayCutout cutout = insets.getDisplayCutout();
        if (cutout == null && Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
            // The system may already have moved the window away from the camera.
            cutout = mActivity.getWindowManager().getDefaultDisplay().getCutout();
        }
        int left = cutout == null ? 0 : cutout.getSafeInsetLeft();
        int right = cutout == null ? 0 : cutout.getSafeInsetRight();
        int buttons = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R
                ? insets.getInsetsIgnoringVisibility(WindowInsets.Type.navigationBars()).right
                : insets.getStableInsetRight();
        int width = Math.max(0, Math.max(left, buttons) - right);
        if (width == mWidth) {
            return;
        }
        mWidth = width;
        mActivity.findViewById(android.R.id.content).setPadding(0, 0, width, 0);
        mActivity.getWindow().getDecorView().post(this::cover);
    }

    /** The engine never draws there, so without this the strip could flicker. */
    private void cover() {
        View decor = mActivity.getWindow().getDecorView();
        if (mActivity.isFinishing() || mActivity.isDestroyed()) {
            return;
        }
        if (decor.getWindowToken() == null) {
            decor.postDelayed(this::cover, 50);
            return;
        }
        remove();
        if (mWidth == 0) {
            return;
        }
        WindowManager.LayoutParams params = new WindowManager.LayoutParams(
                mWidth, WindowManager.LayoutParams.MATCH_PARENT,
                WindowManager.LayoutParams.TYPE_APPLICATION_PANEL,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCHABLE
                        | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
                        | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS,
                PixelFormat.OPAQUE);
        params.gravity = Gravity.TOP | Gravity.RIGHT;
        View strip = new View(mActivity);
        strip.setBackgroundColor(Color.BLACK);
        try {
            mActivity.getWindowManager().addView(strip, params);
            mStrip = strip;
        } catch (RuntimeException e) {
            Log.w("SideMargin", "Cannot cover the margin", e);
        }
    }

    void remove() {
        if (mStrip != null) {
            mActivity.getWindowManager().removeViewImmediate(mStrip);
            mStrip = null;
        }
    }
}
