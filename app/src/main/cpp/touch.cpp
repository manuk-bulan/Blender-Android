// Entry point of OBLNativeActivity. Starts libblender.so's own activity code, then puts a
// touchpad layer in front of its input handler. Everything engine-specific was read from the
// libblender.so of release v0.0.5; if anything does not match, the layer stays off and the
// engine's original touch handling is used.
#include <android/input.h>
#include <android/log.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <dlfcn.h>
#include <jni.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include "app.h"
#include "gestures.h"
#include "gles31.h"
#include "memory.h"
#include "savepath.h"
#include "session.h"
#include "surfaces.h"
#include "threadpool.h"
#include "volumes.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "BlenderTouch", __VA_ARGS__)

namespace {

// GHOST_System fields, as offsets into the object.
constexpr int SYS_WINDOW_MANAGER = 0x20, SYS_X = 0x60, SYS_Y = 0x64;

// GHOST_Event and its cursor, button and wheel payloads.
struct Event {
  const void *vtable;
  int32_t type;
  uint64_t time;
  void *window;
  void *data;
  union {
    struct { int32_t x, y, tablet; float pressure, xtilt, ytilt; } cursor;
    struct { int32_t button, tablet; float pressure, xtilt, ytilt; } button;
    struct { int32_t z; } wheel;
  };
};
static_assert(offsetof(Event, cursor) == 0x28 && sizeof(Event) == 0x40);
enum { EVENT_MOVE = 1, EVENT_DOWN = 2, EVENT_UP = 3, EVENT_WHEEL = 4 };

struct Engine {
  void *(*getSystem)();
  void *(*getActiveWindow)(const void *);
  uint64_t (*getMilliSeconds)(const void *);
  void (*getDisplaySize)(const void *, uint32_t &, uint32_t &);
  int (*pushEvent)(void *, void *);
  void *(*alloc)(size_t);
  const char *vtCursor, *vtButton, *vtWheel;
} engine;

void (*processInput)(App *, PollSource *);
int32_t (*engineInput)(App *, AInputEvent *);
App *app;
Gestures gestures;
int timerFd = -1;
bool mouseMode = true, started = false, cornerTouch = false;
int leftAs = BTN_LEFT;       // The panel's MMB/RMB keys change what a tap presses.
int32_t sentX = -1, sentY = -1;

// Three-finger tap detection while the engine handles touch itself.
long long directDown = 0;
int directFingers = 0;
bool directMoved = false;
Pointer directStart[3];

// Java side.
JavaVM *vm;
jobject activityObject;
jmethodID onCursor, onMode;
bool uiChanged = false, modeChanged = false, cursorVisible = false;

char *ghostSystem() { return static_cast<char *>(engine.getSystem()); }

void push(int type, const char *vtable, size_t size, const Event &payload) {
  char *system = ghostSystem();
  void *window = system ? engine.getActiveWindow(*reinterpret_cast<void **>(system + SYS_WINDOW_MANAGER)) : nullptr;
  if (!window) {
    return;
  }
  auto *event = static_cast<Event *>(engine.alloc(size));
  memcpy(static_cast<void *>(event), &payload, size);
  event->vtable = vtable + 16;
  event->type = type;
  event->time = engine.getMilliSeconds(system);
  event->window = window;
  event->data = &event->cursor;
  engine.pushEvent(system, event);
}

void sendMove(void *, float x, float y) {
  char *system = ghostSystem();
  if (!system) {
    return;
  }
  sentX = int32_t(x);
  sentY = int32_t(y);
  // The engine reads a negative position as "no cursor".
  *reinterpret_cast<int32_t *>(system + SYS_X) = sentX < 0 ? 0 : sentX;
  *reinterpret_cast<int32_t *>(system + SYS_Y) = sentY < 0 ? 0 : sentY;
  Event e{};
  e.cursor = {sentX, sentY, 0, 1.0f, 0.0f, 0.0f};
  push(EVENT_MOVE, engine.vtCursor, 0x40, e);
  uiChanged = true;
}

void sendButton(void *, int button, bool down) {
  if (button == BTN_LEFT) {
    if (down) {
      leftAs = app->getAsyncKeyState(3) ? BTN_MIDDLE : app->getAsyncKeyState(4) ? BTN_RIGHT : BTN_LEFT;
    }
    button = leftAs;
  }
  if (down) {
    sendMove(nullptr, gestures.cx, gestures.cy);
  }
  Event e{};
  e.button = {button, 0, 1.0f, 0.0f, 0.0f};
  push(down ? EVENT_DOWN : EVENT_UP, engine.vtButton, 0x40, e);
  if (!down && leftAs != BTN_LEFT) {
    app->setValue(leftAs == BTN_MIDDLE ? 3 : 4, 0);  // One use, as in the original app.
    leftAs = BTN_LEFT;
  }
}

void sendWheel(void *, int steps) {
  Event e{};
  e.wheel.z = steps;
  push(EVENT_WHEEL, engine.vtWheel, 0x30, e);
}

void setTimer(void *, int ms) {
  itimerspec t{};
  t.it_value.tv_nsec = ms * 1000000L;
  timerfd_settime(timerFd, 0, &t, nullptr);
}

void toggleMode(void *) {
  mouseMode = !mouseMode;
  modeChanged = uiChanged = true;
}

// Runs on the engine thread, inside its own event poll.
int onTimerFd(int fd, int, void *) {
  uint64_t count;
  if (read(fd, &count, sizeof(count)) == sizeof(count)) {
    gestures.onTimer();
  }
  return 1;
}

void syncCursor() {
  char *system = ghostSystem();
  uint32_t w = 0, h = 0;
  engine.getDisplaySize(system, w, h);
  if (w && h) {
    gestures.width = float(w);
    gestures.height = float(h);
  }
  if (!started) {
    started = true;
    gestures.cx = gestures.width * 0.5f;
    gestures.cy = gestures.height * 0.5f;
    return;
  }
  // Follow the pen, a mouse, or the engine itself moving the cursor.
  const int32_t x = *reinterpret_cast<int32_t *>(system + SYS_X), y = *reinterpret_cast<int32_t *>(system + SYS_Y);
  if (!gestures.buttonHeld() && x >= 0 && y >= 0 && (x != sentX || y != sentY)) {
    gestures.cx = float(x);
    gestures.cy = float(y);
  }
}

int readPointers(const AInputEvent *event, Pointer *p, int skip) {
  int n = 0;
  const int count = int(AMotionEvent_getPointerCount(event));
  for (int i = 0; i < count; i++) {
    if (i != skip) {
      if (n < 3) {
        p[n] = {AMotionEvent_getPointerId(event, i), AMotionEvent_getX(event, i), AMotionEvent_getY(event, i)};
      }
      n++;
    }
  }
  return n;
}

void watchDirect(int action, const Pointer *p, int n, long long ms) {
  if (action == AMOTION_EVENT_ACTION_DOWN) {
    directDown = ms;
    directFingers = 1;
    directMoved = false;
  }
  else if (action == AMOTION_EVENT_ACTION_POINTER_DOWN) {
    directFingers = n;
    for (int i = 0; n == 3 && i < 3; i++) {
      directStart[i] = p[i];
    }
  }
  else if (action == AMOTION_EVENT_ACTION_MOVE && n == 3 && directFingers == 3) {
    for (int i = 0; i < 3; i++) {
      const float dx = p[i].x - directStart[i].x, dy = p[i].y - directStart[i].y;
      directMoved |= dx * dx + dy * dy > 144.0f * gestures.dp * gestures.dp;
    }
  }
  else if (action == AMOTION_EVENT_ACTION_UP) {
    if (directFingers == 3 && !directMoved && ms - directDown <= 400) {
      toggleMode(nullptr);
    }
  }
}

int32_t onInput(App *a, AInputEvent *event) {
  if (AInputEvent_getType(event) != AINPUT_EVENT_TYPE_MOTION || !ghostSystem()) {
    return engineInput(a, event);
  }
  const int32_t raw = AMotionEvent_getAction(event);
  const int action = raw & AMOTION_EVENT_ACTION_MASK;
  const bool finger = AInputEvent_getSource(event) == AINPUT_SOURCE_TOUCHSCREEN &&
                      AMotionEvent_getToolType(event, 0) == AMOTION_EVENT_TOOL_TYPE_FINGER;
  if (!finger) {
    // Pen and mouse keep the engine's own handling.
    if (cursorVisible) {
      gestures.onCancel();
      cursorVisible = false;
      uiChanged = true;
    }
    return engineInput(a, event);
  }

  Pointer p[3];
  const long long ms = AMotionEvent_getEventTime(event) / 1000000;
  if (!mouseMode) {
    const int n = readPointers(event, p, -1);
    const int32_t handled = engineInput(a, event);
    watchDirect(action, p, n, ms);
    return handled;
  }

  const int lifted = action == AMOTION_EVENT_ACTION_POINTER_UP ?
                         (raw & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT :
                     action == AMOTION_EVENT_ACTION_UP ? 0 : -1;
  const int n = readPointers(event, p, lifted);
  switch (action) {
    case AMOTION_EVENT_ACTION_DOWN: {
      syncCursor();
      cornerTouch = a->isInBottomLeft(int(gestures.width), int(gestures.height), p[0].x, p[0].y) &&
                    !a->getAsyncKeyState(100);
      if (cornerTouch) {
        gestures.onCancel();
        return engineInput(a, event);  // Opens the key panel.
      }
      cursorVisible = uiChanged = true;
      gestures.onDown(p, n, ms);
      break;
    }
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
      if (!cornerTouch) {
        gestures.onDown(p, n, ms);
      }
      break;
    case AMOTION_EVENT_ACTION_MOVE:
      if (!cornerTouch) {
        gestures.onMove(p, n, ms);
      }
      break;
    case AMOTION_EVENT_ACTION_UP:
    case AMOTION_EVENT_ACTION_POINTER_UP:
      if (!cornerTouch) {
        gestures.onUp(n, ms);
      }
      break;
    case AMOTION_EVENT_ACTION_CANCEL:
      gestures.onCancel();
      break;
    default:
      break;
  }
  return 1;
}

void updateUi() {
  JNIEnv *env = nullptr;
  const bool attach = vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK;
  if (attach && vm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
    return;
  }
  env->CallVoidMethod(activityObject, onCursor, jint(gestures.cx), jint(gestures.cy), jboolean(mouseMode && cursorVisible));
  if (!env->ExceptionCheck() && modeChanged) {
    env->CallVoidMethod(activityObject, onMode, jboolean(mouseMode));
  }
  if (env->ExceptionCheck()) {
    env->ExceptionDescribe();
    env->ExceptionClear();
  }
  uiChanged = modeChanged = false;
  if (attach) {
    vm->DetachCurrentThread();
  }
}

void processInputHook(App *a, PollSource *source) {
  if (a->onInputEvent && a->onInputEvent != onInput) {
    engineInput = a->onInputEvent;
    a->onInputEvent = onInput;
  }
  processInput(a, source);
  if (uiChanged) {
    updateUi();
  }
}

// The end of a touch does not arrive once the app is off the screen.
void releaseTouch() {
  if (app) {
    gestures.onCancel();
  }
}

template<typename T> bool find(void *lib, const char *name, T &out) {
  out = reinterpret_cast<T>(dlsym(lib, name));
  if (!out) {
    LOG("missing %s", name);
  }
  return out != nullptr;
}

bool install(void *lib, void *entry, ANativeActivity *activity) {
  App *a = static_cast<App *>(activity->instance);
  Dl_info engineInfo, processInfo;
  if (!a || a->activity != activity || a->inputPollSource.app != a || !a->looper ||
      !dladdr(entry, &engineInfo) || !dladdr(reinterpret_cast<void *>(a->inputPollSource.process), &processInfo) ||
      engineInfo.dli_fbase != processInfo.dli_fbase)
  {
    LOG("unexpected engine layout");
    return false;
  }
  if (!find(lib, "_ZN13GHOST_ISystem9getSystemEv", engine.getSystem) ||
      !find(lib, "_ZNK19GHOST_WindowManager15getActiveWindowEv", engine.getActiveWindow) ||
      !find(lib, "_ZNK19GHOST_SystemAndroid15getMilliSecondsEv", engine.getMilliSeconds) ||
      !find(lib, "_ZNK19GHOST_SystemAndroid24getMainDisplayDimensionsERjS0_", engine.getDisplaySize) ||
      !find(lib, "_ZN12GHOST_System9pushEventEP12GHOST_IEvent", engine.pushEvent) ||
      !find(lib, "_Znwm", engine.alloc) || !find(lib, "_ZTV17GHOST_EventCursor", engine.vtCursor) ||
      !find(lib, "_ZTV17GHOST_EventButton", engine.vtButton) || !find(lib, "_ZTV16GHOST_EventWheel", engine.vtWheel))
  {
    return false;
  }
  JNIEnv *env = activity->env;
  jclass cls = env->GetObjectClass(activity->clazz);
  onCursor = env->GetMethodID(cls, "onTouchCursor", "(IIZ)V");
  onMode = onCursor ? env->GetMethodID(cls, "onTouchMode", "(Z)V") : nullptr;
  jmethodID getDpi = onMode ? env->GetMethodID(cls, "GetDPI", "()I") : nullptr;
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return false;
  }
  gestures.dp = float(env->CallIntMethod(activity->clazz, getDpi)) / 160.0f;
  env->DeleteLocalRef(cls);

  timerFd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
  if (timerFd < 0 || ALooper_addFd(a->looper, timerFd, ALOOPER_POLL_CALLBACK, ALOOPER_EVENT_INPUT, onTimerFd, nullptr) != 1) {
    return false;
  }
  vm = activity->vm;
  if (activityObject) {
    env->DeleteGlobalRef(activityObject);
  }
  activityObject = env->NewGlobalRef(activity->clazz);
  gestures.out = {nullptr, sendMove, sendButton, sendWheel, setTimer, toggleMode};
  app = a;
  processInput = a->inputPollSource.process;
  // No input queue exists yet, so the engine thread is not using this pointer.
  __atomic_store_n(&a->inputPollSource.process, processInputHook, __ATOMIC_RELEASE);
  return true;
}

}  // namespace

