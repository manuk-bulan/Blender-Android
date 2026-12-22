package com.epai.oblender;

import android.app.Activity;
import android.app.Dialog;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.View;
import android.view.Window;
import android.view.WindowManager;
import android.widget.TextView;

/**
 * Keeps the start screen of StartupActivity on top of the engine's activity until Blender can be
 * used, so that starting looks like one step.
 */
final class Splash {
    /** Lets Blender draw its first frame underneath. */
    private static final long HIDE_DELAY_MS = 500;
    /** Never leave the user stuck behind it. */
    private static final long TIMEOUT_MS = 60_000;

    private static final Handler HANDLER = new Handler(Looper.getMainLooper());
    private static Dialog sDialog;
    private static boolean sReady = false;

    private Splash() {
    }

    static void fillVersion(View root) {
        Context context = root.getContext();
        try {
            ((TextView) root.findViewById(R.id.app_version)).setText(context.getString(R.string.splash_app,
                    context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName));
        } catch (PackageManager.NameNotFoundException e) {
            Log.w("Splash", "No version", e);
        }
    }

    /** Main thread only. Does nothing if the engine already runs in this process. */
    static void show(Activity activity) {
        if (sReady || sDialog != null || activity.isFinishing() || activity.isDestroyed()) {
            return;
        }
        Dialog dialog = new Dialog(activity, R.style.Theme_OBlender_Fullscreen);
        dialog.requestWindowFeature(Window.FEATURE_NO_TITLE);
        dialog.setContentView(R.layout.activity_startup);
        dialog.setCanceledOnTouchOutside(false);
        Window window = dialog.getWindow();
        window.setLayout(WindowManager.LayoutParams.MATCH_PARENT, WindowManager.LayoutParams.MATCH_PARENT);
        window.setWindowAnimations(0);
        ScreenUtils.fullScreen(window);
        fillVersion(window.getDecorView());
        dialog.show();
        sDialog = dialog;
        HANDLER.postDelayed(Splash::hide, TIMEOUT_MS);
    }

    static void engineReady() {
        sReady = true;
        HANDLER.postDelayed(Splash::hide, HIDE_DELAY_MS);
    }

    /** Main thread only; also call when the activity is destroyed. */
    static void hide() {
        HANDLER.removeCallbacksAndMessages(null);
        Dialog dialog = sDialog;
        sDialog = null;
        if (dialog != null && dialog.isShowing()) {
            try {
                dialog.dismiss();
            } catch (IllegalArgumentException e) {
                Log.w("Splash", "Window already gone", e);
            }
        }
    }
}
