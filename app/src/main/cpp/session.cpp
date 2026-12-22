#include "session.h"

#include <android/log.h>
#include <android/native_window_jni.h>
#include <dlfcn.h>
#include <jni.h>
#include <pthread.h>
#include <signal.h>
#include <sys/eventfd.h>
#include <unistd.h>

#include "surfaces.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "BlenderSession", __VA_ARGS__)

namespace {

enum { CMD_INIT_WINDOW = 1, CMD_TERM_WINDOW = 2, CMD_SAVE_STATE = 12, CMD_DESTROY = 15 };

// Fields of GHOST_SystemAndroid and GHOST_WindowAndroid, as offsets into the objects.
constexpr int SYS_WINDOW_MANAGER = 0x20, WIN_NATIVE = 0x70;

struct WindowList {  // std::vector<GHOST_IWindow *>
  char **begin, **end, **capacity;
};

struct Engine {
  char *(*getSystem)();
  const WindowList *(*getWindows)(const void *);
  int (*invalidate)(void *);
  void *(*getMain)(const void *);
  void *(*getWindowManager)(const void *);
  void (*autosave)(void *main, void *windowManager, void *timer);
  void (*saveOnExit)(void *context);
} engine;

void (*processCmd)(App *, PollSource *);
void (*engineCmd)(App *, int32_t);
void (*leaving)();
bool started = false, parked = false;
ANativeWindow *lostWindow = nullptr;

// Second windows (Preferences, a render) whose surface came back. Filled by the UI thread.
struct Pair {
  ANativeWindow *old, *window;
};
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
Pair returned[16];
int returnedCount = 0, returnedFd = -1;

void *context(App *app) { return app->userData ? *app->userData : nullptr; }

void replaceWindow(ANativeWindow *old, ANativeWindow *window) {
  const bool ok = replaceSurface(old, window);
  char *system = engine.getSystem();
  if (!ok || !system) {
    LOG("window not restored");
    return;
  }
  const WindowList *windows = engine.getWindows(*reinterpret_cast<void **>(system + SYS_WINDOW_MANAGER));
  for (char **w = windows->begin; w != windows->end; w++) {
    auto **native = reinterpret_cast<ANativeWindow **>(*w + WIN_NATIVE);
    if (*native == old) {
      *native = window;  // The engine tells the main window from others by this.
    }
    engine.invalidate(*w);  // Draws all of it again.
  }
}

// A copy for File > Recover > Auto Save, in case Android ends the app while it is away.
void autosave(App *app) {
  void *C = context(app);
  void *main = C ? engine.getMain(C) : nullptr;
  void *windowManager = main ? engine.getWindowManager(C) : nullptr;
  if (windowManager) {
    engine.autosave(main, windowManager, nullptr);
  }
}

void onCmd(App *app, int32_t cmd) {
  switch (cmd) {
    case CMD_INIT_WINDOW:
      if (!started) {
        started = true;
        break;
      }
      if (lostWindow) {
        replaceWindow(lostWindow, app->window);
        lostWindow = nullptr;
        LOG("back");
      }
      return;
    case CMD_TERM_WINDOW:
      if (started && app->window) {
        leaving();
        lostWindow = app->window;
        detachSurface(lostWindow);
      }
      return;
    case CMD_SAVE_STATE:
      return;
    case CMD_DESTROY:
      if (started) {
        // Closed for good. What the engine did each time the app left the screen.
        LOG("closed");
        if (void *C = context(app)) {
          engine.saveOnExit(C);
        }
        kill(getpid(), SIGKILL);
        return;
      }
      break;
    default:
      break;
  }
  if (engineCmd) {
    engineCmd(app, cmd);
  }
}

// Without a window there is nothing to draw: wait here instead of using the battery.
void park(App *app) {
  parked = true;
  LOG("away");
  autosave(app);
  while (!app->window && !app->destroyRequested) {
    PollSource *source = nullptr;
    ALooper_pollOnce(-1, nullptr, nullptr, reinterpret_cast<void **>(&source));
    if (source) {
      source->process(app, source);
    }
  }
  parked = false;
}

void processCmdHook(App *app, PollSource *source) {
  if (app->onAppCmd != onCmd) {
    engineCmd = app->onAppCmd;
    app->onAppCmd = onCmd;
  }
  processCmd(app, source);
  if (!parked && lostWindow) {
    park(app);
  }
}

// Runs on the engine thread, inside its own event poll.
int onReturned(int fd, int, void *) {
  uint64_t count;
  if (read(fd, &count, sizeof(count)) == sizeof(count)) {
    Pair pairs[16];
    pthread_mutex_lock(&mutex);
    const int n = returnedCount;
    for (int i = 0; i < n; i++) {
      pairs[i] = returned[i];
    }
    returnedCount = 0;
    pthread_mutex_unlock(&mutex);
    for (int i = 0; i < n; i++) {
      replaceWindow(pairs[i].old, pairs[i].window);
    }
  }
  return 1;
}

// The engine keeps its own reference, so the address stays unique while it uses the window.
jlong nativeWindow(JNIEnv *env, jobject, jobject surface) {
  ANativeWindow *window = ANativeWindow_fromSurface(env, surface);
  if (window) {
    ANativeWindow_release(window);
  }
  return jlong(reinterpret_cast<intptr_t>(window));
}

void restoreWindow(JNIEnv *env, jobject, jlong old, jobject surface) {
  ANativeWindow *window = ANativeWindow_fromSurface(env, surface);  // Kept, as the engine does.
  if (!window) {
    return;
  }
  pthread_mutex_lock(&mutex);
  if (returnedCount < 16) {
    returned[returnedCount++] = {reinterpret_cast<ANativeWindow *>(intptr_t(old)), window};
  }
  pthread_mutex_unlock(&mutex);
  const uint64_t one = 1;
  if (write(returnedFd, &one, sizeof(one)) != sizeof(one)) {
    LOG("cannot wake the engine");
  }
}

template<typename T> bool find(void *lib, const char *name, T &out) {
  out = reinterpret_cast<T>(dlsym(lib, name));
  if (!out) {
    LOG("missing %s", name);
  }
  return out != nullptr;
}

}  // namespace

