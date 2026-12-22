package com.epai.oblender;

import android.content.Context;
import android.content.SharedPreferences;
import android.util.Log;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;

/** Finds out whether a newer version is released. The answer is kept for the next start. */
final class UpdateCheck {
    private static final String RELEASES = "https://github.com/manuk-bulan/Blender-Android/releases/";
    private static final int MAX_BYTES = 64 * 1024;
    private static final int MAX_NOTES = 12;

    static final class Update {
        final String version;
        final String notes;

        private Update(String version, String notes) {
            this.version = version;
            this.notes = notes;
        }

        /** Built here, so that the downloaded text cannot lead anywhere else. */
        String url() {
            return RELEASES + "download/v" + version + "/Blender-Android-v" + version + ".apk";
        }
    }

    private UpdateCheck() {
    }

    /** Asks GitHub without holding up the start; no network is not an error. */
    static Thread start(Context context) {
        Context app = context.getApplicationContext();
        Thread thread = new Thread(() -> {
            try {
                String text = read(RELEASES + "latest/download/update.json");
                parse(text);
                preferences(app).edit().putString("latest", text).apply();
            } catch (IOException | JSONException | RuntimeException e) {
                Log.i("UpdateCheck", "No answer: " + e);
            }
        }, "update");
        thread.start();
        return thread;
    }

    /** The newer version to offer, or null. */
    static Update pending(Context context) {
        SharedPreferences saved = preferences(context);
        try {
            Update update = parse(saved.getString("latest", "{}"));
            String current = context.getPackageManager().getPackageInfo(context.getPackageName(), 0).versionName;
            boolean offer = isNewer(update.version, current) && !update.version.equals(saved.getString("skipped", ""));
            return offer ? update : null;
        } catch (Exception e) {
            return null;
        }
    }

    static void skip(Context context, Update update) {
        preferences(context).edit().putString("skipped", update.version).apply();
    }

    private static SharedPreferences preferences(Context context) {
        return context.getSharedPreferences("update", Context.MODE_PRIVATE);
    }

    private static Update parse(String text) throws JSONException {
        JSONObject json = new JSONObject(text);
        String version = json.getString("version");
        if (!isVersion(version)) {
            throw new JSONException("version");
        }
        JSONArray list = json.getJSONArray("notes");
        StringBuilder notes = new StringBuilder();
        for (int i = 0; i < Math.min(list.length(), MAX_NOTES); i++) {
            notes.append(i == 0 ? "• " : "\n• ").append(list.getString(i));
        }
        return new Update(version, notes.toString());
    }

    static boolean isVersion(String text) {
        return text.matches("\\d{1,4}(\\.\\d{1,4}){1,3}");
    }

    static boolean isNewer(String version, String than) {
        String[] a = version.split("\\."), b = than.split("\\.");
        for (int i = 0; i < Math.max(a.length, b.length); i++) {
            int x = i < a.length ? Integer.parseInt(a[i]) : 0, y = i < b.length ? Integer.parseInt(b[i]) : 0;
            if (x != y) {
                return x > y;
            }
        }
        return false;
    }

    static String read(String address) throws IOException {
        HttpURLConnection connection = (HttpURLConnection) new URL(address).openConnection();
        connection.setConnectTimeout(5000);
        connection.setReadTimeout(5000);
        connection.setUseCaches(false);
        try {
            if (connection.getResponseCode() != 200) {
                throw new IOException("HTTP " + connection.getResponseCode());
            }
            ByteArrayOutputStream out = new ByteArrayOutputStream();
            try (InputStream in = connection.getInputStream()) {
                byte[] buffer = new byte[4096];
                for (int n; (n = in.read(buffer)) > 0; ) {
                    out.write(buffer, 0, n);
                    if (out.size() > MAX_BYTES) {
                        throw new IOException("too long");
                    }
                }
            }
            return new String(out.toByteArray(), StandardCharsets.UTF_8);
        } finally {
            connection.disconnect();
        }
    }
}
