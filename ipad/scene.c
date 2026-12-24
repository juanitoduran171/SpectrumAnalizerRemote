#include "scene.h"
#include <math.h>
#include <string.h>
#ifdef __APPLE__
#include <OpenGLES/ES2/gl.h>
#else
#include <GLES2/gl2.h>
#endif

enum { PAD = SPH_BAR_PAD, SEGMENTS = 8, POINTS = (SPH_BANDS + 1) * SEGMENTS + 1 };
enum { PAD_X = 34, PAD_TOP = 16, PAD_BOTTOM = 22 };

SphLayout sph_layout(const SphState *s, int width, int height)
{
    SphLayout l;
    const int n = s->bands > 0 ? s->bands : 1;
    l.width = width;
    l.height = height;
    l.barWidth = (width - 2 * PAD_X - PAD - 1) / n - PAD;
    if (l.barWidth < 1)
        l.barWidth = 1;
    l.w = 1 + PAD + n * (l.barWidth + PAD);
    l.x = (width - l.w) / 2;
    l.y = PAD_TOP;
    l.h = height - PAD_TOP - PAD_BOTTOM;
    l.levelScale = (l.h - PAD * 2 - 2) / (double) s->values[levelRange];
    return l;
}

static double grid_inset(const SphLayout *l) { return PAD + l->barWidth / 2; }

double sph_freq_x(const SphState *s, const SphLayout *l, double f)
{
    const double x = grid_inset(l), w = l->w - x * 2 - 2;
    return l->x + 1 + x + floor(w * log(f / s->freqMin) / log(s->freqMax / s->freqMin) + .5);
}

double sph_x_freq(const SphState *s, const SphLayout *l, double px)
{
    const double x = grid_inset(l), w = l->w - x * 2 - 2;
    return s->freqMin * exp(log(s->freqMax / s->freqMin) * (px - l->x - x) / w);
}

double sph_level_y(const SphState *s, const SphLayout *l, double level)
{
    return l->y + PAD + 1 + (int) (l->levelScale * (s->values[levelCeil] - level));
}

double sph_y_level(const SphState *s, const SphLayout *l, double y)
{
    return s->values[levelCeil] - (y - l->y - PAD - 1) / l->levelScale;
}

int sph_parse_frame(SphFrame *f, const uint8_t *d, unsigned long size)
{
    if (size < 1 || d[0] < 1 || d[0] > SPH_BANDS || size != 1ul + d[0] * 6ul)
        return -1;
    f->bands = *d++;
    float *all[] = {f->peak, f->hold, f->avrg};
    for (int k = 0; k < 3; k++)
        for (int i = 0; i < f->bands; i++, d += 2)
            all[k][i] = (int16_t) (d[0] | d[1] << 8) * .01f;
    return 0;
}

// ---------------------------------------------------------------------------

static GLuint flat, textured;
static GLint flatSize, flatColor;

static GLuint program(const char *vs, const char *fs)
{
    const char *src[] = {vs, fs};
    const GLenum type[] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
    GLuint p = glCreateProgram();
    for (int i = 0; i < 2; i++) {
        GLuint s = glCreateShader(type[i]);
        glShaderSource(s, 1, &src[i], 0);
        glCompileShader(s);
        glAttachShader(p, s);
        glDeleteShader(s);
    }
    glBindAttribLocation(p, 0, "pos");
    glLinkProgram(p);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    return ok ? p : 0;
}

int sph_gl_init(void)
{
    flat = program("attribute vec2 pos; uniform vec2 size;"
                   "void main() { gl_Position = vec4(pos.x * size.x - 1.0, 1.0 - pos.y * size.y, 0.0, 1.0); }",
                   "precision lowp float; uniform vec4 color; void main() { gl_FragColor = color; }");
    textured = program("attribute vec2 pos; varying mediump vec2 uv;"
                       "void main() { uv = pos; gl_Position = vec4(pos.x * 2.0 - 1.0, 1.0 - pos.y * 2.0, 0.0, 1.0); }",
                       "precision lowp float; varying mediump vec2 uv; uniform sampler2D image;"
                       "void main() { gl_FragColor = texture2D(image, uv); }");
    flatSize = glGetUniformLocation(flat, "size");
    flatColor = glGetUniformLocation(flat, "color");
    return flat && textured ? 0 : -1;
}

static void set_color(uint32_t c)
{
    glUniform4f(flatColor, (c >> 16 & 255) / 255.f, (c >> 8 & 255) / 255.f, (c & 255) / 255.f, (c >> 24) / 255.f);
}

static void draw_bars(const SphState *s, const SphLayout *l, const float *level, int n, uint32_t color, int thickness)
{
    float v[SPH_BANDS][6][2];
    const float x0 = l->x + PAD + 1, y0 = l->y + PAD + 1, bottom = y0 + l->h - PAD * 2 - 1;
    for (int i = 0; i < n; i++) {
        const float x = x0 + i * (l->barWidth + PAD), r = x + l->barWidth;
        const float y = (float) sph_level_y(s, l, level[i]);
        const float b = thickness ? y + thickness : (y > bottom ? y : bottom);
        const float q[6][2] = {{x, y}, {r, y}, {x, b}, {x, b}, {r, y}, {r, b}};
        memcpy(v[i], q, sizeof q);
    }
    set_color(color);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, v);
    glDrawArrays(GL_TRIANGLES, 0, n * 6);
}

