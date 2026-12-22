#include "memory.h"

#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <malloc.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>

#include "slots.h"
#include "spill.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "BlenderMemory", __VA_ARGS__)

namespace {

constexpr uint64_t MB = 1 << 20, GB = 1 << 30;

// MEM_mallocN and the like, the only callers whose blocks always come back to free() in the same library.
uintptr_t first, last;
bool installed = false;

bool fromBlender(void *caller) { return uintptr_t(caller) >= first && uintptr_t(caller) < last; }

void *mallocHook(size_t size) {
  if (size >= SPILL_MIN && fromBlender(__builtin_return_address(0))) {
    if (void *block = spillAlloc(size)) {
      return block;
    }
  }
  return malloc(size);
}

void *callocHook(size_t count, size_t size) {
  size_t total;
  if (!__builtin_mul_overflow(count, size, &total) && total >= SPILL_MIN && fromBlender(__builtin_return_address(0))) {
    if (void *block = spillAlloc(total)) {
      return block;
    }
  }
  return calloc(count, size);
}

void *memalignHook(size_t alignment, size_t size) {
  if (size >= SPILL_MIN && alignment <= SPILL_MIN && fromBlender(__builtin_return_address(0))) {
    if (void *block = spillAlloc(size)) {
      return block;
    }
  }
  return memalign(alignment, size);
}

void freeHook(void *block) {
  if (spillOwns(block)) {
    spillFree(block);
  }
  else {
    free(block);
  }
}

jlong cacheUsed(JNIEnv *, jobject) { return jlong(spillUsed()); }

bool install(void *lib, void *entry) {
  // In this order in the engine, with nothing else between them.
  first = uintptr_t(dlsym(lib, "MEM_lockfree_allocN_len"));
  last = uintptr_t(dlsym(lib, "MEM_lockfree_printmemlist_pydict"));
  const char *inside[] = {"MEM_lockfree_mallocN", "MEM_lockfree_callocN", "MEM_lockfree_calloc_arrayN",
                          "MEM_lockfree_mallocN_aligned", "MEM_lockfree_freeN"};
  if (!first || last <= first || last - first > 4096) {
    LOG("unexpected engine layout");
    return false;
  }
  for (const char *name : inside) {
    if (!fromBlender(dlsym(lib, name))) {
      LOG("unexpected place of %s", name);
      return false;
    }
  }
  const char *names[] = {"free", "malloc", "calloc", "memalign"};
  void *hooks[] = {reinterpret_cast<void *>(freeHook), reinterpret_cast<void *>(mallocHook),
                   reinterpret_cast<void *>(callocHook), reinterpret_cast<void *>(memalignHook)};
  void **slots[4];
  findSlots(entry, names, slots, 4);
  const char *folder = getenv("TMPDIR");
  struct statvfs disk;
  struct sysinfo ram;
  if (!slots[0] || !slots[1] || !slots[2] || !slots[3] || !folder || statvfs(folder, &disk) != 0 || sysinfo(&ram) != 0) {
    LOG("cannot be set up");
    return false;
  }
  const uint64_t diskFree = uint64_t(disk.f_bavail) * disk.f_frsize, total = uint64_t(ram.totalram) * ram.mem_unit;
  // Leave room for projects and for Android itself.
  const uint64_t limit = diskFree < 2 * GB ? 0 : (diskFree - 3 * GB / 2 < 8 * GB ? diskFree - 3 * GB / 2 : 8 * GB);
  const uint64_t quarter = total / 4, keep = quarter < 600 * MB ? 600 * MB : quarter > 2 * GB ? 2 * GB : quarter;
  if (!limit || !spillInit(folder, limit, keep)) {
    LOG("storage not usable, %llu MB free", static_cast<unsigned long long>(diskFree / MB));
    return false;
  }
  // free() first: it must know the blocks before the first one is handed out.
  for (int i = 0; i < 4; i++) {
    if (!writeSlot(slots[i], hooks[i])) {
      return i > 0;
    }
  }
  LOG("up to %llu MB on storage once less than %llu MB RAM is free", static_cast<unsigned long long>(limit / MB),
      static_cast<unsigned long long>(keep / MB));
  return true;
}

}  // namespace

void installMemory(void *lib, void *entry, ANativeActivity *activity) {
  if (!installed) {
    installed = true;
    LOG("cache %s", install(lib, entry) ? "ready" : "off");
  }
  JNIEnv *env = activity->env;
  jclass cls = env->GetObjectClass(activity->clazz);
  const JNINativeMethod method = {"cacheUsed", "()J", reinterpret_cast<void *>(cacheUsed)};
  if (env->RegisterNatives(cls, &method, 1) != JNI_OK) {
    env->ExceptionClear();
  }
  env->DeleteLocalRef(cls);
}
