#include "Processor.h"
#include "Editor.h"

using juce::var;
using juce::String;

namespace
{
juce::File prefsFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        // Nombre anterior del plugin: se mantiene para no perder ajustes ni esquemas.
        .getChildFile ("Seven Phases Remote").getChildFile ("settings.json");
}

var makeObject() { return var (new juce::DynamicObject()); }
void put (var& o, const juce::Identifier& k, const var& v) { o.getDynamicObject()->setProperty (k, v); }

String textFor (int index, int v)
{
    const auto& d = sa::descriptors[index];
    const String unit (d.unit);
    if (index == sa::avrgSlope) return String (.5 * v, 1);
    if (unit == "s")            return String (.001 * v, 1);
    if (unit == "bool")         return v ? "On" : "Off";
    if (unit.contains (", "))   return juce::StringArray::fromTokens (unit, ",", "")[v].trim();
    return String (v);
}
}

Processor::Processor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo())
                                       .withOutput ("Output", juce::AudioChannelSet::stereo())),
      Thread ("Seven Phases Meters")
{
    prefs = loadPrefs();
    const auto saved = prefs["defaults"], savedColors = prefs["colors"];

    for (int i = 0; i < sa::settingsCount; ++i)
    {
        const auto& d = sa::descriptors[i];
        const int v = juce::jlimit (d.min, d.max, (int) saved.getProperty (d.id, d.def));
        const auto name = String (d.group) + " " + d.label;
        // El valor interno va en pasos (0..n) para respetar los saltos del original.
        addParameter (params[i] = new juce::AudioParameterInt (
            juce::ParameterID { d.id, 1 }, name, 0, (d.max - d.min) / d.step, (v - d.min) / d.step,
            juce::AudioParameterIntAttributes()
                .withLabel (String (d.unit).contains (", ") || String (d.unit) == "bool" ? "" : d.unit)
                .withStringFromValueFunction ([i] (int s, int) { return textFor (i, sa::descriptors[i].min + s * sa::descriptors[i].step); })));
        params[i]->addListener (this);
    }
    for (int i = 0; i < sa::colorsCount; ++i)
        colors[i] = (uint32_t) (juce::int64) savedColors.getProperty (sa::colors[i].id, (juce::int64) sa::colors[i].def);

    link.makeHello = [this] { return helloJson(); };
    link.onCommand = [this] (const var& c)
    {
        const juce::ScopedLock sl (queueLock);
        if (queue.size() < 1000)
            queue.add (c);
        triggerAsyncUpdate();
    };
    link.setManualHost (prefs["host"].toString());
}

Processor::~Processor()
{
    link.stop();
    stopThread (2000);
    cancelPendingUpdate();
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return in == l.getMainOutputChannelSet()
        && (in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono());
}

void Processor::prepareToPlay (double sampleRate, int)
{
    rate = sampleRate;
    // Aquí y no en el constructor: los escaneos de plugins no deben tocar la red.
    startThread();
    link.start();
}

template <typename T>
void Processor::analyse (juce::AudioBuffer<T>& b)
{
    // El audio pasa intacto: sólo se lee.
    if (b.getNumChannels() > 0)
        analyzer.process (b.getReadPointer (0), b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0),
                          b.getNumSamples(), value (sa::inputChannel));
}

void Processor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)  { analyse (b); }
void Processor::processBlock (juce::AudioBuffer<double>& b, juce::MidiBuffer&) { analyse (b); }

int Processor::value (int i) const
{
    return sa::descriptors[i].min + params[i]->get() * sa::descriptors[i].step;
}

void Processor::setValue (int i, int v)
{
    const auto& d = sa::descriptors[i];
    const int step = (juce::jlimit (d.min, d.max, v) - d.min) / d.step;
    if (step == params[i]->get())
        return;
    params[i]->beginChangeGesture();
    *params[i] = step;
    params[i]->endChangeGesture();
}

// ---------------------------------------------------------------------------

