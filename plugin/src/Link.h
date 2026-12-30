#pragma once
#include <juce_core/juce_core.h>

// Conexión con el iPad. El iPad es el servidor y el plugin el cliente, así
// Windows no tiene que abrir ningún puerto de entrada.
//
//   Descubrimiento: UDP broadcast "SPHA?" al 7700; el iPad contesta "SPHA!".
//   Datos: TCP 7700, mensajes [u32 LE longitud][u8 tipo][contenido].
//     plugin -> iPad   'H' JSON tablas fijas   'S' JSON estado   'F' cuadro binario
//                      'N' notas del usuario (texto UTF-8, vacío = no hay)
//     iPad -> plugin   'C' JSON orden          'B' ocupado con otra instancia
class Link : private juce::Thread
{
public:
    enum class Status { searching, connecting, connected, busy };
    static constexpr int port = 7700;

    std::function<juce::String()> makeHello;               // hilo de red
    std::function<void (const juce::var&)> onCommand;      // hilo de red

    Link() : Thread ("Seven Phases Link") {}
    ~Link() override { stop(); }

    void start() { startThread(); }
    void stop();

    void setManualHost (const juce::String&); // vacío = buscar solo
    void publishState (const juce::String& json);
    void publishNotes (const juce::String&);
    void publishFrame (const void* data, size_t size);

    Status getStatus() const { return status; }
    juce::String getHost() const;

private:
    void run() override;
    juce::String discover();
    void serve (juce::StreamingSocket&);
    static bool send (juce::StreamingSocket&, char type, const void*, size_t);

    mutable juce::CriticalSection lock;
    juce::String manualHost, host, state, notes;
    juce::MemoryBlock frame;
    int stateSeq = 0, frameSeq = 0, notesSeq = 0;
    std::atomic<bool> retarget { false };
    std::atomic<Status> status { Status::searching };
};
