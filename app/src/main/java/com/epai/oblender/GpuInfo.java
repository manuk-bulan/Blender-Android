package com.epai.oblender;

import android.opengl.EGL14;
import android.opengl.EGLConfig;
import android.opengl.EGLContext;
import android.opengl.EGLDisplay;
import android.opengl.EGLSurface;
import android.opengl.GLES20;
import android.util.Log;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** Asks the GPU driver itself what it supports; the version a phone declares can be too low. */
final class GpuInfo {
    enum Support {FULL, PARTIAL, NONE}

    private static final int EGL_CONTEXT_MAJOR_VERSION = 0x3098;
    private static final int EGL_CONTEXT_MINOR_VERSION = 0x30FB;
    private static final int EGL_OPENGL_ES3_BIT = 0x40;
    /** What the engine uses from 3.2; each may come as EXT or OES. */
    private static final String[] NEEDED = {
            "geometry_shader", "shader_io_blocks", "texture_buffer", "texture_cube_map_array", "gpu_shader5"
    };

    /** Stays FULL if the check itself fails, so that a failed check never blocks the app. */
    Support support = Support.FULL;
    String renderer = "?", version = "?";
    final List<String> missing = new ArrayList<>();

    static GpuInfo probe() {
        GpuInfo info = new GpuInfo();
        try {
            info.read();
        } catch (RuntimeException e) {
            Log.w("GpuInfo", "GPU check failed", e);
        }
        return info;
    }

    String summary() {
        return "GPU: " + renderer + "\nVersi: " + version
                + (missing.isEmpty() ? "" : "\nTidak ada: " + String.join(", ", missing));
    }

    private void read() {
        EGLDisplay display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY);
        int[] number = new int[2];
        if (!EGL14.eglInitialize(display, number, 0, number, 1)) {
            return;
        }
        EGLConfig[] configs = new EGLConfig[1];
        int[] attributes = {EGL14.EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT, EGL14.EGL_NONE};
        if (!EGL14.eglChooseConfig(display, attributes, 0, configs, 0, 1, number, 0) || number[0] == 0) {
            return;
        }
        EGLContext context = EGL14.EGL_NO_CONTEXT;
        for (int minor = 2; minor >= 0 && EGL14.EGL_NO_CONTEXT.equals(context); minor--) {
            context = EGL14.eglCreateContext(display, configs[0], EGL14.EGL_NO_CONTEXT, new int[]{
                    EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, minor, EGL14.EGL_NONE}, 0);
        }
        if (EGL14.EGL_NO_CONTEXT.equals(context)) {
            return;
        }
        EGLSurface surface = EGL14.eglCreatePbufferSurface(display, configs[0],
                new int[]{EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE}, 0);
        if (EGL14.eglMakeCurrent(display, surface, surface, context)) {
            renderer = String.valueOf(GLES20.glGetString(GLES20.GL_RENDERER));
            version = String.valueOf(GLES20.glGetString(GLES20.GL_VERSION));
            judge(String.valueOf(GLES20.glGetString(GLES20.GL_EXTENSIONS)));
            EGL14.eglMakeCurrent(display, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT);
        }
        EGL14.eglDestroySurface(display, surface);
        EGL14.eglDestroyContext(display, context);
    }

    private void judge(String extensions) {
        Matcher match = Pattern.compile("OpenGL ES (\\d+)\\.(\\d+)").matcher(version);
        if (!match.find()) {
            return;
        }
        int number = Integer.parseInt(match.group(1)) * 10 + Integer.parseInt(match.group(2));
        if (number >= 32) {
            return;
        }
        List<String> available = Arrays.asList(extensions.split("\\s+"));
        for (String name : NEEDED) {
            if (!available.contains("GL_EXT_" + name) && !available.contains("GL_OES_" + name)) {
                missing.add(name);
            }
        }
        support = number < 31 ? Support.NONE : missing.isEmpty() ? Support.FULL : Support.PARTIAL;
    }
}
