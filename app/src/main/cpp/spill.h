#pragma once
#include <stddef.h>

// Memory kept in a file, which the system can move out of RAM. Free of Android, so that it can be tested on a PC.

constexpr size_t SPILL_MIN = 16 * 1024;  // Smaller blocks always stay in RAM.

// The file is deleted at once and lives until the process ends. False: nothing will be spilled.
bool spillInit(const char *folder, size_t limit, size_t keepFree);
// Zeroed memory, or null when RAM is still plentiful or the file cannot take it.
void *spillAlloc(size_t size);
bool spillOwns(const void *block);
void spillFree(void *block);
size_t spillUsed();
