package com.estudio.sevenphases;

import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Shader;
import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import android.opengl.GLUtils;
import java.util.Locale;
import javax.microedition.khronos.egl.EGL10;
import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.egl.EGLDisplay;
import javax.microedition.khronos.opengles.GL10;

/** Fondo con Canvas (sólo al cambiar un ajuste) y espectro con scene.c. */
final class SpectrumView extends GLSurfaceView implements GLSurfaceView.Renderer {
    private static final int[] DECADE = {25, -40, 50, -60, -70, -80, -90, 100, 200, -300, -400, 500, -600, -700, -800, -900,
            1000, 2000, -3000, -4000, 5000, -6000, -7000, -8000, -9000, 10000, 20000}; // negativo = sin número
    private static final double[] OCTAVE = {31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};

    final float scale;
    volatile boolean frozen;
    private volatile Look look;          // null hasta tener estado
    private Look painted;                // hilo de GL
    private int width, height, texture;
    private boolean ready;

    /** Copia inmutable de lo que necesita el fondo. */
    private static final class Look {
        int[] values, colors;
    }

    SpectrumView(Context c) {
        super(c);
        scale = c.getResources().getDisplayMetrics().density;
        setEGLContextClientVersion(2);
        setEGLConfigChooser((egl, display) -> {
            EGLConfig best = choose(egl, display, 4); // 4x suaviza las curvas
            return best != null ? best : choose(egl, display, 0);
        });
        setPreserveEGLContextOnPause(true);
        setRenderer(this);
        setRenderMode(RENDERMODE_WHEN_DIRTY);
    }

    private static EGLConfig choose(EGL10 egl, EGLDisplay display, int samples) {
        int[] want = {EGL10.EGL_RENDERABLE_TYPE, 4 /* ES2 */, EGL10.EGL_RED_SIZE, 8, EGL10.EGL_GREEN_SIZE, 8, EGL10.EGL_BLUE_SIZE, 8,
                EGL10.EGL_SAMPLE_BUFFERS, samples > 0 ? 1 : 0, EGL10.EGL_SAMPLES, samples, EGL10.EGL_NONE};
        EGLConfig[] found = new EGLConfig[1];
        int[] count = new int[1];
        return egl.eglChooseConfig(display, want, found, 1, count) && count[0] > 0 ? found[0] : null;
    }

    void update(Remote r) {
        Look l = new Look();
        l.values = r.values.clone();
        l.colors = r.colors.clone();
        look = r.hasState ? l : null;
        requestRender();
    }

    @Override public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        ready = Native.glInit();
        texture = 0;
        painted = null;
    }

    @Override public void onSurfaceChanged(GL10 gl, int w, int h) {
        width = w;
        height = h;
        painted = null;
        GLES20.glViewport(0, 0, w, h);
    }

    @Override public void onDrawFrame(GL10 gl) {
        Look l = look;
        if (!ready || l == null) {
            GLES20.glClearColor(0, 0, 0, 1);
            GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT);
            return;
        }
        int w = (int) (width / scale), h = (int) (height / scale);
        if (l != painted) {
            paintBackground(l, w, h);
            painted = l;
        }
        Native.glDraw(w, h, texture, scale, frozen);
    }

    private void paintBackground(Look l, int w, int h) {
        Bitmap b = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
        Canvas g = new Canvas(b);
        g.scale(width / (float) w, height / (float) h);
        Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        p.setShader(new LinearGradient(0, 0, w, h, l.colors[Remote.BKG_TOP] | 0xff000000, l.colors[Remote.BKG_BOTTOM] | 0xff000000, Shader.TileMode.CLAMP));
        g.drawRect(0, 0, w, h, p);
        p.setShader(null);

        int[] r = new int[4];
        Native.layout(w, h, r);
        float x0 = r[0], y0 = r[1], x1 = r[0] + r[2], y1 = r[1] + r[3];
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(1);
        p.setColor(l.colors[Remote.GRID_BORDER]);
        g.drawRect(x0 + .5f, y0 + .5f, x1 - .5f, y1 - .5f, p);

        Paint line = new Paint(p), text = new Paint(Paint.ANTI_ALIAS_FLAG);
        line.setColor(l.colors[Remote.GRID_LINE]);
        text.setColor(l.colors[Remote.GRID_LABEL]);
        text.setTextSize(11);
        float middle = -(text.ascent() + text.descent()) / 2;

        boolean octaves = l.values[Remote.FREQ_GRID] == 1;
        float lastLabel = -100;
        for (int i = 0; i < (octaves ? OCTAVE.length : DECADE.length); i++) {
            double f = octaves ? OCTAVE[i] : Math.abs(DECADE[i]);
            float x = (float) Native.freqX(w, h, f);
            if (x <= x0 || x >= x1) continue;
            g.drawLine(x + .5f, y0 + 1, x + .5f, y1 - 1, line);
            if ((octaves || DECADE[i] > 0) && x - lastLabel > 26) { // en vertical no caben todos
                String s = f < 1000 ? String.format(Locale.US, "%.0f", f) : String.format(Locale.US, "%.0fk", f / 1000);
                text.setTextAlign(Paint.Align.CENTER);
                g.drawText(s, x, y1 + 11 + middle, text);
                lastLabel = x;
            }
        }

        int top = l.values[Remote.LEVEL_CEIL], grid = l.values[Remote.LEVEL_GRID];
        int level = top - top % grid;
        if (level > top) level -= grid;
        float previous = -100;
        for (; level > top - l.values[Remote.LEVEL_RANGE]; level -= grid) {
            float y = (float) Native.levelY(w, h, level);
            if (level < top) g.drawLine(x0 + 1, y + .5f, x1 - 1, y + .5f, line);
            if (y - previous < 13) continue;
            previous = y;
            text.setTextAlign(Paint.Align.RIGHT);
            g.drawText(Integer.toString(level), x0 - 5, y + middle, text);
            text.setTextAlign(Paint.Align.LEFT);
            g.drawText(Integer.toString(level), x1 + 5, y + middle, text);
        }

        if (texture == 0) {
            int[] t = new int[1];
            GLES20.glGenTextures(1, t, 0);
            texture = t[0];
        }
        GLES20.glBindTexture(GLES20.GL_TEXTURE_2D, texture);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MIN_FILTER, GLES20.GL_NEAREST);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_MAG_FILTER, GLES20.GL_NEAREST);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_S, GLES20.GL_CLAMP_TO_EDGE);
        GLES20.glTexParameteri(GLES20.GL_TEXTURE_2D, GLES20.GL_TEXTURE_WRAP_T, GLES20.GL_CLAMP_TO_EDGE);
        GLUtils.texImage2D(GLES20.GL_TEXTURE_2D, 0, b, 0);
        b.recycle();
    }
}
