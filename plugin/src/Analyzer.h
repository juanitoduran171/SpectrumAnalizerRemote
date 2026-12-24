// Motor de análisis: port directo de src/analyzer.h y libraries/sp/* del
// "Seven Phases Spectrum Analyzer" 1.09 (c) 2008-2015 Max Mikhailov, MIT.
// Banco de filtros (no FFT). El SSE original se reescribió como C++ portable
// que el compilador vectoriza; las fórmulas y el orden de cálculo no cambian.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <vector>

namespace sa
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kLn2 = 0.69314718055994530942;
constexpr double kInfEdge = -200.0; // dB

inline double g2dB (double v) { return 20.0 / std::log (10.0) * std::log (v); }
inline double dB2g (double v) { return std::exp (std::log (10.0) / 20.0 * v); }

class Analyzer
{
public:
    enum { maxBands = 64, frameSize = 256 };
    enum Channel { left, right, both, mix };

    struct Peaks
    {
        double peak[maxBands] {}, power[maxBands] {}; // al cuadrado; power es una suma
        int samples = 0;                              // 0 = no llegó audio nuevo
    };

    void update (double fs, int bpo)
    {
        const std::lock_guard<std::mutex> cl (configLock);
        const std::lock_guard<std::mutex> pl (peakLock);

        clearState();

        const double fmin = 22, fmax = 29000, fanc = 1000;
        const double k = std::exp (kLn2 / bpo), sk = std::sqrt (k);
        double f = 15.625;
        while (f < fmin)
            f *= k;
        freqMin = f;

        const double fedg = .94 * .5 * fs;
        const int i = int (.5 + std::log (fedg / (fanc * sk)) / std::log (k));
        const double fli = 1 / (fanc * std::pow (k, i));
        const double r = (1 - (fedg / sk) * fli) * fli * fli;
        const double ferr = bpo == 3 ? .904 : bpo == 4 ? .905 : .909;

        int n = 0;
        double ff = (f / sk) * (1 - r * f * f);
        for (;;)
        {
            setCoeffs (n, fs, ff, 2 * bpo, ferr);
            const double e = emphasis (bpo, ff, fedg);
            em[n] = float (e * e);

            ff = f * sk * (1 - r * f * f);
            if (ff > fedg + 1 || ff > fmax || n + 1 >= maxBands)
                break;
            bands = ++n;
            freqMax = f;
            f *= k;
        }
        filters = n + 1;
        padded = (filters + 3) & ~3;
    }

    // Hilo de audio. Nunca espera: si se está reconfigurando, salta el bloque.
    template <typename T>
    void process (const T* l, const T* r, int samples, int channel) noexcept
    {
        const std::unique_lock<std::mutex> cl (configLock, std::try_to_lock);
        if (! cl.owns_lock() || filters == 0)
            return;

        while (samples > 0)
        {
            const int m = std::min<int> (samples, frameSize);
            for (int i = 0; i < m; ++i)
            {
                switch (channel)
                {
                    case left:  tick (0, float (l[i])); break;
                    case right: tick (0, float (r[i])); break;
                    case mix:   tick (0, (float (l[i]) + float (r[i])) * .5f); break;
                    default:    tick (0, float (l[i])); tick (1, float (r[i])); break;
                }
            }
            pending += channel == both ? 2 * m : m;
            flush();
            l += m; r += m; samples -= m;
        }
    }

    Peaks read()
    {
        Peaks out;
        const std::lock_guard<std::mutex> pl (peakLock);
        for (int i = 0; i < bands; ++i) // el filtro 0 sólo sirve de borde inferior
        {
            out.peak[i] = outPeak[i + 1];
            out.power[i] = outPower[i + 1];
        }
        out.samples = counter;
        counter = 0;
        std::memset (outPeak, 0, sizeof outPeak);
        std::memset (outPower, 0, sizeof outPower);
        return out;
    }

    // Sólo cambian dentro de update(); leer desde el hilo que lo llama.
    double freqMin = 0, freqMax = 0;
    int bands = 0;

private:
    static double emphasis (int bpo, double f, double fedg)
    {
        const double base = 1.025;
        f /= fedg;
        if (bpo == 6)
            return base + 2.2 * f * f * f - 1.25 * f * f * f * f * f;
        return base + f * f;
    }

    void setCoeffs (int n, double fs, double f, double q, double prewarp)
    {
        const double w = 2 * kPi * f / fs;
        const double y = std::sin (w) / (q * (1 + std::cos (w * prewarp)));
        const double a = 1 / (1 + y);
        k2[n] = float (a * (y - 1));
        k1[n] = float (a * 2 * std::cos (w));
        k0[n] = float ((.5 / q) * (1 - k1[n] - k2[n]));
    }

