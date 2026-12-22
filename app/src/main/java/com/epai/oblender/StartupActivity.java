package com.epai.oblender;

import android.Manifest;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.Settings;
import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;
import android.util.Log;
import android.widget.TextView;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.appcompat.app.AlertDialog;
import androidx.appcompat.app.AppCompatActivity;
import androidx.core.app.ActivityCompat;
import androidx.core.content.ContextCompat;

import com.epai.oblfiles.FileUtils;
import com.epai.oblfiles.InstallOBLFiles;

import java.io.File;
import java.io.FileDescriptor;

/** Checks the device, asks for storage access, unpacks Blender's files, then starts the engine. */
public class StartupActivity extends AppCompatActivity {
    private static final String TAG = "StartupActivity";
    private static final int REQUEST_STORAGE = 1000;
    private static final long UPDATE_WAIT_MS = 1500;
    private static final long INSTALL_BYTES = 400L * 1024 * 1024;

    static boolean isEngineStarted() {
        return sEngineStarted;
    }

    /** Stays true as long as this process lives. */
    private static boolean sEngineStarted = false;
    private GpuInfo mGpu;
    private Thread mUpdateCheck;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (OBLNativeActivity.isRunning()) {
            finish();  // Blender is right below: go back to it.
            return;
        }
        ScreenUtils.fullScreen(getWindow());
        setContentView(R.layout.activity_startup);
        Splash.fillVersion(getWindow().getDecorView());

