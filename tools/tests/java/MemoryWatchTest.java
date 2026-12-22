package com.epai.oblender;

/** Compile together with MemoryWatch.java; see docs/BUILD.md. */
public class MemoryWatchTest {
    private static final long MB = 1 << 20, LIMIT = 200 * MB;

    private static void expect(boolean ok, String what) {
        if (!ok) {
            throw new AssertionError(what);
        }
    }

    public static void main(String[] args) {
        MemoryWatch.Rule rule = new MemoryWatch.Rule();
        for (int t = 0; t < 100; t++) {
            expect(!rule.shouldWarn(250 * MB, LIMIT, t * 3000L), "enough memory");
        }
        for (int t = 100; t < 200; t++) {
            expect(!rule.shouldWarn((t % 2 == 0 ? 100 : 900) * MB, LIMIT, t * 3000L), "short dips");
        }
        rule = new MemoryWatch.Rule();
        int warnings = 0;
        for (int t = 0; t <= 100; t++) {  // Five minutes with little memory.
            boolean warn = rule.shouldWarn(240 * MB, LIMIT, t * 3000L);
            expect(t != 1 || warn, "warns after two readings, also right after the phone started");
            warnings += warn ? 1 : 0;
        }
        expect(warnings == 3, "repeats every two minutes: " + warnings);
        rule = new MemoryWatch.Rule();
        rule.shouldWarn(100 * MB, LIMIT, 0);
        expect(rule.shouldWarn(100 * MB, LIMIT, 3000), "first");
        rule.shouldWarn(900 * MB, LIMIT, 6000);
        rule.shouldWarn(100 * MB, LIMIT, 9000);
        expect(!rule.shouldWarn(100 * MB, LIMIT, 12000), "no flood when it goes up and down");
        System.out.println("low memory warning: ok");
    }
}
