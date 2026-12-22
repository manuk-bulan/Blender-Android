#pragma once
// The entries through which a library calls exported functions, its own included.

// Sets slots[i] to the entry for names[i], or null. `inside` is any function in the library.
void findSlots(void *inside, const char *const *names, void ***slots, int count);
bool writeSlot(void **slot, void *value);

// Replaces one of the function pointers through which libblender.so calls OpenGL and EGL.
void setEpoxy(void *lib, const char *name, void *function);
