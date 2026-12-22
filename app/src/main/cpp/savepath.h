#pragma once
// Redirects the project copy the engine saves on exit to the Blender folder. Must be called before
// the engine starts. `entry` is any function in libblender.so.
void installSavePath(void *entry);
