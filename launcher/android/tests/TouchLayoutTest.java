package org.breathoffire2.companion;

/** java -ea, no framework: every size a phone or tablet can be, plus the pad's directions and the saved format. */
public final class TouchLayoutTest {
    static int checks;
    static void check(boolean ok, String what) { checks++; if (!ok) throw new AssertionError(what); }
    public static void main(String[] a) {
        final int[][] sizes = {{640, 320}, {800, 360}, {915, 412}, {960, 432}, {1280, 800}, {1024, 768}, {320, 568}, {360, 800}, {412, 915}, {600, 960}, {707, 823}, {690, 829}, {851, 883}, {768, 1024}};
        for (int[] z : sizes) for (int flip = 0; flip < 2; flip++) for (float size : new float[] {0.8f, 1, 1.3f}) {
            final TouchLayout t = new TouchLayout(); final int form = TouchLayout.formFor(z[0], z[1]); final String at = z[0] + "x" + z[1] + " size " + size;
            t.defaults(form); t.mirrored = flip == 1; t.userScale = size; t.place(1, 12, 2, z[0] - 12, z[1] - 10);
            for (TouchLayout.Item i : t.items) {
                check(i.cx - i.hw >= 11.9f && i.cx + i.hw <= z[0] - 11.9f && i.cy - i.hh >= 1.9f && i.cy + i.hh <= z[1] - 9.9f, at + ": " + TouchLayout.NAMES[i.id] + " leaves the screen");
                if (i.id != TouchLayout.PAD) check(t.hit(i.cx, i.cy, TouchLayout.UNKNOWN) == i, at + ": the middle of " + TouchLayout.NAMES[i.id] + " is another button");
                if (size > 1) continue;
                for (TouchLayout.Item j : t.items) if (j.id > i.id)
                    check(Math.abs(i.cx - j.cx) >= i.hw + j.hw - 0.5f || Math.abs(i.cy - j.cy) >= i.hh + j.hh - 0.5f, at + ": " + TouchLayout.NAMES[i.id] + " overlaps " + TouchLayout.NAMES[j.id]);
            }
            final String saved = t.encode(); final TouchLayout u = new TouchLayout(); u.defaults(form); check(u.decode(saved) && u.encode().equals(saved), "round trip");
            final TouchLayout.Item b = t.items[TouchLayout.B]; final float bx = b.cx - 30, by = b.cy - 20; t.moveTo(b, bx, by);
            check(Math.abs(b.cx - bx) <= 2.6f && Math.abs(b.cy - by) <= 2.6f, at + ": a dragged button lands where it was dropped");
        }
        // Upright: the picture is as wide as the screen, an unfolded phone's too, and every button is below it.
        for (int[] z : new int[][] {{320, 568}, {360, 800}, {412, 915}, {600, 960}, {800, 1280}, {707, 823}, {690, 829}, {851, 883}, {768, 1024}}) for (int top : new int[] {0, 30}) {
            final TouchLayout p = new TouchLayout(); final int form = TouchLayout.formFor(z[0], z[1]), high = TouchLayout.pictureHeight(form, z[0] * 2, z[1] * 2, top * 2, 2); final String at = z[0] + "x" + z[1];
            p.defaults(form); p.place(2, 8, top * 2 + 4, z[0] * 2 - 8, z[1] * 2 - 20);
            if (z[0] > 320) check(high * 4 / 3f >= z[0] * 2 * 0.95f, at + ": the picture is " + Math.round(high * 400 / 3f / (z[0] * 2)) + "% as wide as the screen");
            for (TouchLayout.Item i : p.items) check(i.cy - i.hh >= top * 2 + high, at + ": " + TouchLayout.NAMES[i.id] + " covers the picture");
        }
        final TouchLayout t = new TouchLayout(); t.defaults(0);
        for (String bad : new String[] {null, "", "1", "2;0,0,1,0", "1;a,b,c,d", t.encode().replace("1.0", "NaN")}) check(!t.decode(bad), "accepted a broken layout: " + bad);
        check(TouchLayout.direction(50, 5, 10, 0) == TouchLayout.RIGHT && TouchLayout.direction(-50, 5, 10, 0) == TouchLayout.LEFT, "left and right");
        check(TouchLayout.direction(5, 50, 10, 0) == TouchLayout.DOWN && TouchLayout.direction(5, -50, 10, 0) == TouchLayout.UP, "up and down");
        check(TouchLayout.direction(3, 3, 10, TouchLayout.UP) == 0, "dead zone");
        check(TouchLayout.direction(50, 55, 10, TouchLayout.RIGHT) == TouchLayout.RIGHT && TouchLayout.direction(50, 80, 10, TouchLayout.RIGHT) == TouchLayout.DOWN, "resistance at the border");
        for (int id = 0; id < TouchLayout.COUNT; id++) {
            check(TouchLayout.shownIn(id, TouchLayout.UNKNOWN) && TouchLayout.shownIn(id, TouchLayout.FIELD), "every button where the screen is not known, and on the field");
            for (int s = 0; s <= TouchLayout.GUIDE; s++) for (int run = 0; run < 3; run++)
                check(!TouchLayout.isFace(id) || !TouchLayout.shownIn(id, s) || !TouchLayout.label(id, s, run).isEmpty(), "a face button without a word");
        }
        for (int s = 0; s <= TouchLayout.GUIDE; s++) check(TouchLayout.shownIn(TouchLayout.PAD, s) && TouchLayout.shownIn(TouchLayout.A, s) && TouchLayout.shownIn(TouchLayout.B, s), "pad, A and B on every screen");
        check(TouchLayout.shownIn(TouchLayout.X, TouchLayout.PANEL) && !TouchLayout.shownIn(TouchLayout.SYSTEM, TouchLayout.PANEL) && !TouchLayout.shownIn(TouchLayout.Y, TouchLayout.BATTLE), "buttons per screen");
        check(TouchLayout.label(TouchLayout.B, TouchLayout.FIELD, TouchLayout.RUN_HOLD).equals("Run") && TouchLayout.label(TouchLayout.B, TouchLayout.FIELD, TouchLayout.RUN_ALWAYS).equals("Walk")
                && TouchLayout.label(TouchLayout.B, TouchLayout.FIELD, TouchLayout.RUN_OFF).equals("B"), "B says what the Run setting makes it do");
        check(TouchLayout.bits(TouchLayout.MAP, TouchLayout.UNKNOWN) == TouchLayout.SNES_START && TouchLayout.label(TouchLayout.MAP, TouchLayout.UNKNOWN, 0).equals("START"), "START on the title");
        for (int s = 1; s <= TouchLayout.GUIDE; s++) check(TouchLayout.bits(TouchLayout.MAP, s) == TouchLayout.SNES_SELECT && !TouchLayout.letters(TouchLayout.MAP, s).equals("START"), "Select everywhere else");
        System.out.println("TouchLayout: " + checks + " checks passed");
    }
}