static void draw_curve(const SphState *s, const SphLayout *l, const float *level, int n, uint32_t color, int size, int fill)
{
    float p[SPH_BANDS + 2][2];
    static float c[POINTS][2], v[POINTS * 2][2];
    const float y0 = l->y + PAD + 1, stride = l->barWidth + PAD;
    if (n < 2)
        return;

    for (int i = 0; i < n; i++) {
        p[i + 1][0] = l->x + PAD + (l->barWidth + 1) * .5f + i * stride;
        p[i + 1][1] = y0 + (float) ((s->values[levelCeil] - level[i]) * l->levelScale);
    }
    p[0][0] = p[1][0] - (stride + PAD);
    p[0][1] = p[1][1] * 2 - p[2][1];
    p[n + 1][0] = p[n][0] + (stride + PAD);
    p[n + 1][1] = p[n - 1][1] < p[n][1] ? p[n][1] * 2 - p[n - 1][1] : p[n][1];

    // Spline cardinal, tensión 0.5 (sp::CardinalSpline), con los extremos repetidos.
    int count = 0;
    const int last = n + 1;
    for (int i = 0; i < last; i++) {
        const float *a = p[i ? i - 1 : 0], *b = p[i], *d = p[i + 1], *e = p[i + 2 > last ? last : i + 2];
        for (int j = 0; j < SEGMENTS; j++, count++) {
            const float t = j / (float) SEGMENTS, t2 = t * t, t3 = t2 * t;
            const float ka = -.5f * t3 + t2 - .5f * t, kb = 1.5f * t3 - 2.5f * t2 + 1,
                        kd = -1.5f * t3 + 2 * t2 + .5f * t, ke = .5f * t3 - .5f * t2;
            for (int k = 0; k < 2; k++)
                c[count][k] = a[k] * ka + b[k] * kb + d[k] * kd + e[k] * ke;
        }
    }
    c[count][0] = p[last][0];
    c[count++][1] = p[last][1];

    if (fill) {
        const float bottom = l->y + l->h;
        color = (color & 0xffffff) | (color >> 1 & 0xff000000);
        for (int i = 0; i < count; i++) {
            v[i * 2][0] = v[i * 2 + 1][0] = c[i][0];
            v[i * 2][1] = c[i][1];
            v[i * 2 + 1][1] = c[i][1] > bottom ? c[i][1] : bottom;
        }
        set_color(color);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, v);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, count * 2);
    }

    const float half = .667f * (.5f + size) * .5f;
    for (int i = 0; i < count; i++) {
        const float *a = c[i ? i - 1 : 0], *b = c[i + 1 < count ? i + 1 : i];
        float dx = b[0] - a[0], dy = b[1] - a[1], len = sqrtf(dx * dx + dy * dy);
        if (len < 1e-6f)
            dx = 1, dy = 0, len = 1;
        dx *= half / len;
        dy *= half / len;
        v[i * 2][0] = c[i][0] - dy;
        v[i * 2][1] = c[i][1] + dx;
        v[i * 2 + 1][0] = c[i][0] + dy;
        v[i * 2 + 1][1] = c[i][1] - dx;
    }
    set_color(color);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, v);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, count * 2);
}

void sph_gl_draw(const SphState *s, const SphLayout *l, const SphFrame *f, unsigned texture, float scale)
{
    static const float quad[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    const int *o = s->values;
    const int n = f->bands;

    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);

    glUseProgram(textured);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    if (n != s->bands || n < 1) // cuadro de antes de cambiar Bands/Octave
        return;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_SCISSOR_TEST);
    glScissor((GLint) ((l->x + PAD) * scale), (GLint) ((l->height - l->y - l->h + PAD) * scale),
              (GLsizei) ((l->w - PAD * 2 + 1) * scale), (GLsizei) ((l->h - PAD * 2) * scale));
    glUseProgram(flat);
    glUniform2f(flatSize, 2.f / l->width, 2.f / l->height);

    // Mismo orden que el original: si Peak Hold va relleno, los picos encima.
    const int holdFill = o[holdBarType] == 2;
    if (!holdFill && o[peakEnable])
        draw_bars(s, l, f->peak, n, s->colors[peakBarColor], 0);
    if (o[holdEnable]) {
        if (o[holdBarType])
            draw_curve(s, l, f->hold, n, s->colors[holdBarColor], o[holdBarSize], holdFill);
        else
            draw_bars(s, l, f->hold, n, s->colors[holdBarColor], o[holdBarSize]);
    }
    if (holdFill && o[peakEnable])
        draw_bars(s, l, f->peak, n, s->colors[peakBarColor], 0);
    if (o[avrgEnable]) {
        if (o[avrgBarType])
            draw_curve(s, l, f->avrg, n, s->colors[avrgBarColor], o[avrgBarSize], o[avrgBarType] == 2);
        else
            draw_bars(s, l, f->avrg, n, s->colors[avrgBarColor], o[avrgBarSize]);
    }
    glDisable(GL_SCISSOR_TEST);
}