void Processor::run()
{
    sa::Meters meters (pollMs);
    sa::Analyzer::Peaks last;
    double fs = 0;
    int bpo = 0, idle = 0;
    auto next = juce::Time::getMillisecondCounterHiRes();

    while (! threadShouldExit())
    {
        static constexpr int bpos[] = { 3, 4, 6 };
        const int newBpo = bpos[value (sa::bandsPerOctave)];
        if (! juce::exactlyEqual (fs, rate.load()) || bpo != newBpo)
        {
            fs = rate;
            bpo = newBpo;
            analyzer.update (fs, bpo);
            meters.reset (analyzer.bands);
            last = {};
            stateDirty = true;
        }
        if (resetMeters.exchange (false))
            meters.reset (analyzer.bands);

        // Con buffers grandes hay lecturas sin audio nuevo: se repite la última,
        // como el original, y a los 250 ms se considera silencio.
        const auto now = analyzer.read();
        if (now.samples > 0)                    { last = now; idle = 0; }
        else if ((idle += pollMs) > 250)        { last = {}; }

        meters.tick (last, { value (sa::peakDecay), value (sa::holdInfinite), value (sa::holdTime),
                             value (sa::holdDecay), value (sa::avrgTime), value (sa::avrgSlope) });

        if (stateDirty.exchange (false))
            link.publishState (stateJson());

        // Cuadro: u8 bandas, y pico, retención y media en int16 LE (centésimas de dB).
        juce::MemoryOutputStream out;
        const int n = analyzer.bands;
        out.writeByte ((char) n);
        for (auto* a : { meters.peak, meters.hold, meters.avrg })
            for (int i = 0; i < n; ++i)
                out.writeShort ((short) juce::roundToInt (juce::jlimit (-300., 300., a[i]) * 100));
        link.publishFrame (out.getData(), out.getDataSize());

        next += pollMs;
        const auto t = juce::Time::getMillisecondCounterHiRes();
        if (t - next > 200)
            next = t;
        if (next > t)
            wait (juce::jmax (1, (int) (next - t)));
    }
}

String Processor::helloJson() const
{
    auto o = makeObject();
    put (o, "version", 1);
    juce::Array<var> ps, cs, names;
    for (const auto& d : sa::descriptors)
    {
        auto p = makeObject();
        put (p, "id", d.id); put (p, "group", d.group); put (p, "label", d.label); put (p, "unit", d.unit);
        put (p, "min", d.min); put (p, "max", d.max); put (p, "step", d.step);
        ps.add (p);
    }
    for (const auto& c : sa::colors)   cs.add (c.label);
    for (const auto& p : sa::presets)  names.add (p.name);
    put (o, "params", ps); put (o, "colors", cs); put (o, "presets", names);
    return juce::JSON::toString (o, true);
}

String Processor::stateJson() const
{
    auto o = makeObject();
    juce::Array<var> v, c, s;
    for (int i = 0; i < sa::settingsCount; ++i) v.add (value (i));
    for (const auto& x : colors)                c.add ((juce::int64) x.load());
    juce::StringArray names;
    for (const auto& x : sa::schemes)           names.add (x.name);
    {
        const juce::ScopedLock sl (prefsLock);
        if (auto* user = prefs["schemes"].getDynamicObject())
            for (const auto& p : user->getProperties())
                names.addIfNotAlreadyThere (p.name.toString());
        put (o, "keepColors", (bool) prefs.getProperty ("keepColors", true));
    }
    names.sortNatural();
    for (const auto& n : names) s.add (n);
    put (o, "values", v); put (o, "colors", c); put (o, "schemes", s);
    put (o, "bands", analyzer.bands); put (o, "freqMin", analyzer.freqMin); put (o, "freqMax", analyzer.freqMax);
    return juce::JSON::toString (o, true);
}

// ---------------------------------------------------------------------------

void Processor::handleAsyncUpdate()
{
    juce::Array<var> commands;
    {
        const juce::ScopedLock sl (queueLock);
        commands.swapWith (queue);
    }
    for (const auto& c : commands)
        execute (c);
}

