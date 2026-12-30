// Simula el iPad en Linux con el mismo server.c y scene.c de la app.
//   ipad_sim <segundos> <salida.ppm> [orden JSON]...   (una orden cada 300 ms)
#include "../ipad/scene.h"
#include "../ipad/server.h"
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { W = 1024, H = 768 };
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static SphFrame frame;
static SphState state;
static int frames, bad, states, connections;
static char lastState[65536];

static double number(const char *j, const char *key)
{
    const char *p = strstr(j, key);
    return p ? atof(p + strlen(key)) : 0;
}

static void message(void *c, char type, const uint8_t *d, size_t n)
{
    pthread_mutex_lock(&lock);
    if (type == 'F') {
        sph_parse_frame(&frame, d, n) ? bad++ : frames++;
    } else if (n < sizeof lastState) {
        if (type == 'N')
            printf("N %.*s\n", (int) n, (const char *) d);
        else if (type == 'H')
            printf("H %zu bytes: %.90s...\n", n, (const char *) d);
        else {
            memcpy(lastState, d, n);
            lastState[n] = 0;
            states++;
            char *p = strstr(lastState, "\"values\":") + 9;
            for (int i = 0; i < settingsCount; i++) state.values[i] = strtol(p + strcspn(p, "-0123456789"), &p, 10);
            p = strstr(lastState, "\"colors\":") + 9;
            for (int i = 0; i < colorsCount; i++) state.colors[i] = (uint32_t) strtoll(p + strcspn(p, "0123456789"), &p, 10);
            state.bands = (int) number(lastState, "\"bands\":");
            state.freqMin = number(lastState, "\"freqMin\":");
            state.freqMax = number(lastState, "\"freqMax\":");
        }
    }
    pthread_mutex_unlock(&lock);
}
static void connection(void *c, const char *ip) { if (ip) connections++; printf("conexion: %s\n", ip ? ip : "-"); }

int main(int argc, char **argv)
{
    setvbuf(stdout, 0, _IOLBF, 0);
    if (sph_start((SphCallbacks) {0, message, connection}))
        return puts("no pude abrir el puerto"), 1;
    const int ms = atoi(argv[1]) * 1000;
    int next = 3;
    for (int t = 0; t < ms; t += 100) {
        usleep(100000);
        if (t > 1500 && t % 300 == 0 && next < argc) {
            sph_send_command(argv[next], strlen(argv[next]));
            next++;
        }
    }
    pthread_mutex_lock(&lock);
    printf("cuadros=%d malos=%d estados=%d conexiones=%d\nS %.400s\n", frames, bad, states, connections, lastState);

    EGLDisplay d = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(d, 0, 0);
    EGLConfig cfg; EGLint k;
    const EGLint want[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_NONE};
    if (!eglChooseConfig(d, want, &cfg, 1, &k) || !k) return puts("sin EGL"), 1;
    EGLSurface s = eglCreatePbufferSurface(d, cfg, (EGLint[]) {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE});
    eglMakeCurrent(d, s, s, eglCreateContext(d, cfg, 0, (EGLint[]) {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE}));
    if (sph_gl_init()) return puts("shaders mal"), 1;

    // Fondo sin textos (en el iPad lo pinta CoreGraphics)
    const SphLayout l = sph_layout(&state, W, H);
    static uint8_t px[H][W][4];
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
        for (int c = 0; c < 3; c++) {
            const double t = (x / (double) W + y / (double) H) / 2;
            px[y][x][c] = (uint8_t) ((state.colors[6] >> (16 - 8 * c) & 255) * (1 - t) + (state.colors[7] >> (16 - 8 * c) & 255) * t);
        }
    for (int f = 1000; f <= 10000; f *= 10) for (int y = l.y; y < l.y + l.h; y++) px[y][(int) sph_freq_x(&state, &l, f)][0] = 160;
    for (int lv = 0; lv > -60; lv -= 10) { int y = (int) sph_level_y(&state, &l, lv); if (y > 0 && y < l.y + l.h) for (int x = l.x; x < l.x + l.w; x++) px[y][x][1] = 130; }
    GLuint tex;
    glGenTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    glViewport(0, 0, W, H);
    sph_gl_draw(&state, &l, &frame, tex, 1);
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
    printf("gl error=%d\n", glGetError());
    FILE *o = fopen(argv[2], "wb");
    fprintf(o, "P6 %d %d 255\n", W, H);
    for (int y = H - 1; y >= 0; y--) for (int x = 0; x < W; x++) fwrite(px[y][x], 1, 3, o);
    fclose(o);
    pthread_mutex_unlock(&lock);
    sph_stop();
    return bad || !frames;
}
