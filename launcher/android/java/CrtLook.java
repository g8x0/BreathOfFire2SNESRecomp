package org.breathoffire2.companion;

import android.annotation.SuppressLint;
import android.graphics.Bitmap;
import android.graphics.BitmapShader;
import android.graphics.Canvas;
import android.graphics.Matrix;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.RectF;
import android.graphics.Shader;
import android.view.View;

/**
 * The CRT look: a still pattern over the picture, under the touch controls. The engine's shaders need desktop OpenGL. It is
 * drawn again only when the choice or the picture's place changes, so it costs next to nothing.
 */
@SuppressLint("ViewConstructor")
final class CrtLook extends View {
    private final GameActivity game;
    private final Paint pattern = new Paint(), corners = new Paint(), black = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path frame = new Path();
    private final RectF at = new RectF();
    private int look, lines, height;

    CrtLook(GameActivity game) {
        super(game);
        this.game = game;
        black.setColor(0xFF000000);
        setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_NO);
        post(poll);
    }

    /** The choice can change in the settings menu, and the picture's place with the width, a rotation or a fold. */
    private final Runnable poll = new Runnable() {
        @Override public void run() {
            int[] v = null;
            try { v = GameActivity.nativeLook(); } catch (UnsatisfiedLinkError ignored) { }
            if (v != null && v.length == 6) take(v);
            postDelayed(this, 200);
        }
    };

    private void take(int[] v) {
        final View s = game.picture();
        final boolean on = v[0] != CrtPattern.OFF && v[1] > 0 && s != null && s.getWidth() > 0 && v[4] > v[2] && v[5] > v[3];
        if (!on) { if (look != CrtPattern.OFF) { look = CrtPattern.OFF; pattern.setShader(null); invalidate(); } return; }
        final float w = s.getWidth() / 65536f, h = s.getHeight() / 65536f;
        final int l = s.getLeft() + Math.round(v[2] * w), t = s.getTop() + Math.round(v[3] * h),
                r = s.getLeft() + Math.round(v[4] * w), b = s.getTop() + Math.round(v[5] * h);
        if (b <= t || r <= l || look == v[0] && lines == v[1] && at.left == l && at.top == t && at.right == r && at.bottom == b) return;
        look = v[0]; lines = v[1]; height = b - t; at.set(l, t, r, b);
        final Bitmap tile = Bitmap.createBitmap(CrtPattern.build(look, height, lines), CrtPattern.width(look), height, Bitmap.Config.ARGB_8888);
        final BitmapShader shader = new BitmapShader(tile, Shader.TileMode.REPEAT, Shader.TileMode.CLAMP);
        final Matrix m = new Matrix(); m.setTranslate(l, t); shader.setLocalMatrix(m);
        pattern.setShader(shader); pattern.setFilterBitmap(false);
        corners.setShader(new RadialGradient(at.centerX(), at.centerY(), (float) Math.hypot(at.width(), at.height()) / 2,
                new int[] {0, 0, 0x60000000}, new float[] {0, 0.6f, 1}, Shader.TileMode.CLAMP));
        final float round = Math.min(at.width(), at.height()) * 0.035f;
        frame.rewind(); frame.setFillType(Path.FillType.EVEN_ODD);
        frame.addRect(at, Path.Direction.CW); frame.addRoundRect(at, round, round, Path.Direction.CW);
        invalidate();
    }

    @Override protected void onDraw(Canvas c) {
        if (look == CrtPattern.OFF) return;
        c.drawRect(at, pattern);
        if (look != CrtPattern.OLD_TV) return;
        c.drawRect(at, corners);
        c.drawPath(frame, black);
    }
}
