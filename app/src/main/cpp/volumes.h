#pragma once
#include <android/native_activity.h>
// Makes the file browser's Volumes list show the phone's storages instead of every system mount.
// Must be called before the engine starts. `lib` is libblender.so, `entry` any function in it.
void installVolumes(void *lib, void *entry, ANativeActivity *activity);