        mUpdateCheck = UpdateCheck.start(this);
        mGpu = GpuInfo.probe();
        if (mGpu.support == GpuInfo.Support.NONE) {
            showError(getString(R.string.error_gles, mGpu.summary()));
        } else if (mGpu.support == GpuInfo.Support.PARTIAL) {
            new AlertDialog.Builder(this)
                    .setTitle(R.string.app_name)
                    .setMessage(getString(R.string.gles_partial, mGpu.summary()))
                    .setCancelable(false)
                    .setPositiveButton(R.string.try_anyway, (dialog, which) -> begin())
                    .setNegativeButton(R.string.close, (dialog, which) -> finish())
                    .show();
        } else {
            begin();
        }
    }

    private void begin() {
        if (hasStorageAccess()) {
            install();
        } else {
            askStorageAccess();
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            ScreenUtils.fullScreen(getWindow());  // Dialogs bring the system bars back.
        }
    }

    private boolean hasStorageAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            return Environment.isExternalStorageManager();
        }
        return ContextCompat.checkSelfPermission(this, Manifest.permission.WRITE_EXTERNAL_STORAGE)
                == PackageManager.PERMISSION_GRANTED;
    }

    private void askStorageAccess() {
        new AlertDialog.Builder(this)
                .setTitle(R.string.storage_title)
                .setMessage(R.string.storage_message)
                .setCancelable(false)
                .setPositiveButton(R.string.storage_allow, (dialog, which) -> openStorageSettings())
                .setNegativeButton(R.string.storage_skip, (dialog, which) -> install())
                .show();
    }

    private void openStorageSettings() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) {
            ActivityCompat.requestPermissions(this,
                    new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE}, REQUEST_STORAGE);
            return;
        }
        try {
            startActivityForResult(new Intent(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                    Uri.parse("package:" + getPackageName())), REQUEST_STORAGE);
        } catch (ActivityNotFoundException e) {
            try {
                startActivityForResult(new Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION), REQUEST_STORAGE);
            } catch (ActivityNotFoundException e2) {
                install();
            }
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, @Nullable Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQUEST_STORAGE) {
            install();
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, @NonNull String[] permissions, @NonNull int[] results) {
        super.onRequestPermissionsResult(requestCode, permissions, results);
        if (requestCode == REQUEST_STORAGE) {
            install();
        }
    }

    private void install() {
        boolean first = !InstallOBLFiles.isInstalled(this);
        if (first && getFilesDir().getUsableSpace() < INSTALL_BYTES) {
            showError(getString(R.string.error_space));
            return;
        }
        ((TextView) findViewById(R.id.status)).setText(first ? R.string.installing : R.string.splash_loading);
        new Thread(() -> {
            try {
                InstallOBLFiles.OBLFilePath paths = new InstallOBLFiles().installOBLFiles(getApplicationContext());
                File addons = new File(paths.mStringHomePath, "Addons");
                File temp = new File(getFilesDir(), "tmp");
                temp.mkdirs();
                boolean crashed = false;
                if (!sEngineStarted) {
                    crashed = Report.write(getApplicationContext(), new File(paths.mStringHomePath), temp, mGpu);
                    removeOldSessions(temp);
                    keepErrors(new File(temp, "error.log"));
                }
                // Read by the engine and by scripts/modules/addon_utils.py.
                Os.setenv("TMPDIR", temp.getPath(), true);
                Os.setenv("TMP", temp.getPath(), true);
                Os.setenv("BLENDER_ANDROID_ADDONS", addons.getPath(), true);
                Os.setenv("BLENDER_ANDROID_INSTALL_ID", InstallOBLFiles.installId(this), true);
                Os.unsetenv("BLENDER_ANDROID_SAFE_MODE");
                String[] installed = addons.list((folder, name) -> !name.equals("__pycache__"));
                // After an update the add-ons start turned off anyway.
                boolean ask = crashed && !first && installed != null && installed.length > 0;
                mUpdateCheck.join(UPDATE_WAIT_MS);  // A later answer is used at the next start.
                runOnUiThread(() -> offerUpdate(() -> {
                    if (ask) {
                        askSafeMode(paths);
                    } else {
                        startEngine(paths);
                    }
                }));
            } catch (Exception e) {
                Log.e(TAG, "Install failed", e);
                runOnUiThread(() -> showError(getString(R.string.error_install, e.getMessage())));
            }
        }, "install").start();
    }

    private void offerUpdate(Runnable next) {
        if (isFinishing() || isDestroyed()) {
            return;
        }
        UpdateCheck.Update update = UpdateCheck.pending(this);
        if (update == null) {
            next.run();
            return;
        }
        new AlertDialog.Builder(this)
                .setTitle(getString(R.string.update_title, update.version))
                .setMessage(getString(R.string.update_message, update.notes))
                .setCancelable(false)
                .setPositiveButton(R.string.update_download, (dialog, which) -> {
                    try {
                        startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(update.url())));
                        finish();
                    } catch (ActivityNotFoundException e) {
                        next.run();  // No browser.
                    }
                })
                .setNegativeButton(R.string.update_later, (dialog, which) -> next.run())
                .setNeutralButton(R.string.update_skip, (dialog, which) -> {
                    UpdateCheck.skip(this, update);
                    next.run();
                })
                .show();
    }

    private void askSafeMode(InstallOBLFiles.OBLFilePath paths) {
        if (isFinishing() || isDestroyed()) {
            return;
        }
        new AlertDialog.Builder(this)
                .setTitle(R.string.crash_title)
                .setMessage(R.string.crash_message)
                .setCancelable(false)
                .setPositiveButton(R.string.crash_normal, (dialog, which) -> startEngine(paths))
                .setNegativeButton(R.string.crash_safe, (dialog, which) -> {
                    try {
                        Os.setenv("BLENDER_ANDROID_SAFE_MODE", "1", true);
                    } catch (ErrnoException e) {
                        Log.w(TAG, "Cannot turn off add-ons", e);
                    }
                    startEngine(paths);
                })
                .show();
    }

    /** Android discards what programs print, which is where Python reports add-on errors. */
    private static void keepErrors(File file) {
        try {
            FileDescriptor log = Os.open(file.getPath(),
                    OsConstants.O_WRONLY | OsConstants.O_CREAT | OsConstants.O_TRUNC | OsConstants.O_APPEND, 0600);
            Os.dup2(log, OsConstants.STDOUT_FILENO);
            Os.dup2(log, OsConstants.STDERR_FILENO);
            Os.close(log);
        } catch (ErrnoException e) {
            Log.w(TAG, "Cannot keep the error output", e);
        }
    }

    /** Blender removes its session folder on exit, but not after a crash. */
    private static void removeOldSessions(File temp) {
        File[] sessions = temp.listFiles((folder, name) -> name.matches("blender_\\w{6}"));
        if (sessions != null) {
            for (File session : sessions) {
                FileUtils.deleteDirWihtFile(session);
            }
        }
    }

    private void startEngine(InstallOBLFiles.OBLFilePath paths) {
        if (isFinishing() || isDestroyed()) {
            return;
        }
        Intent intent = new Intent(this, OBLNativeActivity.class);
        intent.putExtra("HomePath", paths.mStringHomePath);
        intent.putExtra("ConfigPath", paths.mStringConfigPath);
        sEngineStarted = true;
        startActivity(intent);
        finish();
        overridePendingTransition(0, 0);  // The next activity shows the same screen.
    }

    private void showError(String message) {
        if (isFinishing() || isDestroyed()) {
            return;
        }
        new AlertDialog.Builder(this)
                .setTitle(R.string.app_name)
                .setMessage(message)
                .setCancelable(false)
                .setPositiveButton(R.string.close, (dialog, which) -> finish())
                .show();
    }
}
