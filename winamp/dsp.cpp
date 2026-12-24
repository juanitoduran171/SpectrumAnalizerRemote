// Remote Analyzer para Winamp (dsp_remoteanalyzer.dll). Sólo lee el audio.
#include "Editor.h"
#include "winamp.h"
#include <deque>

namespace
{
// Winamp entrega el audio bastante antes de que suene (lo que mida el búfer de
// salida). Se guarda y se analiza cuando el reloj de la salida llega a él.
class Delay : private juce::Thread
{
public:
    explicit Delay (Processor& p) : Thread ("Winamp sync"), owner (p) { startThread (Priority::high); }
    ~Delay() override { stopThread (2000); }

    void setOutput (Out_Module* m) { output = m; }

    void push (juce::AudioBuffer<float>&& audio, double rate) // hilo del decodificador
    {
        auto* out = output.load();
        const int at = out != nullptr ? out->GetWrittenTime() : 0;
        const double ms = audio.getNumSamples() * 1000. / rate;

        ++calls; lastAt = at; peak = audio.getMagnitude (0, audio.getNumSamples());
        const juce::ScopedLock sl (lock);
        if (std::abs (at - expected) > 400) // salto en la canción, u otra canción
            blocks.clear();
        expected = at + ms;
        blocks.push_back ({ std::move (audio), rate, at, ms });
        while (blocks.size() > 4000)
            blocks.pop_front();
    }

    juce::String debug()
    {
        auto* o = output.load();
        const juce::ScopedLock sl (lock);
        return "calls=" + juce::String (calls.load()) + " at=" + juce::String (lastAt.load()) + " peak=" + juce::String (peak.load())
             + " queue=" + juce::String ((int) blocks.size()) + " out=" + juce::String::toHexString ((juce::pointer_sized_int) o)
             + (o ? " now=" + juce::String (o->GetOutputTime()) + " written=" + juce::String (o->GetWrittenTime()) + " " + juce::String (o->description) : juce::String());
    }
    std::atomic<int> calls { 0 }, lastAt { 0 };
    std::atomic<float> peak { 0 };

private:
    struct Block { juce::AudioBuffer<float> audio; double rate; int at; double ms; };

    void run() override
    {
        double rate = 0;
        juce::MidiBuffer midi;
        while (! threadShouldExit())
        {
            for (;;)
            {
                Block b;
                {
                    auto* out = output.load();
                    const int now = out != nullptr ? out->GetOutputTime() : 0;
                    const juce::ScopedLock sl (lock);
                    if (out != nullptr)
                        while (! blocks.empty() && now - blocks.front().at > 300 + blocks.front().ms) // ya pasó
                            blocks.pop_front();
                    if (blocks.empty() || (out != nullptr && now < blocks.front().at))
                        break;
                    b = std::move (blocks.front());
                    blocks.pop_front();
                }
                if (! juce::exactlyEqual (rate, b.rate))
                    owner.prepareToPlay (rate = b.rate, 0);
                owner.processBlock (b.audio, midi);
            }
            wait (3);
        }
    }

    Processor& owner;
    std::atomic<Out_Module*> output { nullptr };
    juce::CriticalSection lock;
    std::deque<Block> blocks;
    double expected = 0;
};

class Window : public juce::DocumentWindow
{
public:
    explicit Window (Processor& p) : DocumentWindow ("Remote Analyzer", juce::Colours::black, closeButton)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (p.createEditor(), true);
        centreWithSize (getWidth(), getHeight());
    }
    void closeButtonPressed() override { setVisible (false); }
};

class Engine : private juce::Timer
{
public:
    explicit Engine (HWND w) : winamp (w)
    {
        const auto saved = file().loadFileAsString();
        processor.setStateInformation (saved.toRawUTF8(), (int) saved.getNumBytesAsUTF8());
        processor.prepareToPlay (44100, 0);
        timerCallback();
        startTimer (1000);
    }
    ~Engine() override
    {
        stopTimer();
        window.reset();
        juce::MemoryBlock state;
        processor.getStateInformation (state);
        file().getParentDirectory().createDirectory();
        file().replaceWithText (state.toString());
    }

