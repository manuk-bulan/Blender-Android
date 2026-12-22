#pragma once
// Works around a bug in libIlmThread that crashed about every second start. Must be called before
// the engine starts. `lib` is libblender.so, `entry` any function in it.
void fixThreadPool(void *lib, void *entry);
