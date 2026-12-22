// Linux: clang++ -std=c++17 -O1 -g -pthread test_spill.cpp ../spill.cpp -o test_spill
//   ./test_spill <folder> [rounds]     correctness
//   ./test_spill <folder> big <MB>     large data in the file; run it in a cgroup with less memory than that
//   ./test_spill <folder> plain <MB>   the same with malloc, which the system should end
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../spill.h"

#define CHECK(x) \
  do { \
    if (!(x)) { \
      printf("FAILED line %d: %s\n", __LINE__, #x); \
      exit(1); \
    } \
  } while (0)

static const size_t MB = 1 << 20;
static int rounds = 20000;

static bool isZero(const char *p, size_t n) { return n == 0 || (p[0] == 0 && memcmp(p, p + 1, n - 1) == 0); }

static void *worker(void *arg) {
  unsigned seed = unsigned(uintptr_t(arg));
  struct Block { char *p; size_t n; char v; } blocks[64] = {};
  for (int i = 0; i < rounds; i++) {
    Block &b = blocks[rand_r(&seed) % 64];
    if (b.p) {
      CHECK(b.p[0] == b.v && memcmp(b.p, b.p + 1, b.n - 1) == 0);  // Nobody else wrote here.
      spillFree(b.p);
      b.p = nullptr;
    }
    else {
      b.n = SPILL_MIN + rand_r(&seed) % (rand_r(&seed) % 8 ? 100000 : 2000000);
      b.v = char(1 + rand_r(&seed) % 120);
      b.p = static_cast<char *>(spillAlloc(b.n));
      if (b.p) {  // Null when full.
        CHECK(spillOwns(b.p) && spillOwns(b.p + b.n - 1) && isZero(b.p, b.n));
        memset(b.p, b.v, b.n);
      }
    }
  }
  for (Block &b : blocks) {
    if (b.p) {
      spillFree(b.p);
    }
  }
  return nullptr;
}

int main(int argc, char **argv) {
  CHECK(argc >= 2);
  rounds = argc == 3 ? atoi(argv[2]) : rounds;
  const bool plain = argc == 4 && strcmp(argv[2], "plain") == 0;
  if (argc == 4) {
    const size_t count = size_t(atoi(argv[3])) / 4, words = 4 * MB / 8;
    CHECK(plain || spillInit(argv[1], (count + 1) * 4 * MB, SIZE_MAX / 2));
    auto **parts = static_cast<uint64_t **>(calloc(count, sizeof(void *)));
    for (size_t i = 0; i < count; i++) {
      parts[i] = static_cast<uint64_t *>(plain ? malloc(4 * MB) : spillAlloc(4 * MB));
      CHECK(parts[i]);
      for (size_t k = 0; k < words; k++) {
        parts[i][k] = i * words + k;
      }
    }
    for (size_t i = 0; i < count; i++) {
      for (size_t k = 0; k < words; k++) {
        CHECK(parts[i][k] == i * words + k);
      }
    }
    printf("%s MB written and read back: ok\n", argv[3]);
    return 0;
  }

  CHECK(!spillInit("/proc", 64 * MB, 0) && !spillAlloc(MB) && !spillOwns(argv) && !spillOwns(nullptr));
  CHECK(spillInit(argv[1], 64 * MB, SIZE_MAX / 2));  // As if RAM were always short.
  char stack;
  CHECK(!spillOwns(nullptr) && !spillOwns(&stack) && !spillAlloc(SPILL_MIN - 1) && !spillAlloc(65 * MB));
  void *all = spillAlloc(64 * MB);
  CHECK(all && !spillAlloc(SPILL_MIN));
  spillFree(all);
  char *a = static_cast<char *>(spillAlloc(20 * MB)), *b = static_cast<char *>(spillAlloc(20 * MB)),
       *c = static_cast<char *>(spillAlloc(20 * MB));
  CHECK(a && b && c && uintptr_t(b) % SPILL_MIN == 0);
  spillFree(a);
  spillFree(c);
  CHECK(!spillAlloc(41 * MB));
  spillFree(b);
  CHECK(spillUsed() == 0 && (all = spillAlloc(64 * MB)));  // Joined again.
  spillFree(all);
  pthread_t threads[6];
  for (int i = 0; i < 6; i++) {
    pthread_create(&threads[i], nullptr, worker, reinterpret_cast<void *>(uintptr_t(i + 1)));
  }
  for (pthread_t t : threads) {
    pthread_join(t, nullptr);
  }
  CHECK(spillUsed() == 0 && (all = spillAlloc(64 * MB)) && isZero(static_cast<char *>(all), 64 * MB));
  puts("spill: ok");
}
