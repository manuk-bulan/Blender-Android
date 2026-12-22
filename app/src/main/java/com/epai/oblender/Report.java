package com.epai.oblender;

import android.app.ActivityManager;
import android.app.ApplicationExitInfo;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.os.Build;
import android.util.Log;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.io.Writer;
import java.nio.charset.StandardCharsets;
import java.text.SimpleDateFormat;
import java.util.Arrays;
import java.util.Date;
import java.util.Locale;

/**
 * Writes Blender/Logs at every start: laporan-blender.txt about the phone and the previous run, and
 * a crash-*.txt copy if that run crashed. Nothing leaves the phone.
 */
final class Report {
    private static final String TAG = "Report";
    private static final int KEEP = 20;
    private static final long MAX_LOG = 200 * 1024;

    /** Returns whether the previous run crashed. Call before the engine starts. */
    static boolean write(Context context, File home, File temp, GpuInfo gpu) {
        File logs = new File(home, "Logs");
        logs.mkdirs();
        File[] blenderLogs = temp.listFiles((folder, name) -> name.endsWith(".crash.txt"));
        if (blenderLogs == null) {
            blenderLogs = new File[0];
        }
        boolean crashed = newCrash(context) || blenderLogs.length > 0;
        boolean saved = writeTo(new File(logs, "laporan-blender.txt"), context, temp, blenderLogs, gpu);
        if (crashed) {
            String time = new SimpleDateFormat("yyyyMMdd-HHmmss", Locale.ROOT).format(new Date());
            saved &= writeTo(new File(logs, "crash-" + time + ".txt"), context, temp, blenderLogs, gpu);
            removeOldest(logs);
        }
        if (saved) {
            for (File log : blenderLogs) {
                log.delete();  // Copied above.
            }
        }
        return crashed;
    }

    private static boolean newCrash(Context context) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
            return false;
        }
        ActivityManager manager = (ActivityManager) context.getSystemService(Context.ACTIVITY_SERVICE);
        SharedPreferences seen = context.getSharedPreferences("report", Context.MODE_PRIVATE);
        long last = seen.getLong("lastExit", 0);
        long newest = last;
        boolean crashed = false;
        for (ApplicationExitInfo exit : manager.getHistoricalProcessExitReasons(null, 0, 5)) {
            if (exit.getTimestamp() > last) {
                newest = Math.max(newest, exit.getTimestamp());
                int reason = exit.getReason();
                crashed |= reason == ApplicationExitInfo.REASON_CRASH
                        || reason == ApplicationExitInfo.REASON_CRASH_NATIVE
                        || reason == ApplicationExitInfo.REASON_ANR;
            }
        }
        seen.edit().putLong("lastExit", newest).apply();
        return crashed;
    }

    private static boolean writeTo(File file, Context context, File temp, File[] blenderLogs, GpuInfo gpu) {
        try (Writer out = new OutputStreamWriter(new FileOutputStream(file), StandardCharsets.UTF_8)) {
            ActivityManager manager = (ActivityManager) context.getSystemService(Context.ACTIVITY_SERVICE);
            ActivityManager.MemoryInfo memory = new ActivityManager.MemoryInfo();
            manager.getMemoryInfo(memory);
            PackageInfo app = context.getPackageManager().getPackageInfo(context.getPackageName(), 0);
            out.write("Blender Android " + app.versionName + ", dipasang " + new Date(app.lastUpdateTime) + "\n");
            out.write("Waktu: " + new Date() + "\n");
            out.write("HP: " + Build.MANUFACTURER + " " + Build.MODEL + ", Android " + Build.VERSION.RELEASE + "\n");
            out.write("RAM: " + (memory.totalMem >> 20) + " MB, bebas " + (memory.availMem >> 20) + " MB\n");
            out.write(gpu.summary() + "\n");
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                for (ApplicationExitInfo exit : manager.getHistoricalProcessExitReasons(null, 0, 3)) {
                    out.write("Tertutup " + new Date(exit.getTimestamp()) + ": alasan " + exit.getReason()
                            + ", status " + exit.getStatus() + ", " + exit.getDescription() + "\n");
                }
            }
            for (File log : blenderLogs) {
                copyEnd(log, out);
            }
            copyEnd(new File(temp, "error.log"), out);  // Python and add-on errors of the last run.
            out.write("\n--- Log Android ---\n");
            copyLogcat(out);
            return true;
        } catch (Exception e) {
            Log.w(TAG, "Cannot write " + file, e);
            return false;
        }
    }

    private static void copyEnd(File file, Writer out) throws IOException {
        if (!file.isFile()) {
            return;
        }
        out.write("\n--- " + file.getName() + " ---\n");
        try (FileInputStream in = new FileInputStream(file)) {
            in.getChannel().position(Math.max(0, file.length() - MAX_LOG));
            copy(new InputStreamReader(in, StandardCharsets.UTF_8), out);
        }
    }

    private static void copyLogcat(Writer out) throws IOException {
        // Android only returns this app's own lines.
        Process process = new ProcessBuilder("logcat", "-d", "-t", "3000", "-v", "time")
                .redirectErrorStream(true).start();
        try (InputStreamReader in = new InputStreamReader(process.getInputStream(), StandardCharsets.UTF_8)) {
            copy(in, out);
        } finally {
            process.destroy();
        }
    }

    private static void copy(InputStreamReader from, Writer out) throws IOException {
        BufferedReader in = new BufferedReader(from);
        String line;
        while ((line = in.readLine()) != null) {
            out.write(line);
            out.write('\n');
        }
    }

    private static void removeOldest(File logs) {
        File[] crashes = logs.listFiles((folder, name) -> name.matches("crash-\\d{8}-\\d{6}\\.txt"));
        if (crashes != null) {
            Arrays.sort(crashes);  // The name is the time.
            for (int i = 0; i < crashes.length - KEEP; i++) {
                crashes[i].delete();
            }
        }
    }
}
