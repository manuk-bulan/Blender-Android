// Touchpad-style gestures -> mouse actions. No dependencies, so it can be tested on a PC.
#pragma once

enum Button { BTN_LEFT = 1, BTN_MIDDLE = 2, BTN_RIGHT = 3 };  // GHOST button numbers.

struct MouseOut {
  void *user;
  void (*move)(void *user, float x, float y);
  void (*button)(void *user, int button, bool down);
  void (*wheel)(void *user, int steps);  // > 0 zooms in.
  void (*timer)(void *user, int ms);     // Call onTimer() after ms; 0 cancels.
  void (*toggleMode)(void *user);
};

struct Pointer {
  int id;
  float x, y;
};

class Gestures {
 public:
  MouseOut out{};
  float dp = 1.0f;  // Pixels per dp.
  float width = 1.0f, height = 1.0f;
  float cx = 0.0f, cy = 0.0f;  // Cursor.

  // All pointers currently touching, including the one that just went down.
  void onDown(const Pointer *p, int n, long long ms) {
    if (n == 1) {
      if (state == HELD) {
        out.timer(out.user, 0);
        state = DRAG_MAYBE;
      }
      else {
        releaseAll();
        state = ONE;
      }
      downTime = ms;
      startX = lastX = p[0].x;
      startY = lastY = p[0].y;
      lastTime = ms;
      return;
    }
    if (n == 2 && (state == ONE || state == MOVING || state == DRAG_MAYBE || state == DRAG)) {
      releaseAll();
      state = TWO;
      two(p, startX, startY, startDist);
      lastX = startX;
      lastY = startY;
      return;
    }
    if (n == 3 && state == TWO) {
      state = THREE;
      for (int i = 0; i < 3; i++) {
        three[i] = p[i];
      }
      return;
    }
    endMulti();
    state = DONE;
  }

  void onMove(const Pointer *p, int n, long long ms) {
    if (n == 1) {
      const float x = p[0].x, y = p[0].y;
      if (state == ONE || state == DRAG_MAYBE) {
        if (dist(x - startX, y - startY) < SLOP * dp) {
          return;
        }
        state = (state == ONE) ? MOVING : DRAG;
        lastX = x;
        lastY = y;
        lastTime = ms;
        return;
      }
      if (state == MOVING || state == DRAG) {
        const float dx = x - lastX, dy = y - lastY;
        const float dt = ms > lastTime ? float(ms - lastTime) : 1.0f;
        float gain = 1.0f + 0.7f * dist(dx, dy) / dp / dt;  // Precise when slow, quick when fast.
        gain = gain > 2.6f ? 2.6f : gain;
        lastX = x;
        lastY = y;
        lastTime = ms;
        if (dx != 0.0f || dy != 0.0f) {
          moveTo(clamp(cx + dx * gain, width - 1.0f), clamp(cy + dy * gain, height - 1.0f));
        }
      }
      return;
    }
    if (n == 2 && (state == TWO || state == ORBIT || state == PINCH)) {
      float x, y, d;
      two(p, x, y, d);
      if (state == TWO) {
        const float spread = d > startDist ? d - startDist : startDist - d;
        const float shift = dist(x - startX, y - startY);
        if (spread > PINCH_SLOP * dp && spread > shift) {
          state = PINCH;
          lastDist = d;
        }
        else if (shift > SLOP * dp) {
          state = ORBIT;
          homeX = cx;
          homeY = cy;
          press(BTN_MIDDLE);
        }
        lastX = x;
        lastY = y;
        return;
      }
      if (state == ORBIT) {
        const float dx = x - lastX, dy = y - lastY;
        lastX = x;
        lastY = y;
        if (dx != 0.0f || dy != 0.0f) {
          moveTo(cx + dx, cy + dy);  // Not clamped: orbiting must not stop at the screen edge.
        }
        return;
      }
      const float step = PINCH_STEP * dp;
      while (d - lastDist >= step) {
        out.wheel(out.user, 1);
        lastDist += step;
      }
      while (lastDist - d >= step) {
        out.wheel(out.user, -1);
        lastDist -= step;
      }
      return;
    }
    if (state == THREE && n == 3) {
      for (int i = 0; i < 3; i++) {
        if (dist(p[i].x - three[i].x, p[i].y - three[i].y) > SLOP * 1.5f * dp) {
          state = DONE;
        }
      }
    }
  }

  // n: fingers still touching after this one is lifted.
  void onUp(int n, long long ms) {
    const bool quick = ms - downTime <= TAP_MS;
    if (n > 0) {
      if (state == TWO && quick) {
        press(BTN_RIGHT);
        release();
      }
      else if (state == THREE && quick) {
        out.toggleMode(out.user);
      }
      endMulti();
      state = DONE;
      return;
    }
    if (state == ONE && quick) {
      // Keep the button down briefly: touching again at once turns the tap into a drag.
      press(BTN_LEFT);
      state = HELD;
      out.timer(out.user, HOLD_MS);
      return;
    }
    const bool secondTap = state == DRAG_MAYBE && quick;
    releaseAll();
    if (secondTap) {
      press(BTN_LEFT);
      release();
    }
    state = IDLE;
  }

  void onTimer() {
    if (state == HELD) {
      release();
      state = IDLE;
    }
  }

  void onCancel() {
    releaseAll();
    state = IDLE;
  }

  bool buttonHeld() const { return held != 0; }

 private:
  enum State { IDLE, ONE, MOVING, HELD, DRAG_MAYBE, DRAG, TWO, ORBIT, PINCH, THREE, DONE };
  static constexpr float SLOP = 8.0f, PINCH_SLOP = 16.0f, PINCH_STEP = 20.0f;  // dp
  static constexpr int TAP_MS = 280, HOLD_MS = 200;

  State state = IDLE;
  int held = 0;
  long long downTime = 0, lastTime = 0;
  float startX = 0, startY = 0, lastX = 0, lastY = 0, startDist = 0, lastDist = 0;
  float homeX = 0, homeY = 0;
  Pointer three[3] = {};

  static float dist(float x, float y) { return __builtin_sqrtf(x * x + y * y); }
  static float clamp(float v, float hi) { return v < 0.0f ? 0.0f : (v > hi ? hi : v); }
  static void two(const Pointer *p, float &x, float &y, float &d) {
    x = (p[0].x + p[1].x) * 0.5f;
    y = (p[0].y + p[1].y) * 0.5f;
    d = dist(p[0].x - p[1].x, p[0].y - p[1].y);
  }
  void moveTo(float x, float y) {
    cx = x;
    cy = y;
    out.move(out.user, x, y);
  }
  void press(int button) {
    held = button;
    out.button(out.user, button, true);
  }
  void release() {
    if (held) {
      const int button = held;
      held = 0;
      out.button(out.user, button, false);
    }
  }
  void endMulti() {
    const bool orbit = state == ORBIT;
    release();
    if (orbit) {
      moveTo(homeX, homeY);  // After the release, so the view does not turn back.
    }
  }
  void releaseAll() {
    if (state == HELD) {
      out.timer(out.user, 0);
    }
    endMulti();
  }
};
