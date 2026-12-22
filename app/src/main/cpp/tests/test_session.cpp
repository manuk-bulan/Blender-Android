// Runs session.cpp and surfaces.cpp against a stand-in for Android, EGL and the engine that fails
// on any use of a surface that is gone. See test_session.py.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#ifdef _MSC_VER
#  define __ATOMIC_RELEASE 0
#  define __atomic_store_n(pointer, value, order) (*(pointer) = (value))
#endif
#include "../session.cpp"
#undef LOG
#define find findSurface
#include "../surfaces.cpp"
#undef find

#define CHECK(x) \
  do { \
    if (!(x)) { \
      printf("FAIL %s, line %d: %s\n", current, __LINE__, #x); \
      exit(1); \
    } \
  } while (0)

const char *current = "";
char windowIds[64];
ANativeWindow *W(int i) { return reinterpret_cast<ANativeWindow *>(&windowIds[i]); }

// EGL.
std::set<void *> surfacesAlive, windowsAlive;
std::map<void *, ANativeWindow *> onWindow;
std::map<void *, int> interval, swaps;
void *draw, *ctx;
size_t nextId;
bool pbuffers, surfaceless;
int realSwaps;
EGLSurface eglCreateWindowSurface(EGLDisplay, EGLConfig, ANativeWindow *w, const EGLint *) {
  CHECK(windowsAlive.count(w));
  for (auto &p : onWindow) CHECK(p.second != w || !surfacesAlive.count(p.first));
  void *s = reinterpret_cast<void *>(++nextId * 16);
  surfacesAlive.insert(s);
  onWindow[s] = w;
  interval[s] = 1;
  return s;
}
EGLSurface eglCreatePbufferSurface(EGLDisplay, EGLConfig, const EGLint *) {
  if (!pbuffers) return nullptr;
  void *s = reinterpret_cast<void *>(++nextId * 16);
  surfacesAlive.insert(s);
  return s;
}
EGLBoolean eglMakeCurrent(EGLDisplay, EGLSurface d, EGLSurface r, EGLContext c) {
  CHECK(d == r);
  CHECK(!d || surfacesAlive.count(d));
  if (c && !d && !surfaceless) return 0;
  draw = d;
  ctx = c;
  return 1;
}
EGLBoolean eglSwapBuffers(EGLDisplay, EGLSurface s) {
  CHECK(surfacesAlive.count(s) && s == draw && windowsAlive.count(onWindow[s]));
  realSwaps++;
  return 1;
}
EGLBoolean eglDestroySurface(EGLDisplay, EGLSurface s) { CHECK(surfacesAlive.erase(s)); return 1; }
EGLSurface eglGetCurrentSurface(EGLint) { return draw; }
EGLContext eglGetCurrentContext() { return ctx; }
EGLBoolean eglSwapInterval(EGLDisplay, EGLint n) { CHECK(draw); interval[draw] = n; return 1; }
EGLint eglGetError() { return 0; }
void setEpoxy(void *, const char *, void *) {}

// OpenGL: which contexts have work that nobody waited for.
struct FakeSync { void *context; bool sent; };
std::set<void *> unfinished;
int syncsAlive;
bool fences;
GLsync glFenceSync(unsigned, unsigned) {
  CHECK(ctx);
  if (!fences) return nullptr;
  syncsAlive++;
  return new FakeSync{ctx, false};
}
void glDeleteSync(GLsync s) { CHECK(ctx); syncsAlive--; delete s; }
void glFlush() { CHECK(ctx); if (leftWork) leftWork->sent = true; }
void glFinish() { unfinished.erase(ctx); }
void glWaitSync(GLsync s, unsigned, unsigned long long) { CHECK(ctx && s->sent); unfinished.erase(s->context); }

// The engine.
struct GhostWindow {
  char bytes[0x70];
  ANativeWindow *native;
  bool dirty;
};
struct {
  std::vector<GhostWindow *> windows;
} manager;
struct GhostSystem { char bytes[0x20]; void *manager; } ghost;
int autosaves, exitSaves, kills, leaves, engineCmds[20];
void *C[1] = {&manager};
char *fakeSystem() { return reinterpret_cast<char *>(&ghost); }
WindowList list;
std::vector<char *> raw;
const WindowList *fakeWindows(const void *m) {
  CHECK(m == &manager);
  raw.clear();
  for (auto *w : manager.windows) raw.push_back(reinterpret_cast<char *>(w));
  list = {raw.data(), raw.data() + raw.size(), nullptr};
  return &list;
}
int fakeInvalidate(void *w) { static_cast<GhostWindow *>(w)->dirty = true; return 1; }
void *fakeMain(const void *c) { CHECK(c == C[0]); return &manager; }
void fakeAutosave(void *m, void *wm, void *) { CHECK(m && wm); autosaves++; }
void fakeExit(void *c) { CHECK(c == C[0]); exitSaves++; }
void fakeCmd(App *, int32_t cmd) { engineCmds[cmd]++; }
void onLeave() { leaves++; }
int kill(int, int) { kills++; return 0; }
int getpid() { return 1; }

void *dlsym(void *, const char *name) {
  const std::string n = name;
  if (n == "_ZN13GHOST_ISystem9getSystemEv") return (void *)fakeSystem;
  if (n == "_ZNK19GHOST_WindowManager10getWindowsEv") return (void *)fakeWindows;
  if (n == "_ZN19GHOST_WindowAndroid10invalidateEv") return (void *)fakeInvalidate;
  if (n == "CTX_data_main" || n == "CTX_wm_manager") return (void *)fakeMain;
  if (n == "wm_autosave_timer") return (void *)fakeAutosave;
  if (n == "_Z23mainBlenderInitial_exitPv") return (void *)fakeExit;
  return nullptr;
}

// Android: what happens next, in order.
std::deque<std::function<void()>> script;
App app_;
ANativeActivity activity;
ANativeWindow *pending;
int32_t nextCmd;
int (*wake)(int, int, void *);
uint64_t woken;
int eventfd(unsigned, int) { return 7; }
int ALooper_addFd(ALooper *, int, int, int, int (*cb)(int, int, void *), void *) { wake = cb; return 1; }
ssize_t write(int, const void *, size_t n) { woken++; return n; }
ssize_t read(int, void *, size_t n) { if (!woken) return -1; woken = 0; return n; }
int ALooper_pollOnce(int timeout, int *, int *, void **) {
  CHECK(timeout != -1 || !script.empty());  // Would wait for ever.
  auto next = script.front();
  script.pop_front();
  next();
  if (woken) wake(7, 1, nullptr);
  return -3;
}
ANativeWindow *ANativeWindow_fromSurface(JNIEnv *, jobject s) { return reinterpret_cast<ANativeWindow *>(s); }
void ANativeWindow_release(ANativeWindow *) {}

// android_native_app_glue.
void glueCmd(App *a, PollSource *) {
  const int32_t cmd = nextCmd;
  if (cmd == CMD_INIT_WINDOW) a->window = pending;
  if (cmd == CMD_DESTROY) a->destroyRequested = 1;
  a->onAppCmd(a, cmd);
  if (cmd == CMD_TERM_WINDOW) {
    for (auto &p : onWindow) CHECK(p.second != a->window || !surfacesAlive.count(p.first));
    windowsAlive.erase(a->window);
    a->window = nullptr;
  }
}
void send(int32_t cmd) { nextCmd = cmd; app_.cmdPollSource.process(&app_, &app_.cmdPollSource); }
void init(int i) { windowsAlive.insert(W(i)); pending = W(i); send(CMD_INIT_WINDOW); }

EGLSurface open(int i, void *context) {
  windowsAlive.insert(W(i));
  EGLSurface s = createWindowSurface(nullptr, nullptr, W(i), nullptr);
  makeCurrent(nullptr, s, s, context);
  eglSwapInterval(nullptr, 0);
  manager.windows.push_back(new GhostWindow{{}, W(i), false});
  return s;
}
bool drawTo(EGLSurface s, void *context) {
  const int before = realSwaps;
  CHECK(makeCurrent(nullptr, s, s, context) && ctx == context);
  CHECK(swapBuffers(nullptr, s));
  return realSwaps == before + 1 && interval[draw] == 0;
}

void *const MAIN = &windowIds[60], *const SECOND = &windowIds[61], *const OFFSCREEN = &windowIds[62];
EGLSurface window;
void reset() {
  surfacesAlive.clear(); windowsAlive.clear(); onWindow.clear(); interval.clear(); script.clear(); manager.windows.clear();
  for (Surface &s : surfaces) s = {};
  draw = ctx = nullptr;
  pbuffers = surfaceless = fences = true;
  unfinished.clear();
  leftWork = nullptr;
  syncsAlive = 0;
  realSwaps = autosaves = exitSaves = kills = leaves = 0;
  memset(engineCmds, 0, sizeof(engineCmds));
  started = parked = false;
  lostWindow = nullptr;
  returnedCount = 0;
  woken = 0;
  ghost.manager = &manager;
  app_ = {};
  app_.userData = C;
  app_.activity = &activity;
  app_.looper = reinterpret_cast<ALooper *>(&windowIds[63]);
  app_.cmdPollSource = {1, &app_, glueCmd};
  app_.onAppCmd = fakeCmd;
  activity.instance = &app_;
  static JNIEnv env;
  activity.env = &env;
  CHECK(installSession(nullptr, &app_, onLeave));
}
void begin() {
  init(1);
  CHECK(engineCmds[1] == 1);
  window = open(1, MAIN);
  CHECK(drawTo(window, MAIN));
}

struct Test { const char *name; void (*run)(); };
const Test tests[] = {
    {"leave and return", [] {
      begin();
      script = {[] { send(CMD_SAVE_STATE); }, [] { CHECK(ctx == MAIN); }, [] { init(2); }};
      send(CMD_TERM_WINDOW);
      CHECK(script.empty() && !kills && autosaves == 1 && leaves == 1 && engineCmds[1] == 1 && !engineCmds[2] && !engineCmds[12]);
      CHECK(manager.windows[0]->native == W(2) && manager.windows[0]->dirty);
      CHECK(ctx == MAIN && swapBuffers(nullptr, window) && realSwaps == 2 && interval[draw] == 0);
    }},
    {"many times, also with the same window address", [] {
      begin();
      for (int i = 0; i < 50; i++) {
        static int next;
        next = 1 + i / 2 % 3;
        script = {[] { init(next); }};
        send(CMD_TERM_WINDOW);
        CHECK(drawTo(window, MAIN) && manager.windows[0]->native == W(next));
      }
      CHECK(surfacesAlive.size() == 2 && !kills);  // The window's and its stand-in.
    }},
    {"window comes and goes while away", [] {
      begin();
      script = {[] { init(2); send(CMD_TERM_WINDOW); }, [] { CHECK(parked); init(3); }};
      send(CMD_TERM_WINDOW);
      CHECK(script.empty() && drawTo(window, MAIN) && manager.windows[0]->native == W(3));
    }},
    {"offscreen context current when leaving", [] {
      begin();
      EGLSurface off = eglCreatePbufferSurface(nullptr, nullptr, nullptr);
      makeCurrent(nullptr, off, off, OFFSCREEN);
      script = {[] { init(2); }};
      send(CMD_TERM_WINDOW);
      CHECK(ctx == OFFSCREEN && draw == off);
      CHECK(drawTo(window, MAIN));
    }},
    {"GPU without pbuffers", [] {
      begin();
      pbuffers = false;
      script = {[] { init(2); }};
      send(CMD_TERM_WINDOW);
      CHECK(drawTo(window, MAIN));
    }},
    {"GPU without pbuffers or surfaceless contexts", [] {
      begin();
      pbuffers = surfaceless = false;
      script = {[] { init(2); }};
      send(CMD_TERM_WINDOW);
      CHECK(ctx == MAIN && drawTo(window, MAIN));
    }},
    {"second window, back after the main one", [] {
      begin();
      static EGLSurface second;
      second = open(10, SECOND);
      const jlong lost = nativeWindow(nullptr, nullptr, reinterpret_cast<jobject>(W(10)));
      CHECK(lost == jlong(intptr_t(W(10))));
      script = {[] { init(2); }};
      send(CMD_TERM_WINDOW);
      CHECK(manager.windows[1]->native == W(10));
      CHECK(drawTo(window, MAIN));
      windowsAlive.insert(W(11));
      restoreWindow(nullptr, nullptr, lost, reinterpret_cast<jobject>(W(11)));
      wake(7, 1, nullptr);
      CHECK(manager.windows[1]->native == W(11) && manager.windows[0]->native == W(2));
      CHECK(drawTo(second, SECOND) && drawTo(window, MAIN));
    }},
    {"second window, back before the main one", [] {
      begin();
      static EGLSurface second;
      second = open(10, SECOND);
      script = {[] { windowsAlive.insert(W(11)); restoreWindow(nullptr, nullptr, jlong(intptr_t(W(10))), reinterpret_cast<jobject>(W(11))); },
                [] { init(2); }};
      send(CMD_TERM_WINDOW);
      CHECK(drawTo(second, SECOND) && drawTo(window, MAIN));
      CHECK(destroySurface(nullptr, second) && drawTo(window, MAIN));
    }},
    {"closed while away", [] {
      begin();
      script = {[] { send(CMD_DESTROY); }};
      send(CMD_TERM_WINDOW);
      CHECK(kills == 1 && exitSaves == 1);
    }},
    {"closed before the engine started", [] {
      send(CMD_DESTROY);
      CHECK(!kills && !exitSaves && engineCmds[CMD_DESTROY] == 1);
    }},
    {"window waits for the 3D view", [] {
      begin();
      EGLSurface off = eglCreatePbufferSurface(nullptr, nullptr, nullptr);
      for (int i = 0; i < 8; i++) {
        fences = i < 6;
        makeCurrent(nullptr, off, off, OFFSCREEN);
        unfinished.insert(OFFSCREEN);
        if (i % 2) makeCurrent(nullptr, nullptr, nullptr, nullptr);  // Released in between.
        makeCurrent(nullptr, window, window, MAIN);
        CHECK(unfinished.empty() && syncsAlive == 0);
      }
    }},
    {"saved surface goes back to eglMakeCurrent", [] {
      begin();
      EGLSurface saved = getCurrentSurface(EGL_DRAW);
      CHECK(saved == window);
      script = {[] { init(2); }};
      send(CMD_TERM_WINDOW);
      CHECK(drawTo(saved, MAIN));
    }},
};

int main() {
  for (const Test &t : tests) {
    current = t.name;
    reset();
    t.run();
    printf("ok   %s\n", t.name);
  }
}
