#include "slots.h"

#include <dlfcn.h>
#include <elf.h>
#include <link.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

namespace {

struct Search {
  uintptr_t base;
  const char *const *names;
  void ***slots;
  int count;
};

int search(dl_phdr_info *info, size_t, void *data) {
  auto *request = static_cast<Search *>(data);
  bool match = false;
  const ElfW(Dyn) *dyn = nullptr;
  for (int i = 0; i < info->dlpi_phnum; i++) {
    const ElfW(Phdr) &ph = info->dlpi_phdr[i];
    match |= ph.p_type == PT_LOAD && ph.p_offset == 0 && info->dlpi_addr + ph.p_vaddr == request->base;
    if (ph.p_type == PT_DYNAMIC) {
      dyn = reinterpret_cast<const ElfW(Dyn) *>(info->dlpi_addr + ph.p_vaddr);
    }
  }
  if (!match || !dyn) {
    return 0;
  }
  const ElfW(Rela) *rela = nullptr;
  const ElfW(Sym) *symbols = nullptr;
  const char *strings = nullptr;
  size_t size = 0;
  for (; dyn->d_tag != DT_NULL; dyn++) {
    const uintptr_t address = info->dlpi_addr + dyn->d_un.d_ptr;
    if (dyn->d_tag == DT_JMPREL) {
      rela = reinterpret_cast<const ElfW(Rela) *>(address);
    }
    else if (dyn->d_tag == DT_SYMTAB) {
      symbols = reinterpret_cast<const ElfW(Sym) *>(address);
    }
    else if (dyn->d_tag == DT_STRTAB) {
      strings = reinterpret_cast<const char *>(address);
    }
    else if (dyn->d_tag == DT_PLTRELSZ) {
      size = dyn->d_un.d_val;
    }
  }
  if (!rela || !symbols || !strings) {
    return 1;
  }
  for (size_t i = 0; i < size / sizeof(*rela); i++) {
    const char *name = strings + symbols[ELF64_R_SYM(rela[i].r_info)].st_name;
    for (int k = 0; k < request->count; k++) {
      if (strcmp(name, request->names[k]) == 0) {
        request->slots[k] = reinterpret_cast<void **>(info->dlpi_addr + rela[i].r_offset);
      }
    }
  }
  return 1;
}

}  // namespace

void findSlots(void *inside, const char *const *names, void ***slots, int count) {
  for (int i = 0; i < count; i++) {
    slots[i] = nullptr;
  }
  Dl_info info;
  if (dladdr(inside, &info)) {
    Search request = {reinterpret_cast<uintptr_t>(info.dli_fbase), names, slots, count};
    dl_iterate_phdr(search, &request);
  }
}

bool writeSlot(void **slot, void *value) {
  const uintptr_t size = uintptr_t(sysconf(_SC_PAGESIZE));
  void *page = reinterpret_cast<void *>(uintptr_t(slot) & ~(size - 1));
  if (mprotect(page, size, PROT_READ | PROT_WRITE) != 0) {
    return false;
  }
  *slot = value;
  mprotect(page, size, PROT_READ);  // As the linker left it.
  return true;
}

void setEpoxy(void *lib, const char *name, void *function) {
  char symbol[96];
  snprintf(symbol, sizeof(symbol), "epoxy_%s", name);
  if (auto **slot = static_cast<void **>(dlsym(lib, symbol))) {
    *slot = function;
  }
}
