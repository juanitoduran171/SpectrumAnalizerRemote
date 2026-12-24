// Compara el port con el motor original de Seven Phases, misma entrada y
// mismas opciones, y falla si alguna banda visible difiere más de 0.05 dB.
#include "../plugin/src/Analyzer.h"
#include "kali/platform.h"
#include "sp/sp.h"
#include "analyzer.h"
#include <cstdio>
#include <memory>
#include <random>

using Old = ::Analyzer;

int main()
{
    int failures = 0;
    for (double fs : { 44100., 48000., 96000. })
    for (int bpo : { 3, 4, 6 })
    for (int channel = 0; channel < 4; ++channel)
    {
        auto a = std::make_unique<sa::Analyzer>();
        std::unique_ptr<Old> b (new Old);
        a->update (fs, bpo);
        b->update (fs, bpo);

        sa::Meters ma (48);
        ma.reset (a->bands);
        sp::Meter<48, -200> mb[64];
        std::unique_ptr<sp::Averager<417>[]> avg (new sp::Averager<417>[64]);
        const sp::Meter<48, -200>::Options mo { 15, 0, 500, 3 };
        const sa::MeterOptions o { 15, 0, 500, 3, 3000, 4 };

        std::mt19937 rng (1);
        std::normal_distribution<float> noise (0, .1f);
        std::vector<float> l (2304), r (2304); // múltiplo de 256
        double worst = 0, t = 0;

        for (int poll = 0; poll < 120; ++poll)
        {
            const float gain = poll < 70 ? 1.f : .01f;
            for (size_t i = 0; i < l.size(); ++i, t += 1 / fs)
            {
                l[i] = gain * (noise (rng) + .5f * (float) std::sin (2 * sa::kPi * 1000 * t));
                r[i] = gain * (noise (rng) + .3f * (float) std::sin (2 * sa::kPi * 90 * t));
            }
            const float* in[2] = { l.data(), r.data() };
            a->process (in[0], in[1], (int) l.size(), channel);
            b->process (in, (int) l.size(), channel);

            const auto pa = a->read();
            Old::Peak::Out pb;
            const double scale = 1. / b->readPeaks (pb);
            ma.tick (pa, o);

            // Display::poll() del original
            const double inf = std::pow (sp::dB2g (-200), 2);
            const double slope = 10. / b->nBands * o.avrgSlope, outset = 6 - .5 * b->nBands * slope;
            for (int i = 0; i < b->nBands; ++i)
            {
                mb[i].tick (.5 * sp::g2dB (pb.p[i] + inf), mo);
                const double av = .5 * (outset + sp::g2dB (avg[i].tick (pb.a[i] * scale, inf, 3000 / 48)) + slope * i);
                worst = std::max ({ worst, std::abs (mb[i].peak - ma.peak[i]),
                                    std::abs (mb[i].hold - ma.hold[i]), std::abs (av - ma.avrg[i]) });
            }
        }
        const bool ok = a->bands == b->nBands && a->freqMin == b->freqMin && a->freqMax == b->freqMax && worst < .05;
        failures += ! ok;
        std::printf ("%s fs=%.0f bpo=%d ch=%d bandas=%d/%d dif.max=%.5f dB\n",
                     ok ? "ok  " : "FALLA", fs, bpo, channel, a->bands, b->nBands, worst);
    }
    return failures != 0;
}
