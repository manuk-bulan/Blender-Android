#pragma once
// Android takes a window's surface away whenever the app leaves the screen and gives a new one on
// return. The engine creates its EGL surfaces once, so it gets stand-ins whose real surface can be
// replaced while the OpenGL context, and everything in it, stays.
#include <EGL/egl.h>

// Must be called before the engine starts. `lib` is libblender.so.
void installSurfaces(void *lib);

// Both on the engine thread. Drawing between the two goes nowhere.
void detachSurface(ANativeWindow *window);
bool replaceSurface(ANativeWindow *old, ANativeWindow *window);