extern "C" __attribute__((visibility("default"))) void ANativeActivity_onCreate(ANativeActivity *activity,
                                                                                 void *savedState,
                                                                                 size_t savedStateSize) {
  void *lib = dlopen("libblender.so", RTLD_NOW);
  auto *start = lib ? reinterpret_cast<ANativeActivity_createFunc *>(dlsym(lib, "ANativeActivity_onCreate")) : nullptr;
  if (!start) {
    __android_log_assert(nullptr, "BlenderTouch", "libblender.so not available: %s", dlerror());
  }
  if (!getenv("BLENDER_ANDROID_INSTALL_ID")) {
    LOG("not prepared");  // OBLNativeActivity goes through StartupActivity first.
    return;
  }
  // Before the engine thread exists.
  fixThreadPool(lib, reinterpret_cast<void *>(start));
  installGles31Fallback(lib);
  installSurfaces(lib);
  installVolumes(lib, reinterpret_cast<void *>(start), activity);
  installSavePath(reinterpret_cast<void *>(start));
  installMemory(lib, reinterpret_cast<void *>(start), activity);
  start(activity, savedState, savedStateSize);
  LOG("session %s", installSession(lib, static_cast<App *>(activity->instance), releaseTouch) ? "kept" : "ends when the app is left");
  LOG("touchpad mode %s", install(lib, reinterpret_cast<void *>(start), activity) ? "ready" : "off, using engine touch");
}
