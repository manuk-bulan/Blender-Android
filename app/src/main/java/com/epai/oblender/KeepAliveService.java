package com.epai.oblender;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Intent;
import android.os.IBinder;
import android.util.Log;

import androidx.annotation.Nullable;

/** Runs while Blender is off the screen, so that Android ends other apps first when memory is short. */
public class KeepAliveService extends Service {
    private static final String CHANNEL = "session";

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        try {
            getSystemService(NotificationManager.class).createNotificationChannel(new NotificationChannel(
                    CHANNEL, getString(R.string.keep_channel), NotificationManager.IMPORTANCE_LOW));
            Notification.Builder builder = new Notification.Builder(this, CHANNEL)
                    .setSmallIcon(R.drawable.ic_session)
                    .setContentTitle(getString(R.string.keep_title))
                    .setContentText(getString(R.string.keep_text))
                    .setShowWhen(false);
            Intent open = getPackageManager().getLaunchIntentForPackage(getPackageName());
            if (open != null) {
                builder.setContentIntent(PendingIntent.getActivity(this, 0, open, PendingIntent.FLAG_IMMUTABLE));
            }
            startForeground(1, builder.build());
        } catch (RuntimeException e) {
            Log.w("KeepAliveService", "Not kept in the foreground", e);
            stopSelf();
        }
        return START_NOT_STICKY;
    }

    @Nullable
    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
