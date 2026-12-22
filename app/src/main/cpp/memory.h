#pragma once
#include <android/native_activity.h>

// Large blocks of Blender's own memory go to a file on the phone's storage when RAM runs short.
void installMemory(void *lib, void *entry, ANativeActivity *activity);
