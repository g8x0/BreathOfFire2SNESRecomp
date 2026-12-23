package org.breathoffire2.companion;

/**
 * The CRT look's pattern, without anything of Android so that a computer can test it. It lies over the picture, so it can
 * only darken and add a little light: a shader's multiplying is not possible there.
 */
final class CrtPattern {
    static final int OFF = 0, SCANLINES = 1, OLD_TV = 2;
    static final int STRIPES = 3;                    // columns that repeat: magenta, green, dark
    private static final float LINE = 0.55f, GAP = 0.24f, GLOW = 0.03f;

    private CrtPattern() { }

    /** How dark the gap between two lines gets. Below about three rows a line there is no room for a gap. */
    static float depth(float rowsPerLine) { return LINE * Math.max(0, Math.min(1, (rowsPerLine - 1.4f) / 1.8f)); }

    static int width(int look) { return look == OLD_TV ? STRIPES : 1; }

    /** Colours (not premultiplied), width(look) x height, for a picture of so many lines. */
    static int[] build(int look, int height, int lines) {
        final int w = width(look), samples = 8;
        final int[] out = new int[w * height];
        final float step = (float) lines / height, deep = depth(height / (float) lines);
        for (int y = 0; y < height; y++) {
            // Averaged over the row: where the rows do not divide evenly by the lines, a single sample would make bands.
            float dark = 0;
            for (int s = 0; s < samples; s++) dark += 0.5f + 0.5f * (float) Math.cos(2 * Math.PI * (y + (s + 0.5f) / samples) * step);
            dark = dark / samples * deep;
            for (int x = 0; x < w; x++) {
                final boolean stripes = w == STRIPES;
                final float a = stripes && x == 2 ? 1 - (1 - dark) * (1 - GAP) : dark;
                final float r = stripes && x == 0 ? GLOW * (1 - dark) : 0, g = stripes && x == 1 ? GLOW * (1 - dark) : 0;
                out[y * w + x] = color(Math.max(a, Math.max(r, g)), r, g, r);
            }
        }
        return out;
    }

    /** Alpha and the light to add, as an ordinary colour. */
    private static int color(float a, float r, float g, float b) {
        if (a <= 0) return 0;
        return Math.round(a * 255) << 24 | Math.round(Math.min(1, r / a) * 255) << 16 | Math.round(Math.min(1, g / a) * 255) << 8 | Math.round(Math.min(1, b / a) * 255);
    }
}
