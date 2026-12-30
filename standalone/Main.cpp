// Remote Analyzer sin DAW: el mismo procesador del plugin, alimentado por el
// audio del escritorio (Windows) o por una entrada de audio (Windows y Mac).
#include "Background.h"
#include "Editor.h"
#include "Loopback.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace
{
const char* const desktopKey = "desktop";

struct Source : juce::AudioIODeviceCallback
{
    explicit Source (Processor& p) : owner (p) {}

    void feed (const float* l, const float* r, int n)
    {
        float* channels[] = { const_cast<float*> (l), const_cast<float*> (r) }; // sólo se lee
        juce::AudioBuffer<float> b (channels, 2, n);
        owner.processBlock (b, midi);
    }
    void audioDeviceIOCallbackWithContext (const float* const* in, int numIn, float* const* out, int numOut, int n,
                                           const juce::AudioIODeviceCallbackContext&) override
    {
        for (int c = 0; c < numOut; ++c)
            if (out[c] != nullptr)
                juce::FloatVectorOperations::clear (out[c], n);
        if (numIn > 0 && in[0] != nullptr)
            feed (in[0], numIn > 1 && in[1] != nullptr ? in[1] : in[0], n);
    }
    void audioDeviceAboutToStart (juce::AudioIODevice* d) override { owner.prepareToPlay (d->getCurrentSampleRate(), 0); }
    void audioDeviceStopped() override {}

    Processor& owner;
    juce::MidiBuffer midi;
};

class Content : public juce::Component, private juce::Timer, private juce::ChangeListener
{
public:
    explicit Content (juce::PropertiesFile& f) : file (f), source (processor)
    {
        const auto saved = file.getValue ("state");
        processor.setStateInformation (saved.toRawUTF8(), (int) saved.getNumBytesAsUTF8());
        processor.prepareToPlay (48000, 0); // conecta aunque todavía no haya audio

        loopback.onStart = [this] (double rate) { processor.prepareToPlay (rate, 0); };
        loopback.onAudio = [this] (const float* l, const float* r, int n) { source.feed (l, r, n); };
        devices.addAudioCallback (&source);
        devices.addChangeListener (this);

        editor.reset (processor.createEditor());
        editor->setResizable (false, false); // el tamaño lo da la ventana
        addAndMakeVisible (*editor);
        caption.setText (tr ("Audio to analyze", "Audio que se analiza"), juce::dontSendNotification);
        caption.setColour (juce::Label::textColourId, juce::Colour (0xffa0a0a0));
        addAndMakeVisible (caption);
        warning.setColour (juce::Label::textColourId, juce::Colour (0xffe0a030));
        warning.setMinimumHorizontalScale (.7f);
        addAndMakeVisible (warning);
        addAndMakeVisible (choice);
        choice.onChange = [this] { choose (choice.getSelectedId() - 1); };
        setSize (editor->getWidth(), editor->getHeight() + below);

        list();
        juce::RuntimePermissions::request (juce::RuntimePermissions::recordAudio,
            [safe = juce::Component::SafePointer<Content> (this)] (bool)
            {
                if (safe != nullptr)
                    safe->open (safe->file.getValue ("source", Loopback::available() ? desktopKey : ""));
            });
        startTimer (1000);
    }

    ~Content() override
    {
        devices.removeChangeListener (this);
        devices.removeAudioCallback (&source);
        devices.closeAudioDevice();
        loopback.stop();
        save();
        editor.reset();
    }

    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff181818)); }
    void resized() override
    {
        const int y = getHeight() - below;
        editor->setBounds (0, 0, getWidth(), y);
        caption.setBounds (16, y + 8, getWidth() - 32, 22);
        choice.setBounds (20, y + 32, getWidth() - 40, 28);
        warning.setBounds (16, y + 66, getWidth() - 32, 24);
    }

private:
    static constexpr int below = 98; // lo que va debajo de la ventana del plugin

    void list()
    {
        ids.clear();
        choice.clear (juce::dontSendNotification);
        if (Loopback::available())
            add (desktopKey, tr ("Desktop audio (what you hear)", "Audio del escritorio (lo que suena)"));
        if (auto* type = devices.getCurrentDeviceTypeObject())
        {
            type->scanForDevices();
            for (const auto& n : type->getDeviceNames (true))
                add (n, tr ("Input: ", "Entrada: ") + n);
        }
        choice.setSelectedId (ids.indexOf (current) + 1, juce::dontSendNotification);
    }
    void add (const juce::String& id, const juce::String& text)
    {
        ids.add (id);
        choice.addItem (text, ids.size());
    }
    void choose (int i)
    {
        if (juce::isPositiveAndBelow (i, ids.size()) && ids[i] != current)
            open (ids[i]);
    }

    void open (const juce::String& id)
    {
        // Una sola fuente a la vez: se para la anterior antes de abrir la nueva.
        loopback.stop();
        devices.closeAudioDevice();
        error.clear();

        if (id == desktopKey && Loopback::available())
        {
            current = id;
            loopback.start();
        }
        else
        {
            juce::AudioDeviceManager::AudioDeviceSetup setup;
            if (id.isEmpty())
                error = devices.initialiseWithDefaultDevices (2, 0);
            else
            {
                setup.inputDeviceName = id;
                error = devices.initialise (2, 0, nullptr, false, {}, &setup);
            }
            current = devices.getAudioDeviceSetup().inputDeviceName;
            if (current.isEmpty())
                current = id;
        }
        file.setValue ("source", current);
        list();
        timerCallback();
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override { list(); }

    void timerCallback() override
    {
        const bool ok = current == desktopKey ? loopback.isCapturing() : devices.getCurrentAudioDevice() != nullptr;
        warning.setText (ok ? juce::String()
                            : error.isNotEmpty() ? error : tr ("No audio from this source", "Esta fuente no entrega audio"),
                         juce::dontSendNotification);
        if (++ticks % 5 == 0)
            save();
    }

    void save()
    {
        juce::MemoryBlock state;
        processor.getStateInformation (state);
        file.setValue ("state", state.toString());
        file.saveIfNeeded();
    }

    juce::PropertiesFile& file;
    Processor processor;
    Source source;
    Loopback loopback;
    juce::AudioDeviceManager devices;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    juce::Label caption, warning;
    juce::ComboBox choice;
    juce::StringArray ids;
    juce::String current, error;
    int ticks = 0;
};

class Window : public juce::DocumentWindow
{
public:
    Window (const juce::String& name, juce::PropertiesFile& f)
        : DocumentWindow (name, juce::Colour (0xff181818), minimiseButton | closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new Content (f), true);
        setResizable (true, false);
        setResizeLimits (380, 380, 1600, 1400);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }
    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
};

class App : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override    { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        runAtFullSpeedInBackground();
        juce::PropertiesFile::Options o;
        o.applicationName = getApplicationName();
        o.filenameSuffix = ".settings";
        o.folderName = getApplicationName();
        o.osxLibrarySubFolder = "Application Support";
        settings = std::make_unique<juce::PropertiesFile> (o);
        window = std::make_unique<Window> (getApplicationName(), *settings);
    }
    void shutdown() override { window.reset(); settings.reset(); }

private:
    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<Window> window;
};
}

START_JUCE_APPLICATION (App)
