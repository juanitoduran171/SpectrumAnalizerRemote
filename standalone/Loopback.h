#pragma once
#include <juce_core/juce_core.h>

// Lo que suena en el PC (WASAPI loopback). JUCE no lo trae. Sólo Windows.
class Loopback : private juce::Thread
{
public:
    // Hilo de captura
    std::function<void (double sampleRate)> onStart;
    std::function<void (const float* left, const float* right, int samples)> onAudio;

    Loopback() : Thread ("Desktop audio") {}
    ~Loopback() override { stop(); }

    static bool available();
    void start() { startThread (Priority::high); }
    void stop()  { stopThread (3000); running = false; }
    bool isCapturing() const { return running; }

private:
    void run() override;
    void capture();
    std::atomic<bool> running { false };
};
