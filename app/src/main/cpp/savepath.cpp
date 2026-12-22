#include "savepath.h"

#include <android/log.h>
#include <dlfcn.h>
#include <link.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

namespace {

// Where v0.0.5 keeps the text, and the text. Its length is compiled into the code, so the new one
// must be exactly as long; repeated slashes mean the same as one.
constexpr uintptr_t kOffset = 0x41ac07f;
constexpr char kOld[] = "/storage/emulated/0/com.epai.oblender/Documents/";
constexpr char kNew[] = "/storage/emulated/0/Blender/Documents///////////";
static_assert(sizeof(kOld) == sizeof(kNew));

struct Search {
  uintptr_t base;
  char *text;
};

int findText(dl_phdr_info *info, size_t, void *data) {
  auto *search = static_cast<Search *>(data);
  for (int i = 0; i < info->dlpi_phnum; i++) {
    const ElfW(Phdr) &ph = info->dlpi_phdr[i];
    if (ph.p_type == PT_LOAD && ph.p_offset == 0 && info->dlpi_addr + ph.p_vaddr == search->base) {
      if (kOffset + sizeof(kOld) <= ph.p_filesz) {
        search->text = reinterpret_cast<char *>(search->base + kOffset);
      }
      return 1;
    }
  }
  return 0;
}

}  // namespace

void installSavePath(void *entry) {
  Dl_info info;
  if (!dladdr(entry, &info)) {
    return;
  }
  Search search = {reinterpret_cast<uintptr_t>(info.dli_fbase), nullptr};
  dl_iterate_phdr(findText, &search);
  if (!search.text || memcmp(search.text, kOld, sizeof(kOld) - 1) != 0) {
    return;  // Already redirected, or a different engine.
  }
  const uintptr_t size = uintptr_t(sysconf(_SC_PAGESIZE)), start = uintptr_t(search.text) & ~(size - 1);
  const size_t length = uintptr_t(search.text) + sizeof(kOld) - start;
  if (mprotect(reinterpret_cast<void *>(start), length, PROT_READ | PROT_WRITE) == 0) {
    memcpy(search.text, kNew, sizeof(kNew) - 1);
    mprotect(reinterpret_cast<void *>(start), length, PROT_READ);  // Only constants live here.
    __android_log_print(ANDROID_LOG_INFO, "BlenderPaths", "exit save redirected");
  }
}
