// Geometría y dibujo del analizador (C + OpenGL ES 2). Port de sa.display.h.
#pragma once
#include <stdint.h>

enum { SPH_BANDS = 64 };

// Mismo orden que plugin/src/Settings.h
enum {
    inputChannel, peakEnable, peakDecay, avrgEnable, avrgTime, avrgBarType, avrgBarSize,
    holdEnable, holdInfinite, holdTime, holdDecay, holdBarType, holdBarSize,
    levelCeil, levelRange, levelGrid, freqGridType, bandsPerOctave, avrgSlope,
    settingsCount
};
enum { peakBarColor, holdBarColor, avrgBarColor, gridBorderColor, gridLineColor, gridLabelColor, bkgTopColor, bkgBottomColor, colorsCount };

typedef struct {
    int      values[settingsCount];
    uint32_t colors[colorsCount]; // ARGB
    int      bands;
    double   freqMin, freqMax;
} SphState;

typedef struct {
    int    width, height;         // vista, en puntos
    int    x, y, w, h;            // rejilla
    int    barWidth;
    double levelScale;            // puntos por dB
} SphLayout;

typedef struct {
    int   bands;
    float peak[SPH_BANDS], hold[SPH_BANDS], avrg[SPH_BANDS]; // dB
} SphFrame;

enum { SPH_BAR_PAD = 2 };

SphLayout sph_layout(const SphState *, int width, int height);
double sph_freq_x(const SphState *, const SphLayout *, double freq);   // posición en la vista
double sph_x_freq(const SphState *, const SphLayout *, double x);
double sph_level_y(const SphState *, const SphLayout *, double level);
double sph_y_level(const SphState *, const SphLayout *, double y);

int  sph_parse_frame(SphFrame *, const uint8_t *data, unsigned long size); // 0 si es válido

int  sph_gl_init(void);           // 0 si compiló; el contexto debe estar activo
void sph_gl_draw(const SphState *, const SphLayout *, const SphFrame *, unsigned backgroundTexture, float pixelScale);
