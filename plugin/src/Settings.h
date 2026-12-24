// Tabla de parámetros, presets y esquemas de color de fábrica, tal cual en
// sa.settings.h / sa.self-install.h del original (c) Max Mikhailov, MIT.
#pragma once
#include <cstdint>

namespace sa
{
enum Index
{
    inputChannel, peakEnable, peakDecay, avrgEnable, avrgTime, avrgBarType, avrgBarSize,
    holdEnable, holdInfinite, holdTime, holdDecay, holdBarType, holdBarSize,
    levelCeil, levelRange, levelGrid, freqGridType, bandsPerOctave, avrgSlope,
    settingsCount
};

constexpr int colorsCount = 8;

struct Descriptor
{
    const char *id, *group, *label, *unit; // unit: "bool", "s", "dB"… o lista "A, B, C"
    int min, max, step, def;
};

constexpr Descriptor descriptors[settingsCount] =
{
    { "inputChannel",   "Input",     "Channel",      "Left, Right, Both, Mix",  0,   3,     1,   2    },
    { "peakEnable",     "Peak",      "On",           "bool",                    0,   1,     1,   1    },
    { "peakDecay",      "Peak",      "Decay",        "dB/s",                    1,   60,    1,   15   },
    { "avrgEnable",     "Average",   "On",           "bool",                    0,   1,     1,   1    },
    { "avrgTime",       "Average",   "Time",         "s",                       100, 20000, 100, 3000 },
    { "avrgBarType",    "Average",   "Show As",      "Bars, Curve, Curve Fill", 0,   2,     1,   1    },
    { "avrgBarSize",    "Average",   "Size",         "px",                      1,   4,     1,   3    },
    { "holdEnable",     "Peak Hold", "On",           "bool",                    0,   1,     1,   1    },
    { "holdInfinite",   "Peak Hold", "Infinite",     "bool",                    0,   1,     1,   0    },
    { "holdTime",       "Peak Hold", "Time",         "s",                       0,   20000, 100, 2000 },
    { "holdDecay",      "Peak Hold", "Decay",        "dB/s",                    1,   60,    1,   3    },
    { "holdBarType",    "Peak Hold", "Show As",      "Bars, Curve, Curve Fill", 0,   2,     1,   1    },
    { "holdBarSize",    "Peak Hold", "Size",         "px",                      1,   4,     1,   2    },
    { "levelCeil",      "Level",     "Ceiling",      "dB",                      -80, 20,    1,   3    },
    { "levelRange",     "Level",     "Range",        "dB",                      10,  120,   1,   51   },
    { "levelGrid",      "Level",     "Grid",         "dB",                      2,   12,    1,   5    },
    { "freqGridType",   "Input",     "Freq. Grid",   "Decade, Octave",          0,   1,     1,   0    },
    { "bandsPerOctave", "Input",     "Bands/Octave", "3, 4, 6",                 0,   2,     1,   2    },
    { "avrgSlope",      "Average",   "Slope",        "dB/oct",                  -6,  12,    1,   0    }, // en pasos de 0.5
};

struct Color { const char *id, *label; uint32_t def; };

constexpr Color colors[colorsCount] =
{
    { "peakBarColor",    "Peak",         0xCC2080F0 },
    { "holdBarColor",    "Peak Hold",    0x99FFFFFF },
    { "avrgBarColor",    "Average",      0xEBC0C0C0 },
    { "gridBorderColor", "Grid Border",  0x5EFFFFFF },
    { "gridLineColor",   "Grid Line",    0x21FFFFFF },
    { "gridLabelColor",  "Grid Label",   0x8FFFFFFF },
    { "bkgTopColor",     "Background A", 0xFF505050 },
    { "bkgBottomColor",  "Background B", 0xFF101010 },
};

struct Preset { const char* name; int value[settingsCount]; };

constexpr Preset presets[] =
{
    { "Ancient", { 0, 1, 12, 0, 6000, 0, 4, 1, 0, 3000,  3, 0, 4,  0, 42, 10, 1, 0, 0 } },
    { "Medieval", { 0, 1, 18, 1, 2000, 0, 4, 1, 0, 6000,  2, 0, 3, -3, 48,  6, 1, 1, 0 } },
    { "Modern 1", { 2, 1, 15, 1, 3000, 1, 3, 1, 0, 2000,  3, 1, 2, -2, 52,  5, 0, 2, 0 } },
    { "Modern 2", { 2, 1, 20, 1,  500, 1, 3, 1, 0,    0,  2, 1, 2, -2, 52,  5, 0, 2, 0 } },
    { ".2 Short RMS, Slow Peak", { 2, 0, 18, 1,  500, 1, 2, 1, 0,    0,  2, 1, 2, -3, 48,  6, 1, 2, 0 } },
    { ".2 Long RMS, Fast Peak", { 2, 0, 15, 1, 6000, 1, 2, 1, 0,    0, 15, 1, 2, -3, 48,  6, 1, 2, 0 } },
    { "Broken Pixels", { 3, 0, 12, 1,  500, 0, 4, 1, 0, 4000, 48, 0, 4, -3, 54, 12, 1, 2, 0 } },
    { "Modern Fill Me", { 2, 0, 24, 1, 4000, 2, 2, 1, 0,    0, 12, 2, 2, -2, 52,  5, 0, 2, 3 } },

    // Añadido en este port: parecido al analizador de Logic.
    { "Logic", { 2, 1, 15, 0, 3000, 1, 3, 0, 0, 2000,  3, 1, 2,  5, 51,  5, 1, 0, 0 } },
};
constexpr int presetsCount = int (sizeof presets / sizeof *presets);

struct Scheme { const char* name; uint32_t value[colorsCount]; };

constexpr Scheme schemes[] =
{
    { "7th Fashion", { 0xabffffff, 0xe1f7b333, 0xabffffff, 0x54ffffff, 0x1cffffff, 0xabffffff, 0xff5a8296, 0xff1e4664 } },
    { "Blues", { 0x666699ff, 0xeb6699ff, 0x7f66cc99, 0x99f3f3f3, 0x0ff3f3f3, 0x99f3f3f3, 0xff0c0c0c, 0xff33547d } },
    { "Brassica Oleracea", { 0x5416a085, 0xa816a085, 0xffffffff, 0x5434495e, 0x1c34495e, 0xa834495e, 0xffd3ede9, 0xffc4e7e0 } },
    { "Contrast", { 0xb300ff00, 0xb3ffff00, 0xb3ff3c3c, 0xff909090, 0x4c909090, 0xff909090, 0xff303030, 0xff202020 } },
    { "Contrast, Not So", { 0xe6669933, 0xe6c03349, 0x99ffff66, 0xff909090, 0x4c909090, 0xff909090, 0xff303030, 0xff202020 } },
    { "Crimson Cloudy", { 0x66ff6699, 0x99ff6699, 0x54ffcc33, 0x99f3f3f3, 0x0ff3f3f3, 0x99f3f3f3, 0xff0c0c0c, 0xff7d3354 } },
    { "Dirty Milk", { 0xffbdc3c7, 0xff27ae60, 0xff9b59b6, 0xff7f8c8d, 0x007f8c8d, 0xff7f8c8d, 0xffecf0f1, 0xffecf0f1 } },
    { "Dull Day", { 0xa8144664, 0xbfffac33, 0xbfffffff, 0xa8ffffff, 0x54ffffff, 0x54144664, 0xffccd8e4, 0xffffffff } },
    { "Fire Drill", { 0xccff8033, 0x8fffffff, 0x8fffcc33, 0x5effffff, 0x21ffffff, 0x8fffffff, 0xff606060, 0xff202020 } },
    { "Fre(a)ko", { 0xe1666666, 0xa8ffffff, 0xffe0a060, 0xffc08040, 0xffe0a060, 0xff806040, 0xffffcc99, 0xffdd9966 } },
    { "Haze", { 0xbf000810, 0x99000000, 0xbff4faff, 0x7f000810, 0x14000810, 0x99000810, 0xfff4faff, 0xffd0e8ff } },
    { "Hominoids", { 0xccebd2ce, 0xccc02020, 0xff206990, 0xff808080, 0x54808080, 0xff808080, 0xff2f2f2f, 0xff202020 } },
    { "Ichtiandr Estate", { 0x5433ccc0, 0xff33ccc0, 0xff34495e, 0x54f3f3f3, 0x1cf3f3f3, 0xa8f3f3f3, 0xff34495e, 0xff3d5a6d } },
    { "Immersion", { 0x6633ccc0, 0xeb33ccc0, 0x9933ccff, 0x99f3f3f3, 0x0ff3f3f3, 0x99f3f3f3, 0xff0c0c0c, 0xff336666 } },
    { "Molecule", { 0xbf0688c4, 0xff7bb042, 0xffcf9a26, 0xff677b74, 0xff3a403f, 0xff677b74, 0xff1e2523, 0xff101010 } },
    { "Tropics", { 0x5466cc99, 0xa833cc66, 0xa8ccff66, 0x54ffffff, 0x0fffffff, 0xa8ffffff, 0xff111312, 0xff345846 } },
    { "Vegetable", { 0xffb2b8bc, 0xffffc53f, 0xffa5e346, 0xff828a8e, 0xff828a8e, 0xff828a8e, 0xff434c51, 0xff434c51 } },
    { "Water In Charcoal", { 0xcc2080f0, 0x99ffffff, 0xebc0c0c0, 0x5effffff, 0x21ffffff, 0x8fffffff, 0xff505050, 0xff101010 } },
};
} // namespace sa
