package com.epai.oblfiles;

import android.content.Context;
import android.content.pm.PackageManager;
import android.content.res.AssetManager;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

/** Copies Blender's data files out of the APK. Call from a background thread. */
public class InstallOBLFiles {
    private static final String[] USER_FOLDERS = {
            "examples", "Addons", "Logs", "Desktop", "Documents", "Downloads", "Music", "Pictures", "Videos"
    };
    private static final String[] DATA_FOLDERS = {"python", "4.0", "scripts", "usd"};
    /** Written last, so an interrupted copy is repeated on the next start. */
    private static final String MARKER = "installed.txt";

    private static final Object LOCK = new Object();

    public static class OBLFilePath {
        public String mStringHomePath;
        public String mStringConfigPath;
    }

    public static boolean isInstalled(Context context) {
        File marker = new File(context.getFilesDir(), MARKER);
        try (InputStream in = new FileInputStream(marker)) {
            byte[] bytes = new byte[(int) marker.length()];
            int read = in.read(bytes);
            return read > 0 && new String(bytes, 0, read, StandardCharsets.UTF_8).equals(installId(context));
        } catch (IOException e) {
            return false;
        }
    }

    public OBLFilePath installOBLFiles(Context context) throws IOException {
        synchronized (LOCK) {
            OBLFilePath paths = new OBLFilePath();
            File home = homeFolder(context);
            for (String folder : USER_FOLDERS) {
                new File(home, folder).mkdirs();
            }
            paths.mStringHomePath = home.getAbsolutePath() + File.separator;

            File data = context.getFilesDir();
            paths.mStringConfigPath = data.getAbsolutePath() + File.separator;
            if (!isInstalled(context)) {
                for (String folder : DATA_FOLDERS) {
                    copy(context.getAssets(), folder, new File(data, folder));
                }
                try (OutputStream out = new FileOutputStream(new File(data, MARKER))) {
                    out.write(installId(context).getBytes(StandardCharsets.UTF_8));
                }
            }
            return paths;
        }
    }

    /** Changes with every install or update of the app. */
    public static String installId(Context context) {
        try {
            return String.valueOf(context.getPackageManager()
                    .getPackageInfo(context.getPackageName(), 0).lastUpdateTime);
        } catch (PackageManager.NameNotFoundException e) {
            return "";
        }
    }

    private static File homeFolder(Context context) {
        String shared = FileUtils.getExternStorageDir(context, "");
        if (shared != null) {
            File folder = new File(shared);
            if (folder.isDirectory() && folder.canWrite()) {
                return folder;
            }
        }
        // No storage permission: use the app's own folder.
        File own = context.getExternalFilesDir(null);
        return own != null ? own : context.getFilesDir();
    }

    /** Overwrites files that come with the app and leaves the user's own files alone. */
    private static void copy(AssetManager assets, String from, File to) throws IOException {
        String[] children = assets.list(from);
        if (children != null && children.length > 0) {
            if (!to.isDirectory() && !to.mkdirs()) {
                throw new IOException("Cannot create " + to);
            }
            for (String child : children) {
                copy(assets, from + "/" + child, new File(to, child));
            }
            return;
        }
        byte[] buffer = new byte[64 * 1024];
        try (InputStream in = assets.open(from); OutputStream out = new FileOutputStream(to)) {
            int count;
            while ((count = in.read(buffer)) != -1) {
                out.write(buffer, 0, count);
            }
        }
    }
}
