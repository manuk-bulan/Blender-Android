package com.epai.oblender;

import android.app.ActivityManager;
import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.widget.Toast;

import java.io.File;
import java.io.FileWriter;
import java.io.IOException;
import java.util.Date;
import java.util.function.LongSupplier;

/** Tells the user to save while the phone is running out of memory, before Android ends the app. */
final class MemoryWatch {
    private static final long INTERVAL_MS = 3000;
    private static final long LOG_STEP = 64 << 20, MAX_LOG = 256 << 10;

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
    private final LongSupplier cache;
    private File log;
    private long loggedCache = 0;

    MemoryWatch(Context context, LongSupplier cache) {
        this.context = context;
        this.cache = cache;
    }

    /** Notes the use of the cache here, so that it can be read even when Android ended the app. */
    void logTo(File file) {
        log = file;
    }

    private void checkCache(long free) {
        long used;
        try {
            used = cache.getAsLong();
        } catch (UnsatisfiedLinkError e) {
            return;  // The touch layer could not set it up.
        }
        if (Math.abs(used - loggedCache) < LOG_STEP && (used != 0 || loggedCache == 0)) {
            return;
        }
        if (loggedCache == 0) {
            Toast.makeText(context, R.string.cache_used, Toast.LENGTH_LONG).show();
        }
        loggedCache = used;
        String line = new Date() + ": cache " + (used >> 20) + " MB, RAM bebas " + (free >> 20) + " MB\n";
        Log.i("MemoryWatch", line);
        File file = log;
        if (file == null) {
            return;
        }
        new Thread(() -> {
            synchronized (MemoryWatch.class) {
                file.getParentFile().mkdirs();
                try (FileWriter out = new FileWriter(file, file.length() < MAX_LOG)) {
                    out.write(line);
                } catch (IOException e) {
                    Log.w("MemoryWatch", "Cannot write " + file, e);
                }
            }
        }, "cache-log").start();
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
            checkCache(memory.availMem);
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
