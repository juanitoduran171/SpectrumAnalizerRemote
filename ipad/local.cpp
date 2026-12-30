#include "local.h"
#include "../plugin/src/Analyzer.h"
#include "../plugin/src/Settings.h"
#include <string>

static_assert ((int) sa::settingsCount == (int) settingsCount && sa::colorsCount == (int) colorsCount, "scene.h y Settings.h no coinciden");

namespace
{
constexpr int pollMs = 16;
sa::Analyzer analyzer;
sa::Meters meters (pollMs);
sa::Analyzer::Peaks last;
int idle = 0;

std::string quote (const char* s) { return std::string ("\"") + s + "\""; } // las tablas no llevan comillas

template <typename T, int N>
std::string list (const T (&v)[N])
{
    std::string s = "[";
    for (int i = 0; i < N; ++i)
        s += (i ? "," : "") + std::to_string (v[i]);
    return s + "]";
}

std::string makeTables()
{
    std::string s = "{\"params\":[", defs = "[", names = "[", values = "[", colors = "[", colorDefs = "[", schemes = "{";
    const char* comma = "";
    for (const auto& d : sa::descriptors)
    {
        s += comma + ("{\"id\":" + quote (d.id)) + ",\"group\":" + quote (d.group) + ",\"label\":" + quote (d.label) + ",\"unit\":" + quote (d.unit)
           + ",\"min\":" + std::to_string (d.min) + ",\"max\":" + std::to_string (d.max) + ",\"step\":" + std::to_string (d.step) + "}";
        defs += comma + std::to_string (d.def);
        comma = ",";
    }
    comma = "";
    for (const auto& p : sa::presets) { names += comma + quote (p.name); values += comma + list (p.value); comma = ","; }
    comma = "";
    for (const auto& c : sa::colors) { colors += comma + quote (c.label); colorDefs += comma + std::to_string (c.def); comma = ","; }
    comma = "";
    for (const auto& c : sa::schemes) { schemes += comma + quote (c.name) + ":" + list (c.value); comma = ","; }
    return s + "],\"defaults\":" + defs + "],\"presets\":" + names + "],\"presetValues\":" + values + "],\"colors\":" + colors
             + "],\"colorDefaults\":" + colorDefs + "],\"factorySchemes\":" + schemes + "}}";
}
}

const char* sph_local_tables (void)
{
    static const std::string s = makeTables();
    return s.c_str();
}

void sph_local_configure (double rate, int choice, SphState* out)
{
    analyzer.update (rate, choice == 0 ? 3 : choice == 1 ? 4 : 6);
    sph_local_reset();
    last = {};
    out->bands = analyzer.bands;
    out->freqMin = analyzer.freqMin;
    out->freqMax = analyzer.freqMax;
}

void sph_local_reset (void) { meters.reset (analyzer.bands); }

void sph_local_feed (const int16_t* in, int samples, float gain)
{
    float x[sa::Analyzer::frameSize];
    while (samples > 0)
    {
        const int n = std::min<int> (samples, sa::Analyzer::frameSize);
        for (int i = 0; i < n; ++i)
            x[i] = in[i] * gain / 32768.f;
        analyzer.process (x, x, n, sa::Analyzer::left);
        in += n;
        samples -= n;
    }
}

void sph_local_tick (const int* v, SphFrame* out)
{
    // Igual que Processor::run: sin audio nuevo se repite lo último y a los 250 ms es silencio.
    const auto now = analyzer.read();
    if (now.samples > 0)              { last = now; idle = 0; }
    else if ((idle += pollMs) > 250)  { last = {}; }
    meters.tick (last, { v[peakDecay], v[holdInfinite], v[holdTime], v[holdDecay], v[avrgTime], v[avrgSlope] });
    out->bands = analyzer.bands;
    for (int i = 0; i < out->bands; ++i)
    {
        out->peak[i] = float (meters.peak[i]);
        out->hold[i] = float (meters.hold[i]);
        out->avrg[i] = float (meters.avrg[i]);
    }
}
