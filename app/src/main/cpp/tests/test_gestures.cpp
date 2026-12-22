// PC test harness: exports the gesture code for test_gestures.py.
#include "../gestures.h"
extern "C" { int _fltused = 0; }
static Gestures g;
struct Rec { int kind; float a, b; };
static Rec rec[4096];
static int count;
static void add(int k, float a, float b) { if (count < 4096) rec[count++] = {k, a, b}; }
#define API extern "C" __declspec(dllexport)
API void reset() {
  g = Gestures();
  count = 0;
  g.width = 2000; g.height = 1000; g.cx = 1000; g.cy = 500; g.dp = 2;
  g.out = {nullptr, [](void *, float x, float y) { add(0, x, y); }, [](void *, int b, bool d) { add(1, float(b), d); },
           [](void *, int z) { add(2, float(z), 0); }, [](void *, int ms) { add(3, float(ms), 0); }, [](void *) { add(4, 0, 0); }};
}
API void down(const Pointer *p, int n, long long t) { g.onDown(p, n, t); }
API void move(const Pointer *p, int n, long long t) { g.onMove(p, n, t); }
API void up(int n, long long t) { g.onUp(n, t); }
API void timer() { g.onTimer(); }
API void cancel() { g.onCancel(); }
API int held() { return g.buttonHeld(); }
API int take(Rec *out) { int n = count; for (int i = 0; i < n; i++) out[i] = rec[i]; count = 0; return n; }
