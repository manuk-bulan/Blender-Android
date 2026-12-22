#pragma once
// Keeps Blender running while the app is not on the screen. The engine's own code kills the
// process as soon as its window goes away.
#include "app.h"

// Must be called right after the engine's ANativeActivity_onCreate(), before any window exists.
// `onLeave` runs on the engine thread each time the app leaves the screen.
bool installSession(void *lib, App *app, void (*onLeave)());
