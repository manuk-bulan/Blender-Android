#include "spill.h"

#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

namespace {

constexpr size_t UNIT = 16 * 1024;  // The largest page size of Android.
constexpr uint32_t USED = 0x80000000u;
constexpr int64_t SAMPLE_NS = 50 * 1000 * 1000;
constexpr size_t SAMPLE_BYTES = 32 << 20;

int file = -1;
char *base = nullptr;
size_t mapped = 0, keep = 0;

pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
// The region is a row of extents. The first and last unit of each hold its length.
uint32_t *extents = nullptr;
uint32_t units = 0, rover = 0;
size_t used = 0;

size_t lastFree = 0, sinceSample = 0;
int64_t sampledAt = 0;

void setExtent(uint32_t at, uint32_t length, uint32_t flag) {
  extents[at] = extents[at + length - 1] = length | flag;
}

int64_t now() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return int64_t(t.tv_sec) * 1000000000 + t.tv_nsec;
}

// Without malloc, which may be what called this.
size_t freeRam() {
  char text[512];
  const int fd = open("/proc/meminfo", O_RDONLY | O_CLOEXEC);
  if (fd < 0) {
    return SIZE_MAX;
  }
  const ssize_t n = read(fd, text, sizeof(text) - 1);
  close(fd);
  text[n > 0 ? n : 0] = '\0';
  const char *line = strstr(text, "MemAvailable:");
  return line ? size_t(strtoull(line + 13, nullptr, 10)) * 1024 : SIZE_MAX;
}

// Called with the mutex held.
bool ramIsShort(size_t size) {
  sinceSample += size;
  const int64_t time = now();
  if (sampledAt == 0 || time - sampledAt > SAMPLE_NS || sinceSample > SAMPLE_BYTES) {
    lastFree = freeRam();
    sampledAt = time;
    sinceSample = size;
  }
  return lastFree < keep || lastFree - keep < sinceSample;
}

// Called with the mutex held. Returns the first unit, or `units`.
uint32_t take(uint32_t length) {
  uint32_t at = rover;
  bool wrapped = false;
  while (true) {
    if (at >= units) {
      if (wrapped) {
        return units;
      }
      wrapped = true;
      at = 0;
    }
    const uint32_t extent = extents[at], size = extent & ~USED;
    if (!(extent & USED) && size >= length) {
      setExtent(at, length, USED);
      if (size > length) {
        setExtent(at + length, size - length, 0);
      }
      rover = at + length < units ? at + length : 0;
      return at;
    }
    at += size;
    if (wrapped && at > rover) {
      return units;
    }
  }
}

// Called with the mutex held.
void give(uint32_t at) {
  uint32_t length = extents[at] & ~USED;
  if (at + length < units && !(extents[at + length] & USED)) {
    length += extents[at + length];
  }
  if (at > 0 && !(extents[at - 1] & USED)) {
    const uint32_t before = extents[at - 1];
    at -= before;
    length += before;
  }
  setExtent(at, length, 0);
  if (rover > at && rover < at + length) {
    rover = at;
  }
}

bool punch(size_t offset, size_t size) {
  return fallocate(file, FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, off_t(offset), off_t(size)) == 0;
}

// Can blocks be reserved and given back here, and do they come back empty?
bool supported() {
  if (fallocate(file, 0, 0, UNIT) != 0) {
    return false;
  }
  memset(base, 1, UNIT);
  return punch(0, UNIT) && base[0] == 0 && base[UNIT - 1] == 0;
}

}  // namespace

bool spillInit(const char *folder, size_t limit, size_t keepFree) {
  if (base || UNIT % size_t(sysconf(_SC_PAGESIZE)) != 0) {
    return base != nullptr;
  }
  limit = limit / UNIT * UNIT;
  char path[512];
  if (limit < UNIT || limit / UNIT >= USED ||
      snprintf(path, sizeof(path), "%s/spill-XXXXXX", folder) >= int(sizeof(path)))
  {
    return false;
  }
  file = mkostemp(path, O_CLOEXEC);
  if (file < 0) {
    return false;
  }
  unlink(path);
  void *table = MAP_FAILED, *region = MAP_FAILED;
  const size_t tableSize = limit / UNIT * sizeof(uint32_t);
  if (ftruncate(file, off_t(limit)) == 0) {
    region = mmap(nullptr, limit, PROT_READ | PROT_WRITE, MAP_SHARED, file, 0);
    table = mmap(nullptr, tableSize, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  }
  if (region != MAP_FAILED && table != MAP_FAILED) {
    base = static_cast<char *>(region);
    if (supported()) {
      extents = static_cast<uint32_t *>(table);
      units = uint32_t(limit / UNIT);
      setExtent(0, units, 0);
      keep = keepFree;
      mapped = limit;
      return true;
    }
    base = nullptr;
  }
  if (region != MAP_FAILED) {
    munmap(region, limit);
  }
  if (table != MAP_FAILED) {
    munmap(table, tableSize);
  }
  close(file);
  file = -1;
  return false;
}

void *spillAlloc(size_t size) {
  if (!mapped || size < SPILL_MIN || size > mapped) {
    return nullptr;
  }
  const uint32_t length = uint32_t((size + UNIT - 1) / UNIT);
  const size_t bytes = size_t(length) * UNIT;
  pthread_mutex_lock(&mutex);
  const uint32_t at = ramIsShort(bytes) ? take(length) : units;
  if (at != units) {
    used += bytes;
  }
  pthread_mutex_unlock(&mutex);
  if (at == units) {
    return nullptr;
  }
  // Reserve the blocks now: writing to a full disk through the mapping would end the app.
  const size_t offset = size_t(at) * UNIT;
  if (fallocate(file, 0, off_t(offset), off_t(bytes)) != 0) {
    spillFree(base + offset);
    return nullptr;
  }
  return base + offset;
}

bool spillOwns(const void *block) {
  return uintptr_t(block) - uintptr_t(base) < mapped;
}

void spillFree(void *block) {
  const size_t offset = size_t(static_cast<char *>(block) - base);
  const uint32_t at = uint32_t(offset / UNIT);
  pthread_mutex_lock(&mutex);
  const size_t bytes = size_t(extents[at] & ~USED) * UNIT;
  pthread_mutex_unlock(&mutex);
  // Before anyone else can get these units. What was not written to the disk yet never will be.
  if (!punch(offset, bytes)) {
    return;  // Not empty, so not used again.
  }
  pthread_mutex_lock(&mutex);
  give(at);
  used -= bytes;
  pthread_mutex_unlock(&mutex);
}

size_t spillUsed() {
  pthread_mutex_lock(&mutex);
  const size_t bytes = used;
  pthread_mutex_unlock(&mutex);
  return bytes;
}
