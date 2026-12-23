package org.breathoffire2.companion;

/** java -ea, no framework: the CRT look on every picture height a phone can have. */
public final class CrtPatternTest {
    private static int checks;
    private static void check(boolean ok, String what) { checks++; if (!ok) throw new AssertionError(what); }

    public static void main(String[] args) {
        for (int look = CrtPattern.SCANLINES; look <= CrtPattern.OLD_TV; look++) for (int lines : new int[] {224, 239}) for (int h = 200; h <= 2200; h += 37) {
            final int w = CrtPattern.width(look); final int[] p = CrtPattern.build(look, h, lines);
            final String at = look + " " + h + " rows, " + lines + " lines";
            check(p.length == w * h, at + ": size");
            // Nothing may stand out as a band: every line of the picture must be darkened by the same amount, within a little.
            final float rows = h / (float) lines; float least = 1, most = 0;
            for (int n = 8; n < lines - 8; n += 8) {
                float sum = 0; int count = 0;
                for (int y = Math.round((n - 8) * rows); y < Math.round(n * rows); y++, count++) sum += (p[y * w] >>> 24) / 255f;
                least = Math.min(least, sum / count); most = Math.max(most, sum / count);
            }
            check(most - least < 0.03f, at + ": bands, " + least + " to " + most);
            check(most <= CrtPattern.depth(rows) * 0.5f + 0.05f, at + ": too dark, " + most);
            if (rows >= 3.2f) {
                int low = 255, high = 0;
                for (int y = 0; y < h; y++) { low = Math.min(low, p[y * w] >>> 24); high = Math.max(high, p[y * w] >>> 24); }
                check(high - low > 60, at + ": no scanlines to see");
            }
        }
        check(CrtPattern.depth(1) == 0, "no gap where there is no room for one");
        System.out.println("CrtPattern: " + checks + " checks passed");
    }
}
