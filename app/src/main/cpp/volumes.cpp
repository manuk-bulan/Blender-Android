#include "volumes.h"

#include <android/log.h>
#include <dlfcn.h>
#include <jni.h>
#include <stdint.h>
#include <string.h>

#include "slots.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "BlenderVolumes", __VA_ARGS__)

namespace {

constexpr int CATEGORY_SYSTEM = 0;  // FS_CATEGORY_SYSTEM, the Volumes panel.
constexpr int INSERT_LAST = 8;      // FS_INSERT_LAST

void (*readSystem)(void *menu, int readBookmarks);
void (*insertEntry)(void *menu, int category, const char *path, const char *name, int icon, int flag);

JavaVM *vm;
jobject activityObject;
jmethodID getStorageList;
char storages[4096];  // "name\tpath\n" for each storage; empty keeps the engine's own list.
bool inserted = false;

void queryStorages() {
  storages[0] = '\0';
  JNIEnv *env = nullptr;
  const bool attach = vm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK;
  if (attach && vm->AttachCurrentThread(&env, nullptr) != JNI_OK) {
    return;
  }
  auto list = static_cast<jstring>(env->CallObjectMethod(activityObject, getStorageList));
  if (env->ExceptionCheck()) {
    env->ExceptionDescribe();
    env->ExceptionClear();
  }
  else if (list) {
    if (const char *text = env->GetStringUTFChars(list, nullptr)) {
      if (strlen(text) < sizeof(storages)) {
        strcpy(storages, text);
      }
      env->ReleaseStringUTFChars(list, text);
    }
    env->DeleteLocalRef(list);
  }
  if (attach) {
    vm->DetachCurrentThread();
  }
}

void readSystemHook(void *menu, int readBookmarks) {
  queryStorages();
  inserted = false;
  readSystem(menu, readBookmarks);
}

void insertEntryHook(void *menu, int category, const char *path, const char *name, int icon, int flag) {
  if (category != CATEGORY_SYSTEM || !storages[0]) {
    insertEntry(menu, category, path, name, icon, flag);
    return;
  }
  if (inserted) {
    return;
  }
  // The first system mount is replaced by the whole list, the others are dropped.
  inserted = true;
  char lines[sizeof(storages)];
  strcpy(lines, storages);
  char *next = nullptr;
  for (char *line = strtok_r(lines, "\n", &next); line; line = strtok_r(nullptr, "\n", &next)) {
    if (char *tab = strchr(line, '\t')) {
      *tab = '\0';
      insertEntry(menu, CATEGORY_SYSTEM, tab + 1, line, icon, INSERT_LAST);
    }
  }
}

}  // namespace

void installVolumes(void *lib, void *entry, ANativeActivity *activity) {
  JNIEnv *env = activity->env;
  jclass cls = env->GetObjectClass(activity->clazz);
  getStorageList = env->GetMethodID(cls, "getStorageList", "()Ljava/lang/String;");
  env->DeleteLocalRef(cls);
  if (!getStorageList) {
    env->ExceptionClear();
    return;
  }
  vm = activity->vm;
  jobject previous = activityObject;
  activityObject = env->NewGlobalRef(activity->clazz);
  if (previous) {
    env->DeleteGlobalRef(previous);
  }
  if (readSystem) {
    return;  // Already installed in this process.
  }

  const char *names[] = {"fsmenu_read_system", "fsmenu_insert_entry"};
  void **slots[2];
  void *read = dlsym(lib, names[0]), *insert = dlsym(lib, names[1]);
  findSlots(entry, names, slots, 2);
  if (!read || !insert || !slots[0] || !slots[1] || *slots[0] != read || *slots[1] != insert) {
    LOG("engine calls not found, keeping its own list");
    return;
  }
  readSystem = reinterpret_cast<decltype(readSystem)>(read);
  insertEntry = reinterpret_cast<decltype(insertEntry)>(insert);
  const bool ok = writeSlot(slots[1], reinterpret_cast<void *>(insertEntryHook)) &&
                  writeSlot(slots[0], reinterpret_cast<void *>(readSystemHook));
  LOG("storage list %s", ok ? "ready" : "off");
}
