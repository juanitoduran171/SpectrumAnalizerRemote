#pragma once
#include "Processor.h"

// Español o inglés según el idioma del sistema.
juce::String tr (const char* english, const char* spanish);

// Estado de la conexión y cuaderno de notas: el analizador y sus ajustes están en el iPad.
class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    Processor& owner;
    juce::TextEditor address, notes;
    juce::Label caption, notesCaption;
    juce::String known; // las notas como las dejamos o las leímos la última vez
    Link::Status shown = Link::Status::searching;
    juce::String host;
};
