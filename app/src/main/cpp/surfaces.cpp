#include "surfaces.h"

#include <GLES3/gl3.h>
#include <android/log.h>

#include "slots.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "BlenderSession", __VA_ARGS__)

namespace {

struct Surface {
  bool used;
  bool newlyMade;  // Its swap interval is not set yet.
  EGLDisplay display;
  EGLConfig config;
  ANativeWindow *window;
  EGLSurface real;     // EGL_NO_SURFACE while detached.
  EGLSurface stub;     // Made current while detached.
  EGLContext context;  // Was current when it was detached.
};
Surface surfaces[16];

Surface *find(EGLSurface handle) {
  for (Surface &s : surfaces) {
    if (handle == static_cast<EGLSurface>(&s)) {
      return s.used ? &s : nullptr;
    }
  }
  return nullptr;
}

EGLSurface actual(EGLSurface handle) {
  Surface *s = find(handle);
  if (!s) {
    return handle;
  }
  if (s->real != EGL_NO_SURFACE) {
    return s->real;
  }
  if (s->stub == EGL_NO_SURFACE) {
    const EGLint size[] = {EGL_WIDTH, 1, EGL_HEIGHT, 1, EGL_NONE};
    // Without one the context is made current with no surface at all.
    s->stub = eglCreatePbufferSurface(s->display, s->config, size);
  }
  return s->stub;
}

EGLSurface createWindowSurface(EGLDisplay display, EGLConfig config, ANativeWindow *window, const EGLint *attributes) {
  EGLSurface real = eglCreateWindowSurface(display, config, window, attributes);
  if (real != EGL_NO_SURFACE) {
    for (Surface &s : surfaces) {
      if (!s.used) {
        s = {true, false, display, config, window, real, EGL_NO_SURFACE, EGL_NO_CONTEXT};
        return &s;
      }
    }
  }
  return real;
}

// The 3D view is drawn in a context of its own, then shown by the context of the window. The GPU may
// do the second before the end of the first: names, statistics and gizmos, drawn last, were missing
// at random. The next context waits for the previous one, on the GPU only.
thread_local GLsync leftWork = nullptr;

void leaveContext(EGLContext next) {
  const EGLContext now = eglGetCurrentContext();
  if (now == EGL_NO_CONTEXT || now == next) {
    return;
  }
  if (leftWork) {
    glDeleteSync(leftWork);
  }
  leftWork = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
  if (leftWork) {
    glFlush();  // Otherwise the fence itself might never arrive.
  }
  else {
    glFinish();
  }
}

void enterContext() {
  if (leftWork) {
    glWaitSync(leftWork, 0, GL_TIMEOUT_IGNORED);
    glDeleteSync(leftWork);
    leftWork = nullptr;
  }
}

EGLBoolean makeCurrent(EGLDisplay display, EGLSurface draw, EGLSurface read, EGLContext context) {
  leaveContext(context);
  const EGLSurface realDraw = actual(draw);
  const EGLBoolean ok = eglMakeCurrent(display, realDraw, read == draw ? realDraw : actual(read), context);
  if (ok && context != EGL_NO_CONTEXT) {
    enterContext();
  }
  Surface *s = find(draw);
  if (ok && s && s->newlyMade && s->real != EGL_NO_SURFACE) {
    s->newlyMade = false;
    eglSwapInterval(display, 0);  // As the engine sets on every window it creates.
  }
  return ok;
}

EGLBoolean swapBuffers(EGLDisplay display, EGLSurface surface) {
  Surface *s = find(surface);
  return s && s->real == EGL_NO_SURFACE ? EGL_TRUE : eglSwapBuffers(display, s ? s->real : surface);
}

EGLBoolean destroySurface(EGLDisplay display, EGLSurface surface) {
  Surface *s = find(surface);
  if (!s) {
    return eglDestroySurface(display, surface);
  }
  EGLBoolean ok = EGL_TRUE;
  if (s->real != EGL_NO_SURFACE) {
    ok = eglDestroySurface(display, s->real);
  }
  if (s->stub != EGL_NO_SURFACE) {
    eglDestroySurface(display, s->stub);
  }
  *s = {};
  return ok;
}

// The engine saves the current surface and passes it to eglMakeCurrent() later.
EGLSurface getCurrentSurface(EGLint which) {
  const EGLSurface real = eglGetCurrentSurface(which);
  if (real != EGL_NO_SURFACE) {
    for (Surface &s : surfaces) {
      if (s.used && (s.real == real || s.stub == real)) {
        return &s;
      }
    }
  }
  return real;
}

void detach(Surface *s) {
  if (s->real == EGL_NO_SURFACE) {
    return;
  }
  const EGLSurface old = s->real;
  const bool current = eglGetCurrentSurface(EGL_DRAW) == old;
  s->context = current ? eglGetCurrentContext() : EGL_NO_CONTEXT;
  s->real = EGL_NO_SURFACE;
  if (current && !makeCurrent(s->display, s, s, s->context)) {
    eglMakeCurrent(s->display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  }
  eglDestroySurface(s->display, old);
}

Surface *ofWindow(ANativeWindow *window) {
  for (Surface &s : surfaces) {
    if (s.used && s.window == window) {
      return &s;
    }
  }
  return nullptr;
}

}  // namespace

void installSurfaces(void *lib) {
  setEpoxy(lib, "eglCreateWindowSurface", reinterpret_cast<void *>(createWindowSurface));
  setEpoxy(lib, "eglMakeCurrent", reinterpret_cast<void *>(makeCurrent));
  setEpoxy(lib, "eglSwapBuffers", reinterpret_cast<void *>(swapBuffers));
  setEpoxy(lib, "eglDestroySurface", reinterpret_cast<void *>(destroySurface));
  setEpoxy(lib, "eglGetCurrentSurface", reinterpret_cast<void *>(getCurrentSurface));
}

void detachSurface(ANativeWindow *window) {
  if (Surface *s = ofWindow(window)) {
    detach(s);
  }
}

bool replaceSurface(ANativeWindow *old, ANativeWindow *window) {
  Surface *s = ofWindow(old);
  if (!s) {
    return false;
  }
  detach(s);
  s->real = eglCreateWindowSurface(s->display, s->config, window, nullptr);
  if (s->real == EGL_NO_SURFACE) {
    LOG("no surface for the new window: 0x%x", eglGetError());
    return false;
  }
  s->window = window;
  s->newlyMade = true;
  // Still current, or nothing is: go on where it was. Otherwise the engine does so when it draws.
  const EGLContext now = eglGetCurrentContext();
  if (s->context != EGL_NO_CONTEXT &&
      (now == EGL_NO_CONTEXT || (now == s->context && eglGetCurrentSurface(EGL_DRAW) == s->stub)))
  {
    makeCurrent(s->display, s, s, s->context);
  }
  s->context = EGL_NO_CONTEXT;
  return true;
}
