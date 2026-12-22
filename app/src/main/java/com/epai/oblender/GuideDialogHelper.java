package com.epai.oblender;

import android.app.Activity;

/**
 * Called by name from libblender.so (v0.0.5) when the engine starts loading and when it is done.
 * The class is missing from the published source, so this is a replacement.
 */
public final class GuideDialogHelper {
    private GuideDialogHelper() {
    }

    /** May be called from the engine thread. */
    public static void showGuideDialogIfNeeded(final Activity activity, final boolean isFinishInitial) {
        activity.runOnUiThread(() -> {
            if (isFinishInitial) {
                Splash.engineReady();
            } else {
                Splash.show(activity);
            }
        });
    }
}
