#include "Link.h"

void Link::stop()
{
    stopThread (5000);
}

void Link::setManualHost (const juce::String& h)
{
    const juce::ScopedLock sl (lock);
    if (manualHost != h.trim())
    {
        manualHost = h.trim();
        retarget = true;
        notify();
    }
}

void Link::publishState (const juce::String& json)
{
    const juce::ScopedLock sl (lock);
    state = json;
    ++stateSeq;
}

void Link::publishNotes (const juce::String& n)
{
    const juce::ScopedLock sl (lock);
    notes = n;
    ++notesSeq;
}

void Link::publishFrame (const void* data, size_t size)
{
    const juce::ScopedLock sl (lock);
    frame.replaceAll (data, size);
    ++frameSeq;
}

juce::String Link::getHost() const
{
    const juce::ScopedLock sl (lock);
    return host;
}

void Link::run()
{
    while (! threadShouldExit())
    {
        juce::String target;
        {
            const juce::ScopedLock sl (lock);
            retarget = false;
            target = manualHost;
        }

        if (target.isEmpty())
        {
            if (status != Status::busy)
                status = Status::searching;
            target = discover();
        }

        if (target.isNotEmpty() && ! threadShouldExit())
        {
            {
                const juce::ScopedLock sl (lock);
                host = target;
            }
            if (status != Status::busy)
                status = Status::connecting;
            juce::StreamingSocket socket;
            if (socket.connect (target, port, 1500))
                serve (socket);
        }
        if (! threadShouldExit() && ! retarget)
            wait (1000);
    }
}

juce::String Link::discover()
{
    juce::DatagramSocket udp (true);
    if (! udp.bindToPort (0))
        return {};

    // Una pregunta por cada tarjeta de red: 255.255.255.255 sólo sale por una.
    juce::StringArray targets { "255.255.255.255" };
    for (const auto& a : juce::IPAddress::getAllAddresses())
        if (! a.isIPv6 && a != juce::IPAddress::local())
            targets.addIfNotAlreadyThere (juce::IPAddress::getInterfaceBroadcastAddress (a).toString());
    for (const auto& t : targets)
        if (t != "0.0.0.0")
            udp.write (t, port, "SPHA?", 5);

    const auto deadline = juce::Time::getMillisecondCounter() + 700;
    while (! threadShouldExit() && ! retarget && juce::Time::getMillisecondCounter() < deadline)
    {
        if (udp.waitUntilReady (true, 50) != 1)
            continue;
        char buffer[16];
        juce::String sender;
        int senderPort = 0;
        const int n = udp.read (buffer, sizeof buffer, false, sender, senderPort);
        if (n == 5 && std::memcmp (buffer, "SPHA!", 5) == 0)
            return sender;
    }
    return {};
}

bool Link::send (juce::StreamingSocket& s, char type, const void* data, size_t size)
{
    juce::MemoryOutputStream out;
    out.writeInt ((int) size + 1); // little endian
    out.writeByte (type);
    out.write (data, size);

    auto* p = static_cast<const char*> (out.getData());
    auto left = (int) out.getDataSize();
    while (left > 0)
    {
        const int n = s.write (p, left);
        if (n <= 0)
            return false;
        p += n;
        left -= n;
    }
    return true;
}

void Link::serve (juce::StreamingSocket& s)
{
    const auto hello = makeHello();
    if (! send (s, 'H', hello.toRawUTF8(), hello.getNumBytesAsUTF8()))
        return;

    int sentState = -1, sentFrame = -1, sentNotes = -1;
    auto lastWritable = juce::Time::getMillisecondCounter();
    juce::MemoryBlock in;

    while (! threadShouldExit() && ! retarget)
    {
        const int ready = s.waitUntilReady (true, 3);
        if (ready < 0)
            return;
        if (ready == 1)
        {
            char buffer[4096];
            const int n = s.read (buffer, sizeof buffer, false);
            if (n <= 0)
                return;
            in.append (buffer, (size_t) n);

            while (in.getSize() >= 5)
            {
                const auto size = juce::ByteOrder::littleEndianInt (in.getData());
                if (size < 1 || size > 65536)
                    return;
                if (in.getSize() < 4 + size)
                    break;
                const auto* body = static_cast<const char*> (in.getData()) + 4;
                if (body[0] == 'B')
                {
                    status = Status::busy;
                    return;
                }
                if (body[0] == 'C')
                    onCommand (juce::JSON::parse (juce::String::fromUTF8 (body + 1, (int) size - 1)));
                in.removeSection (0, 4 + size);
            }
        }

        // Si el iPad no da abasto se saltan cuadros; nunca se hace cola.
        const auto now = juce::Time::getMillisecondCounter();
        if (s.waitUntilReady (false, 0) != 1)
        {
            if (now - lastWritable > 3000)
                return;
            continue;
        }
        lastWritable = now;

        juce::String newState, newNotes;
        bool sendNotes = false;
        juce::MemoryBlock newFrame;
        {
            const juce::ScopedLock sl (lock);
            if (sentState != stateSeq && state.isNotEmpty()) { newState = state; sentState = stateSeq; }
            if (sentNotes != notesSeq) { newNotes = notes; sentNotes = notesSeq; sendNotes = true; }
            if (sentFrame != frameSeq) { newFrame = frame; sentFrame = frameSeq; }
        }
        if (newState.isNotEmpty())
        {
            if (! send (s, 'S', newState.toRawUTF8(), newState.getNumBytesAsUTF8()))
                return;
        }
        if (sendNotes && ! send (s, 'N', newNotes.toRawUTF8(), newNotes.getNumBytesAsUTF8()))
            return;
        if (! newFrame.isEmpty())
        {
            if (! send (s, 'F', newFrame.getData(), newFrame.getSize()))
                return;
            // El iPad rechaza al instante si está ocupado; pasado eso, es nuestro.
            status = Status::connected;
        }
    }
}
