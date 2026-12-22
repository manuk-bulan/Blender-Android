#pragma once
// `struct android_app` as compiled into libblender.so v0.0.5.
#include <android/input.h>
#include <android/looper.h>
#include <android/native_activity.h>
#include <stddef.h>
#include <stdint.h>

struct App;
struct PollSource {
  int32_t id;
  App *app;
  void (*process)(App *, PollSource *);
};

struct App {
  void **userData;  // Points to Blender's context.
  void (*onAppCmd)(App *, int32_t);
  int32_t (*onInputEvent)(App *, AInputEvent *);
  void *showWindow;
  bool (*isInBottomLeft)(int width, int height, float x, float y);
  void *getClipboard, *putClipboard, *getDPI;
  bool (*getAsyncKeyState)(int type);
  void (*setValue)(int type, int value);
  void *setCursorPosition;
  ANativeActivity *activity;
  void *config, *savedState;
  size_t savedStateSize;
  ALooper *looper;
  void *inputQueue;
  ANativeWindow *window;
  int32_t contentRect[4];
  int32_t activityState, destroyRequested;
  uint8_t skipped[0x110 - 0xa8];
  PollSource cmdPollSource, inputPollSource;
};
static_assert(offsetof(App, onInputEvent) == 0x10);
static_assert(offsetof(App, isInBottomLeft) == 0x20);
static_assert(offsetof(App, getAsyncKeyState) == 0x40);
static_assert(offsetof(App, setValue) == 0x48);
static_assert(offsetof(App, activity) == 0x58);
static_assert(offsetof(App, looper) == 0x78);
static_assert(offsetof(App, window) == 0x88);
static_assert(offsetof(App, destroyRequested) == 0xa4);
static_assert(offsetof(App, cmdPollSource.process) == 0x120);
static_assert(offsetof(App, inputPollSource.process) == 0x138);