    void tick (int ch, float in) noexcept
    {
        in += 1e-10f; // anti-denormal
        const float x = in + zlp[ch];
        zlp[ch] = in;

        float* const a = z0[ch] + 1;
        float* const b = z1[ch];
        const int n = padded;
        // Salida retrasada una muestra (TwoPoleLPSAx), y resta entre vecinos.
        for (int m = 0; m < n; ++m)
        {
            const float y = a[m] - a[m - 1];
            const float p = y * y;
            curPeak[m] = curPeak[m] > p ? curPeak[m] : p;
            curPower[m] += p;
        }
        for (int m = 0; m < n; ++m)
        {
            const float out = a[m];
            a[m] = x * k0[m] + out * k1[m] + b[m] * k2[m];
            b[m] = out;
        }
    }

    void flush() noexcept
    {
        // Si el lector tiene el candado, se sigue acumulando: no se pierde nada.
        const std::unique_lock<std::mutex> pl (peakLock, std::try_to_lock);
        if (! pl.owns_lock())
            return;
        for (int m = 0; m < padded; ++m)
        {
            outPeak[m] = std::max (outPeak[m], curPeak[m] * em[m]);
            outPower[m] += curPower[m] * em[m];
            curPeak[m] = curPower[m] = 0;
        }
        counter += pending;
        pending = 0;
    }

    void clearState()
    {
        for (auto* a : { k0, k1, k2, em, curPeak, curPower, outPeak, outPower })
            std::fill_n (a, int (maxBands), 0.f);
        std::memset (z0, 0, sizeof z0);
        std::memset (z1, 0, sizeof z1);
        std::memset (zlp, 0, sizeof zlp);
        counter = pending = 0;
    }

    alignas (32) float k0[maxBands] {}, k1[maxBands] {}, k2[maxBands] {}, em[maxBands] {};
    alignas (32) float curPeak[maxBands] {}, curPower[maxBands] {};
    alignas (32) float outPeak[maxBands] {}, outPower[maxBands] {};
    alignas (32) float z0[2][maxBands + 1] {}, z1[2][maxBands] {}; // z0[ch][0] siempre es 0
    float zlp[2] {};
    int filters = 0, padded = 0, counter = 0, pending = 0;
    std::mutex configLock, peakLock;
};

// ---------------------------------------------------------------------------
// Balística: libraries/sp/more.h (Meter, Averager) y Display::poll().

struct MeterOptions
{
    int peakDecay, holdInfinite, holdTime, holdDecay, avrgTime, avrgSlope;
};

class Meters
{
public:
    explicit Meters (int pollMs) : pollTime (pollMs) { reset (0); }

    double peak[Analyzer::maxBands], hold[Analyzer::maxBands], avrg[Analyzer::maxBands];

    void reset (int bands)
    {
        n = bands;
        for (int i = 0; i < Analyzer::maxBands; ++i)
        {
            peak[i] = hold[i] = avrg[i] = kInfEdge;
            holdTime[i] = 0;
            std::fill (window[i].begin(), window[i].end(), 0.0);
        }
    }

    void tick (const Analyzer::Peaks& in, const MeterOptions& o)
    {
        const double inf = std::pow (dB2g (kInfEdge), 2);
        const double scale = in.samples > 0 ? 1.0 / in.samples : 0.0;
        const double slope = 10.0 / std::max (1, n) * o.avrgSlope;
        const double outset = 6 - .5 * n * slope;
        const size_t size = size_t (std::max (1, o.avrgTime / pollTime));
        const double dt = .001 * pollTime;

        for (int i = 0; i < n; ++i)
        {
            const double v = .5 * g2dB (in.peak[i] + inf);
            peak[i] = std::max (peak[i] - o.peakDecay * dt, v);

            if (holdTime[i] > 0)
                holdTime[i] -= pollTime;
            else if (! o.holdInfinite)
                hold[i] -= o.holdDecay * dt;
            if (hold[i] < v)
            {
                hold[i] = v;
                holdTime[i] = o.holdTime;
            }

            const double a = average (window[i], size, in.power[i] * scale);
            avrg[i] = .5 * (outset + g2dB (std::max (a, inf)) + slope * i);
        }
    }

private:
    // Media rectangular. Al alargar la ventana se rellena con la media actual,
    // como el original, para que cambiar "Time" no provoque un salto.
    double average (std::vector<double>& w, size_t size, double in)
    {
        if (w.size() != size)
        {
            if (w.size() > size)
                w.erase (w.begin(), w.end() - (long) size);
            else
            {
                double mean = 0;
                for (double v : w) mean += v;
                if (! w.empty()) mean /= double (w.size());
                w.insert (w.begin(), size - w.size(), mean);
            }
        }
        std::memmove (w.data(), w.data() + 1, (size - 1) * sizeof (double));
        w.back() = in;
        double sum = 0;
        for (double v : w) sum += v;
        return sum / double (size);
    }

    int pollTime, n = 0;
    int holdTime[Analyzer::maxBands] {};
    std::vector<double> window[Analyzer::maxBands];
};
} // namespace sa
