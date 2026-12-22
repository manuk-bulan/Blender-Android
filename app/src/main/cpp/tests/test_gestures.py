"""Tests for gestures.h. Usage: python test_gestures.py <dll built from test_gestures.cpp>"""
import ctypes as C, math, sys

class P(C.Structure): _fields_ = [("id", C.c_int), ("x", C.c_float), ("y", C.c_float)]
class R(C.Structure): _fields_ = [("kind", C.c_int), ("a", C.c_float), ("b", C.c_float)]
d = C.CDLL(sys.argv[1]); buf = (R * 4096)()
for f in ("down", "move"): getattr(d, f).argtypes = [C.POINTER(P), C.c_int, C.c_longlong]
d.up.argtypes = [C.c_int, C.c_longlong]
ps = lambda *a: ((P * len(a))(*[P(i, x, y) for i, (x, y) in enumerate(a)]), len(a))
down = lambda t, *a: d.down(*ps(*a), t)
move = lambda t, *a: d.move(*ps(*a), t)
def take(timers=False):
    n = d.take(buf); K = ("move", "button", "wheel", "timer", "toggle")
    return [(K[r.kind], r.a, r.b) for r in buf[:n] if timers or r.kind != 3]
btn = lambda ev: [(int(a), bool(b)) for k, a, b in ev if k == "button"]
L, M, RB = 1, 2, 3
def test(f):
    d.reset(); f(); print("ok  ", f.__name__)

@test
def one_finger_moves_cursor_without_clicking():
    down(0, (300, 300))
    for i in range(1, 21): move(i * 16, (300 + i * 10, 300))
    d.up(0, 400); ev = take()
    assert not btn(ev) and ev[-1][1] > 1000 and ev[-1][2] == 500, ev[-1]

@test
def finger_jitter_does_not_move():
    down(0, (300, 300)); move(20, (305, 304)); assert take() == []

@test
def cursor_stays_on_screen():
    down(0, (1900, 900)); t = 0
    for i in range(400): t += 16; move(t, (1900 - i * 40, 900 - i * 40))
    assert take()[-1][1:] == (0, 0)

@test
def tap_is_left_click():
    down(0, (300, 300)); d.up(0, 80); ev = take(True)
    assert btn(ev) == [(L, True)] and ("timer", 200, 0) in ev
    d.timer(); assert btn(take()) == [(L, False)] and not d.held()

@test
def long_touch_does_not_click():
    down(0, (300, 300)); d.up(0, 900); assert take() == []

@test
def double_tap():
    down(0, (300, 300)); d.up(0, 80); down(160, (302, 300)); d.up(0, 230)
    assert btn(take()) == [(L, True), (L, False)] * 2 and not d.held()

@test
def tap_then_slide_drags_with_one_press():
    down(0, (300, 300)); d.up(0, 80); down(160, (300, 300))
    for i in range(1, 20): move(160 + i * 16, (300 + i * 10, 300))
    ev = take(); assert btn(ev) == [(L, True)] and any(k == "move" for k, *_ in ev)
    d.up(0, 600); assert btn(take()) == [(L, False)]

@test
def two_finger_tap_is_right_click():
    down(0, (300, 300)); down(30, (300, 300), (500, 300)); d.up(1, 100); d.up(0, 110)
    assert btn(take()) == [(RB, True), (RB, False)]

@test
def two_finger_drag_orbits_past_edge_and_returns():
    down(0, (300, 300)); down(30, (300, 300), (500, 300))
    for i in range(1, 80): move(30 + i * 16, (300 + i * 20, 300), (500 + i * 20, 300))
    ev = take(); assert btn(ev) == [(M, True)] and ev[-1][1] > 2000 and not any(k == "wheel" for k, *_ in ev)
    d.up(1, 1500); d.up(0, 1510); ev = take()
    assert ev[0][:2] == ("button", M) and ev[0][2] == 0 and ev[1] == ("move", 1000, 500), ev

def pinch(sign):
    a, b = (500, 1100) if sign < 0 else (780, 820)
    down(0, (a, 300)); down(30, (a, 300), (b, 300))
    for i in range(1, 26): move(30 + i * 16, (a - sign * i * 10, 300), (b + sign * i * 10, 300))
    d.up(1, 900); d.up(0, 910); return take()

@test
def pinch_zooms():
    ev = pinch(1); assert len(ev) > 5 and all(e[:2] == ("wheel", 1) for e in ev), ev
    d.reset(); ev = pinch(-1); assert len(ev) > 5 and all(e[:2] == ("wheel", -1) for e in ev), ev

@test
def three_finger_tap_toggles_mode_only():
    a, b, c = (300, 300), (400, 300), (500, 300)
    down(0, a); down(20, a, b); down(40, a, b, c); d.up(2, 120); d.up(1, 130); d.up(0, 140)
    assert [e[0] for e in take()] == ["toggle"]

@test
def second_finger_or_cancel_releases_drag():
    for end in (lambda: down(300, (340, 300), (600, 300)), d.cancel):
        d.reset(); down(0, (300, 300)); d.up(0, 80); down(160, (300, 300)); move(200, (340, 300)); move(216, (350, 300))
        assert d.held(); end(); assert not d.held() and btn(take()) == [(L, True), (L, False)]

@test
def random_input_never_leaves_a_button_stuck():
    import random; r = random.Random(1)
    for _ in range(3000):
        n = t = 0; pressed = 0
        for _ in range(r.randint(3, 25)):
            t += r.randint(1, 150); q = [(r.randint(0, 2000), r.randint(0, 1000)) for _ in range(4)]; k = r.random()
            if n == 0 or (k < .25 and n < 4): n += 1; down(t, *q[:n])
            elif k < .7: move(t, *q[:n])
            else: n -= 1; d.up(n, t)
            if r.random() < .1 and n == 0: d.timer()
        while n: n -= 1; t += 10; d.up(n, t)
        d.timer()
        for b, dn in btn(take()): pressed += 1 if dn else -1; assert pressed in (0, 1)
        assert pressed == 0 and not d.held()
print("all passed")
