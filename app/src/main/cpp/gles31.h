#pragma once
// Lets the engine run on an OpenGL ES 3.1 context if the GPU refuses 3.2. Must be called before
// the engine starts. `lib` is libblender.so.
void installGles31Fallback(void *lib);
