#include "Editor.h"

// Español o inglés según el idioma de Windows.
static juce::String tr (const char* english, const char* spanish)
{
    static const bool es = juce::SystemStats::getDisplayLanguage().startsWithIgnoreCase ("es");
    return juce::String::fromUTF8 (es ? spanish : english);
}

Editor::Editor (Processor& p) : AudioProcessorEditor (p), owner (p)
{
    caption.setText (tr ("Device IP (empty = find automatically)", "IP del dispositivo (vacío = buscar solo)"), juce::dontSendNotification);
    caption.setColour (juce::Label::textColourId, juce::Colour (0xffa0a0a0));
    address.setText (owner.getManualHost(), false);
    address.setInputRestrictions (64, "0123456789.");
    address.onReturnKey = address.onFocusLost = [this] { owner.setManualHost (address.getText()); };
    addAndMakeVisible (caption);
    addAndMakeVisible (address);
    setSize (420, 170);
    startTimerHz (5);
    timerCallback();
}

void Editor::timerCallback()
{
    const auto s = owner.link.getStatus();
    const auto h = owner.link.getHost();
    if (s != shown || h != host)
    {
        shown = s;
        host = h;
        repaint();
    }
}

void Editor::paint (juce::Graphics& g)
{
    g.setGradientFill ({ juce::Colour (0xff505050), 0, 0, juce::Colour (0xff101010), (float) getWidth(), (float) getHeight(), false });
    g.fillAll();
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.f));
    g.drawText ("Seven Phases Remote", 20, 14, getWidth() - 40, 26, juce::Justification::left);

    juce::Colour c (0xffe0a030);
    juce::String text;
    switch (shown)
    {
        case Link::Status::searching:  text = tr ("Searching… open the app on the same Wi-Fi", "Buscando… abre la app en la misma Wi-Fi"); break;
        case Link::Status::connecting: text = tr ("Connecting to ", "Conectando con ") + host; break;
        case Link::Status::connected:  text = tr ("Connected to ", "Conectado a ") + host; c = juce::Colour (0xff40c060); break;
        case Link::Status::busy:       text = tr ("The device is showing another track", "El dispositivo está mostrando otra pista"); break;
    }
    g.setColour (c);
    g.fillEllipse (20, 60, 12, 12);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (15.f));
    g.drawText (text, 42, 54, getWidth() - 60, 24, juce::Justification::left);
}

void Editor::resized()
{
    caption.setBounds (16, 94, getWidth() - 32, 22);
    address.setBounds (20, 118, 200, 26);
}