    void show()
    {
        if (window == nullptr)
            window = std::make_unique<Window> (processor);
        window->setVisible (true);
        window->toFront (true);
    }

    void push (const void* data, int count, int bits, int channels, int rate)
    {
        if (count <= 0 || channels <= 0 || rate <= 0 || (bits != 8 && bits != 16 && bits != 24 && bits != 32))
            return;
        juce::AudioBuffer<float> b (2, count);
        const int bytes = bits / 8;
        for (int c = 0; c < 2; ++c)
        {
            const auto* p = static_cast<const juce::uint8*> (data) + juce::jmin (c, channels - 1) * bytes;
            auto* d = b.getWritePointer (c);
            for (int i = 0; i < count; ++i, p += bytes * channels)
                d[i] = bytes == 1 ? (float) (p[0] - 128) / 128.f
                     : bytes == 2 ? (float) (juce::int16) juce::ByteOrder::littleEndianShort (p) / 32768.f
                     : bytes == 3 ? (float) juce::ByteOrder::littleEndian24Bit (p) / 8388608.f
                                  : (float) (juce::int32) juce::ByteOrder::littleEndianInt (p) / 2147483648.f;
        }
        delay.push (std::move (b), rate);
    }

private:
    static juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("Remote Analyzer").getChildFile ("winamp.json");
    }

    // En el hilo de la ventana de Winamp: preguntar desde el decodificador podría bloquearlo.
    void timerCallback() override
    {
        Out_Module* found = nullptr;
        const auto name = SendMessageA (winamp, WM_WA_IPC, 0, IPC_GETOUTPUTPLUGIN);
        if (name > 65536)
            if (auto dll = GetModuleHandleA (juce::File::createFileWithoutCheckingPath (reinterpret_cast<const char*> (name)).getFileName().toRawUTF8()))
                if (auto get = reinterpret_cast<Out_Module* (*)()> (reinterpret_cast<void*> (GetProcAddress (dll, "winampGetOutModule"))))
                    found = get();
        if (found != nullptr && (found->GetOutputTime == nullptr || found->GetWrittenTime == nullptr))
            found = nullptr;
        delay.setOutput (found);
        if (const auto log = juce::SystemStats::getEnvironmentVariable ("REMOTE_ANALYZER_LOG", {}); log.isNotEmpty())
            juce::File (log).appendText (juce::String (name > 65536 ? reinterpret_cast<const char*> (name) : "?") + " " + delay.debug() + "\n");
    }

    HWND winamp;
    Processor processor;
    Delay delay { processor };
    std::unique_ptr<Window> window;
};

std::unique_ptr<juce::ScopedJuceInitialiser_GUI> gui;
std::unique_ptr<Engine> engine;
juce::CriticalSection engineLock;

int init (winampDSPModule* m)
{
    gui = std::make_unique<juce::ScopedJuceInitialiser_GUI>();
    auto e = std::make_unique<Engine> (m->hwndParent);
    const juce::ScopedLock sl (engineLock);
    engine = std::move (e);
    return 0;
}

void quit (winampDSPModule*)
{
    std::unique_ptr<Engine> e;
    {
        const juce::ScopedLock sl (engineLock);
        e = std::move (engine);
    }
    e.reset();
    gui.reset();
}

int modify (winampDSPModule*, short* samples, int count, int bits, int channels, int rate)
{
    const juce::ScopedLock sl (engineLock);
    if (engine != nullptr)
        engine->push (samples, count, bits, channels, rate);
    return count;
}

void config (winampDSPModule*)
{
    if (engine != nullptr)
        engine->show();
}

char title[] = "Remote Analyzer (iPad / Android)";
winampDSPModule module { title, nullptr, nullptr, config, init, modify, quit, nullptr };
winampDSPModule* getModule (int i) { return i == 0 ? &module : nullptr; }
winampDSPHeader header { 0x20, title, getModule };
}

extern "C" __declspec (dllexport) winampDSPHeader* winampDSPGetHeader2 (HWND) { return &header; }

BOOL WINAPI DllMain (HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
        juce::Process::setCurrentModuleInstanceHandle (instance);
    return TRUE;
}
