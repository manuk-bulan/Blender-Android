package com.epai.oblender;

import android.app.ActivityManager;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.widget.Toast;

/** Tells the user to save while the phone is running out of memory, before Android ends the app. */
final class MemoryWatch {
    private static final long INTERVAL_MS = 3000;

    /** Decides when to warn. Free of Android, so that it can be tested on a PC. */
    static final class Rule {
        static final long REPEAT_MS = 120_000;
        private int low = 0;
        private boolean warned = false;
        private long lastWarning = 0;

        /** @param threshold the free memory below which Android itself starts to end apps */
        boolean shouldWarn(long free, long threshold, long nowMs) {
            if (free >= threshold / 4 * 5) {
                low = 0;
                return false;
            }
            // Twice in a row: a short dip is not worth a message.
            if (++low < 2 || (warned && nowMs - lastWarning < REPEAT_MS)) {
                return false;
            }
            warned = true;
            lastWarning = nowMs;
            return true;
        }
    }

    private final Context context;
    private final Handler handler = new Handler(Looper.getMainLooper());
    private final Runnable check = this::check;
    private final Rule rule = new Rule();

    MemoryWatch(Context context) {
        this.context = context;
    }

    /** While Blender is on the screen. */
    void start() {
        stop();
        handler.postDelayed(check, INTERVAL_MS);
    }

    void stop() {
        handler.removeCallbacks(check);
    }

    private void check() {
        handler.postDelayed(check, INTERVAL_MS);
        try {
            ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
            ((ActivityManager) context.getSystemService(Context.ACTIVITY_SERVICE)).getMemoryInfo(memory);
            if (rule.shouldWarn(memory.availMem, memory.threshold, android.os.SystemClock.elapsedRealtime())) {
                Log.w("MemoryWatch", "Low memory: " + (memory.availMem >> 20) + " MB free, limit "
                        + (memory.threshold >> 20) + " MB");
                // A toast takes neither touches nor the focus away from Blender.
                Toast.makeText(context, R.string.low_memory, Toast.LENGTH_LONG).show();
            }
        } catch (RuntimeException e) {
            Log.w("MemoryWatch", "Cannot read the free memory", e);
        }
    }
}
