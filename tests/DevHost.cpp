// DAW de mentira: carga el procesador y le manda ruido + tonos en tiempo real.
//   DevHost <segundos> <IP del iPad | "" para buscar solo>
#include "../plugin/src/Processor.h"
#include <csignal>

int main (int argc, char** argv)
{
   #if ! JUCE_WINDOWS
    std::signal (SIGPIPE, SIG_IGN);
   #endif
    juce::ScopedJuceInitialiser_GUI gui;
    const int seconds = argc > 1 ? atoi (argv[1]) : 10;
    Processor p;
    if (argc > 2)
        p.link.setManualHost (argv[2]);
    p.setPlayConfigDetails (2, 2, 48000, 512);
    p.prepareToPlay (48000, 512);
    p.setNotes (juce::String::fromUTF8 ("Bajar 3 dB en 250 Hz\n\"Voz\": más aire"));

    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer midi;
    juce::Random rng (1);
    double phase = 0, pink[2] {};
    bool intact = true;
    const auto start = juce::Time::getMillisecondCounterHiRes();
    for (juce::int64 block = 0; block * 512 < (juce::int64) seconds * 48000; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            phase += 1.0 / 48000;
            for (int ch = 0; ch < 2; ++ch)
            {
                pink[ch] = .97 * pink[ch] + .03 * (rng.nextDouble() * 2 - 1);
                b.setSample (ch, i, (float) (pink[ch] + .25 * std::sin (6.283185307 * 1000 * phase)));
            }
        }
        const float before = b.getSample (0, 100);
        p.processBlock (b, midi);
        intact = intact && before == b.getSample (0, 100);

        const auto due = start + (double) (block + 1) * 512 / 48.0;
        const auto wait = due - juce::Time::getMillisecondCounterHiRes();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (juce::jmax (1, (int) wait));
    }

    // Guardar y cargar un proyecto debe conservar todo.
    juce::MemoryBlock saved, again;
    p.getStateInformation (saved);
    Processor q;
    q.setStateInformation (saved.getData(), (int) saved.getSize());
    q.getStateInformation (again);
    std::printf ("audio intacto: %s\nestado: %s\n%s\n", intact ? "si" : "NO", saved == again ? "ok" : "FALLA",
                 saved.toString().toRawUTF8());
    return intact && saved == again ? 0 : 1;
}
