package com.epai.oblender;

import android.content.Context;
import android.os.Build;
import android.os.Environment;
import android.os.storage.StorageManager;
import android.os.storage.StorageVolume;

import java.io.File;
import java.util.LinkedHashMap;
import java.util.Locale;
import java.util.Map;

/** The storages a person knows: Internal, SD Card, and External for USB drives. */
final class StorageList {
    /** One "name\tpath\n" per storage, internal first. */
    static String read(Context context) {
        StorageManager manager = (StorageManager) context.getSystemService(Context.STORAGE_SERVICE);
        Map<String, String> found = new LinkedHashMap<>();
        found.put("Internal", Environment.getExternalStorageDirectory().getPath());
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            for (StorageVolume volume : manager.getStorageVolumes()) {
                add(context, found, volume, volume.getDirectory());
            }
        } else {
            for (File own : context.getExternalFilesDirs(null)) {
                int end = own == null ? -1 : own.getPath().indexOf("/Android/");
                if (end > 0) {
                    add(context, found, manager.getStorageVolume(own), new File(own.getPath().substring(0, end)));
                }
            }
        }
        StringBuilder list = new StringBuilder();
        for (Map.Entry<String, String> storage : found.entrySet()) {
            list.append(storage.getKey()).append('\t').append(storage.getValue()).append("/\n");
        }
        return list.toString();
    }

    private static void add(Context context, Map<String, String> found, StorageVolume volume, File folder) {
        // No folder: the storage is not mounted.
        if (volume == null || folder == null || volume.isPrimary()) {
            return;
        }
        String description = String.valueOf(volume.getDescription(context)).toUpperCase(Locale.ROOT);
        String name = description.contains("USB") ? "External" : "SD Card";
        String unique = name;
        for (int i = 2; found.containsKey(unique); i++) {
            unique = name + " " + i;
        }
        found.put(unique, folder.getPath());
    }
}