void Processor::execute (const var& c)
{
    {
        // Otra pista pudo guardar un esquema o los valores por defecto.
        const juce::ScopedLock sl (prefsLock);
        prefs = loadPrefs();
    }
    const auto op = c["op"].toString();
    const int i = c.getProperty ("i", -1);

    const auto saveColors = [this]
    {
        auto o = makeObject();
        for (int k = 0; k < sa::colorsCount; ++k)
            put (o, sa::colors[k].id, (juce::int64) colors[k].load());
        return o;
    };

    if (op == "set" && juce::isPositiveAndBelow (i, (int) sa::settingsCount))
        setValue (i, c["v"]);
    else if (op == "color" && juce::isPositiveAndBelow (i, sa::colorsCount))
    {
        const auto v = (uint32_t) (juce::int64) c["v"];
        colors[i] = i >= 6 ? v | 0xff000000u : v; // los fondos no tienen opacidad
        if (c["save"])
        {
            const auto o = saveColors();
            const juce::ScopedLock sl (prefsLock);
            put (prefs, "colors", o);
            savePrefs();
        }
    }
    else if (op == "preset" && juce::isPositiveAndNotGreaterThan (i, sa::presetsCount)) // 0 = Default
    {
        var saved;
        bool keep;
        {
            const juce::ScopedLock sl (prefsLock);
            saved = prefs["defaults"];
            keep = prefs.getProperty ("keepColors", true);
        }
        for (int k = 0; k < sa::settingsCount; ++k)
            setValue (k, i > 0 ? sa::presets[i - 1].value[k]
                               : (int) saved.getProperty (sa::descriptors[k].id, sa::descriptors[k].def));
        if (! keep)
            for (int k = 0; k < sa::colorsCount; ++k)
                colors[k] = sa::colors[k].def;
    }
    else if (op == "reset")
        resetMeters = true;
    else if (op == "saveDefault")
    {
        auto o = makeObject();
        for (int k = 0; k < sa::settingsCount; ++k)
            put (o, sa::descriptors[k].id, value (k));
        const juce::ScopedLock sl (prefsLock);
        put (prefs, "defaults", o);
        savePrefs();
    }
    else if (op == "keepColors")
    {
        const juce::ScopedLock sl (prefsLock);
        put (prefs, "keepColors", (bool) c["v"]);
        savePrefs();
    }
    else if (op == "scheme")
    {
        const auto name = c["name"].toString().trim().substring (0, 60);
        const auto action = c["action"].toString();
        if (name.isEmpty())
            return;

        const juce::ScopedLock sl (prefsLock);
        auto all = prefs["schemes"].isObject() ? prefs["schemes"] : makeObject();
        const juce::Identifier key (name);
        if (action == "save")
            put (all, key, saveColors());
        else if (action == "delete")
            all.getDynamicObject()->removeProperty (key);
        else if (action == "load")
        {
            const auto user = all[key];
            for (const auto& s : sa::schemes)
                if (name == s.name)
                    for (int k = 0; k < sa::colorsCount; ++k)
                        colors[k] = s.value[k];
            if (user.isObject())
                for (int k = 0; k < sa::colorsCount; ++k)
                    colors[k] = (uint32_t) (juce::int64) user.getProperty (sa::colors[k].id, (juce::int64) colors[k].load());
            put (prefs, "colors", saveColors());
        }
        put (prefs, "schemes", all);
        savePrefs();
    }
    stateDirty = true;
}

// ---------------------------------------------------------------------------

var Processor::loadPrefs() const
{
    auto v = juce::JSON::parse (prefsFile());
    return v.isObject() ? v : makeObject();
}

void Processor::savePrefs()
{
    const auto f = prefsFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText (juce::JSON::toString (prefs));
}

String Processor::getManualHost() const
{
    const juce::ScopedLock sl (prefsLock);
    return prefs["host"].toString();
}

void Processor::setManualHost (const String& h)
{
    {
        const juce::ScopedLock sl (prefsLock);
        prefs = loadPrefs();
        put (prefs, "host", h.trim());
        savePrefs();
    }
    link.setManualHost (h);
}

String Processor::getNotes() const
{
    const juce::ScopedLock sl (prefsLock);
    return notes;
}

void Processor::setNotes (const String& n)
{
    {
        const juce::ScopedLock sl (prefsLock);
        if (notes == n)
            return;
        notes = n;
    }
    link.publishNotes (n);
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); // que el DAW ofrezca guardar
}

void Processor::getStateInformation (juce::MemoryBlock& block)
{
    auto o = makeObject();
    for (int i = 0; i < sa::settingsCount; ++i) put (o, sa::descriptors[i].id, value (i));
    for (int i = 0; i < sa::colorsCount; ++i)   put (o, sa::colors[i].id, (juce::int64) colors[i].load());
    put (o, "notes", getNotes());
    const auto s = juce::JSON::toString (o, true);
    block.replaceAll (s.toRawUTF8(), s.getNumBytesAsUTF8());
}

void Processor::setStateInformation (const void* data, int size)
{
    const auto o = juce::JSON::parse (String::fromUTF8 (static_cast<const char*> (data), size));
    if (! o.isObject())
        return;
    for (int i = 0; i < sa::settingsCount; ++i)
    {
        const auto& d = sa::descriptors[i];
        if (o.hasProperty (d.id))
            *params[i] = (juce::jlimit (d.min, d.max, (int) o[d.id]) - d.min) / d.step;
    }
    for (int i = 0; i < sa::colorsCount; ++i)
        colors[i] = (uint32_t) (juce::int64) o.getProperty (sa::colors[i].id, (juce::int64) colors[i].load());
    stateDirty = true;
    if (o.hasProperty ("notes"))
    {
        const auto n = o["notes"].toString();
        {
            const juce::ScopedLock sl (prefsLock);
            notes = n;
        }
        link.publishNotes (n);
    }
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
