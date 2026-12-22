// libIlmThread 3.0 stores its thread provider with a single store-exclusive and ignores whether it
// succeeded. When it does not, the global pool keeps a null provider and Blender crashes in
// imb_filetypes_init(); replacing a provider the same way can leave a freed one in place. So the
// pool gets a working provider here, and nothing replaces it afterwards.
#include "threadpool.h"

#include <android/log.h>
#include <dlfcn.h>
#include <stdlib.h>

#include "slots.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "BlenderPool", __VA_ARGS__)

namespace {

struct Data {
  int users;
  void *provider;
};
struct Pool {
  const void *vtable;
  Data *data;
};
static_assert(sizeof(Pool) == 16 && sizeof(Data) == 16);

void (*setThreadCount)(int);

void setThreadCountHook(int count) {
  // Zero, on exit, is the one value that would replace the provider. The process ends then anyway.
  if (count > 0) {
    setThreadCount(count);
  }
}

}  // namespace

void fixThreadPool(void *lib, void *entry) {
  auto global = reinterpret_cast<Pool *(*)()>(dlsym(lib, "_ZN13IlmThread_3_010ThreadPool16globalThreadPoolEv"));
  auto construct = reinterpret_cast<void (*)(void *, unsigned)>(dlsym(lib, "_ZN13IlmThread_3_010ThreadPoolC1Ej"));
  if (!global || !construct || setThreadCount) {
    return;
  }
  const char *name = "_ZN7Imf_3_020setGlobalThreadCountEi";
  void **slot = nullptr;
  findSlots(entry, &name, &slot, 1);
  if (!slot) {
    return;
  }
  Pool *pool = global();
  const bool broken = !pool->data->provider;
  int tries = 0;
  void *provider = nullptr;
  while (!provider && tries++ < 100) {
    // Never destroyed: its provider moves to the global pool.
    auto *spare = static_cast<Pool *>(calloc(1, 64));
    if (!spare) {
      return;
    }
    construct(spare, 1);
    provider = spare->data->provider;
  }
  if (!provider) {
    LOG("no thread provider");
    return;
  }
  pool->data->provider = provider;
  setThreadCount = reinterpret_cast<void (*)(int)>(*slot);
  writeSlot(slot, reinterpret_cast<void *>(setThreadCountHook));
  LOG("ready, was broken: %d, tries: %d", broken, tries);
}
