#pragma once
#include "Processor.h"

// Español o inglés según el idioma del sistema.
juce::String tr (const char* english, const char* spanish);

// Sólo el estado de la conexión: el analizador y sus ajustes están en el iPad.
class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    Processor& owner;
    juce::TextEditor address;
    juce::Label caption;
    Link::Status shown = Link::Status::searching;
    juce::String host;
};
