#pragma once
#include "Analyzer.h"
#include "Link.h"
#include "Settings.h"
#include <juce_audio_processors/juce_audio_processors.h>

class Processor : public juce::AudioProcessor,
                  private juce::AudioProcessorParameter::Listener,
                  private juce::AsyncUpdater,
                  private juce::Thread
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;
    bool supportsDoublePrecisionProcessing() const override { return true; }
    bool isBusesLayoutSupported (const BusesLayout&) const override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Remote Analyzer"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::String getManualHost() const;
    void setManualHost (const juce::String&);

    // Cuaderno de notas: se guarda con el proyecto y se lee en el dispositivo.
    juce::String getNotes() const;
    void setNotes (const juce::String&);
    juce::Point<int> editorSize { 460, 440 }; // el de la última vez que se abrió

    Link link;

private:
    static constexpr int pollMs = 16;

    template <typename T> void analyse (juce::AudioBuffer<T>&);
    int value (int index) const;            // en las unidades del original
    void setValue (int index, int v);       // hilo de mensajes
    void parameterValueChanged (int, float) override { stateDirty = true; }
    void parameterGestureChanged (int, bool) override {}

    void run() override;                    // balística y cuadros
    void handleAsyncUpdate() override;      // órdenes del iPad
    void execute (const juce::var&);
    juce::String helloJson() const;
    juce::String stateJson() const;

    juce::var loadPrefs() const;
    void savePrefs();

    juce::AudioParameterInt* params[sa::settingsCount] {};
    std::atomic<uint32_t> colors[sa::colorsCount];
    std::atomic<bool> stateDirty { true }, resetMeters { false };
    std::atomic<double> rate { 0 };

    sa::Analyzer analyzer;
    juce::CriticalSection queueLock;
    juce::Array<juce::var> queue;

    mutable juce::CriticalSection prefsLock;
    juce::String notes; // también con prefsLock
    juce::var prefs; // compartido entre proyectos: valores por defecto, esquemas, IP
};
