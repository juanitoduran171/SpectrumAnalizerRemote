// Micrófono: el motor del plugin corriendo en el propio dispositivo.
#include "Analyzer.h"
#include "Settings.h"
#include <jni.h>
#include <string>

#define FN(type, name) extern "C" JNIEXPORT type JNICALL Java_com_estudio_sevenphases_Native_##name

extern "C" void sph_local_frame (int bands, const double* peak, const double* hold, const double* avrg); // jni.c

namespace
{
constexpr int pollMs = 16;
sa::Analyzer analyzer;      // todo esto lo toca sólo el hilo del micrófono
sa::Meters meters (pollMs);

std::string quote (const char* s) { return std::string ("\"") + s + "\""; } // las tablas no llevan comillas

template <typename T, int N>
std::string list (const T (&v)[N])
{
    std::string s = "[";
    for (int i = 0; i < N; ++i)
        s += (i ? "," : "") + std::to_string (v[i]);
    return s + "]";
}
}

// Lo mismo que manda el plugin en 'H', más los valores que allí aplica él.
FN(jstring, micTables) (JNIEnv* e, jclass)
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
    s += "],\"defaults\":" + defs + "],\"presets\":" + names + "],\"presetValues\":" + values + "],\"colors\":" + colors
       + "],\"colorDefaults\":" + colorDefs + "],\"factorySchemes\":" + schemes + "}}";
    return e->NewStringUTF (s.c_str());
}

// {bandas, freqMin, freqMax}
FN(jdoubleArray, micConfigure) (JNIEnv* e, jclass, jdouble rate, jint bandsPerOctave)
{
    analyzer.update (rate, bandsPerOctave);
    meters.reset (analyzer.bands);
    const jdouble v[3] = { double (analyzer.bands), analyzer.freqMin, analyzer.freqMax };
    jdoubleArray a = e->NewDoubleArray (3);
    if (a != nullptr)
        e->SetDoubleArrayRegion (a, 0, 3, v);
    return a;
}

FN(void, micReset) (JNIEnv*, jclass) { meters.reset (analyzer.bands); }

// 16 ms de audio mono -> un cuadro
FN(void, micProcess) (JNIEnv* e, jclass, jshortArray audio, jint samples, jfloat gain, jintArray settings)
{
    jint v[sa::settingsCount];
    e->GetIntArrayRegion (settings, 0, sa::settingsCount, v);
    jshort in[sa::Analyzer::frameSize];
    float x[sa::Analyzer::frameSize];
    for (int at = 0; at < samples && ! e->ExceptionCheck();)
    {
        const int n = std::min<int> (samples - at, sa::Analyzer::frameSize);
        e->GetShortArrayRegion (audio, at, n, in);
        for (int i = 0; i < n; ++i)
            x[i] = in[i] * gain / 32768.f;
        analyzer.process (x, x, n, sa::Analyzer::left);
        at += n;
    }
    if (e->ExceptionCheck())
        return;
    meters.tick (analyzer.read(), { v[sa::peakDecay], v[sa::holdInfinite], v[sa::holdTime], v[sa::holdDecay], v[sa::avrgTime], v[sa::avrgSlope] });
    sph_local_frame (analyzer.bands, meters.peak, meters.hold, meters.avrg);
}