bool installSession(void *lib, App *app, void (*onLeave)()) {
  if (!app || !app->activity || app->activity->instance != app || app->cmdPollSource.app != app || !app->looper ||
      !find(lib, "_ZN13GHOST_ISystem9getSystemEv", engine.getSystem) ||
      !find(lib, "_ZNK19GHOST_WindowManager10getWindowsEv", engine.getWindows) ||
      !find(lib, "_ZN19GHOST_WindowAndroid10invalidateEv", engine.invalidate) ||
      !find(lib, "CTX_data_main", engine.getMain) || !find(lib, "CTX_wm_manager", engine.getWindowManager) ||
      !find(lib, "wm_autosave_timer", engine.autosave) ||
      !find(lib, "_Z23mainBlenderInitial_exitPv", engine.saveOnExit))
  {
    return false;
  }
  returnedFd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (returnedFd < 0 ||
      ALooper_addFd(app->looper, returnedFd, ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, onReturned, nullptr) != 1)
  {
    return false;
  }
  JNIEnv *env = app->activity->env;
  jclass cls = env->GetObjectClass(app->activity->clazz);
  const JNINativeMethod methods[] = {
      {"nativeWindow", "(Landroid/view/Surface;)J", reinterpret_cast<void *>(nativeWindow)},
      {"restoreWindow", "(JLandroid/view/Surface;)V", reinterpret_cast<void *>(restoreWindow)}};
  const bool ok = env->RegisterNatives(cls, methods, 2) == JNI_OK;
  env->DeleteLocalRef(cls);
  if (!ok) {
    env->ExceptionClear();
    return false;
  }
  leaving = onLeave;
  processCmd = app->cmdPollSource.process;
  // The UI thread has not sent any command yet, so the engine thread is not using this pointer.
  __atomic_store_n(&app->cmdPollSource.process, processCmdHook, __ATOMIC_RELEASE);
  return true;
}
