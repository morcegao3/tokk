#include "Processor.h"
#include "Editor.h"

using namespace juce;

static AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto num = [&] (const char* id, const char* name, float lo, float hi, float step, float def, const char* unit, bool log = false)
    {
        NormalisableRange<float> range (lo, hi, step);
        if (log) range = NormalisableRange<float> (lo, hi, [] (float a, float b, float v) { return a * std::pow (b / a, v); }, [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); },
                                                   [step] (float a, float b, float v) { return jlimit (a, b, step * std::round (v / step)); });
        const String u (unit); const int places = step >= 1 ? 0 : 1;
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([u, places] (float v, int) { return (places == 0 ? String (roundToInt (v)) : String (v, 1)) + u; })
                                           .withValueFromStringFunction ([] (const String& s) { return s.replaceCharacter (',', '.').getFloatValue(); })));
    };
    auto sw = [&] (const char* id, const char* name) { layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, true)); };

    num ("pl", "Punch level", 0, 120, 1, 100, " %"); num ("pt", "Punch tune", -24, 24, 0.1f, 0, " st"); num ("pg", "Punch pogo", 0, 100, 1, 0, " %");
    num ("tl", "Tail level", 0, 150, 1, 100, " %");  num ("gap", "Tail start", 20, 200, 1, 70, " ms");  num ("len", "Tail length", 100, 2400, 1, 392, " ms", true);
    num ("tt", "Tail tune", -24, 24, 0.1f, 0, " st"); num ("bend", "Tail drop", 0, 12, 0.5f, 0, " st");
    sw ("oG", "Gate on"); num ("gt", "Gate depth", 0, 100, 1, 0, " %"); num ("gr", "Gate rate", 2, 8, 1, 4, " /beat"); num ("gw", "Gate width", 15, 95, 1, 60, " %"); num ("gp", "Gate step", 0, 12, 1, 0, " st");
    const float fl[] { 60, 250, 800 }, fh[] { 600, 3000, 7000 }, fd[] { 140, 850, 2400 }, dd[] { 48, 52, 42 }, bd[] { 8, 11, 13 };
    for (int i = 0; i < 3; ++i)
    {
        const String n (i + 1), d = "Dist " + n + " ";
        sw (("o" + n).toRawUTF8(), (d + "on").toRawUTF8());
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "y" + n, 1 }, d + "type", TokkProcessor::distNames(), i));
        num (("d" + n).toRawUTF8(), (d + "drive").toRawUTF8(), 0, 100, 1, dd[i], " %"); num (("f" + n).toRawUTF8(), (d + "freq").toRawUTF8(), fl[i], fh[i], 5, fd[i], " Hz", true); num (("q" + n).toRawUTF8(), (d + "boost").toRawUTF8(), -12, 24, 0.5f, bd[i], " dB");
    }
    num ("dm", "Dist mix", 0, 100, 1, 0, " %"); num ("br", "Dist tone", 0, 100, 1, 62, " %"); num ("cl", "Clip", 0, 100, 1, 0, " %"); num ("vol", "Output", -24, 6, 0.1f, 0, " dB");
    sw ("oE", "EQ on");
    const float el[] { 30, 60, 300, 2000 }, eh[] { 400, 2000, 8000, 15000 }, ed[] { 60, 300, 2000, 8000 };
    for (int i = 0; i < 4; ++i)
    {
        const String n (i + 1), e = "EQ " + n + " ";
        num (("ef" + n).toRawUTF8(), (e + "freq").toRawUTF8(), el[i], eh[i], 1, ed[i], " Hz", true); num (("eg" + n).toRawUTF8(), (e + "gain").toRawUTF8(), -15, 15, 0.5f, 0, " dB");
        if (i == 1 || i == 2) num (("eq" + n).toRawUTF8(), (e + "Q").toRawUTF8(), 0.3f, 8, 0.1f, 1, "", true);
    }
    return layout;
}

TokkProcessor::TokkProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)), state (*this, nullptr, "Tokk", makeLayout())
{
    startTimer (500);
}
TokkProcessor::~TokkProcessor() { stopTimer(); }

void TokkProcessor::timerCallback()
{
    std::erase_if (retained, [] (const auto& k) { return k.use_count() == 1; });
}

tokk::Params TokkProcessor::readParams() const
{
    tokk::Params p;
    p.punchLevel = raw ("pl"); p.punchTune = raw ("pt"); p.pogo = raw ("pg");
    p.tailLevel = raw ("tl"); p.tailStart = raw ("gap"); p.length = raw ("len"); p.tailTune = raw ("tt"); p.drop = raw ("bend");
    p.gateOn = raw ("oG") > 0.5f; p.gateDepth = raw ("gt"); p.gateRate = raw ("gr"); p.gateWidth = raw ("gw"); p.gateStep = raw ("gp");
    static const char* id[3][5] { { "o1", "y1", "d1", "f1", "q1" }, { "o2", "y2", "d2", "f2", "q2" }, { "o3", "y3", "d3", "f3", "q3" } };
    for (size_t i = 0; i < 3; ++i) { p.distOn[i] = raw (id[i][0]) > 0.5f; p.distType[i] = (int) raw (id[i][1]); p.drive[i] = raw (id[i][2]); p.freq[i] = raw (id[i][3]); p.boost[i] = raw (id[i][4]); }
    p.distMix = raw ("dm"); p.tone = raw ("br"); p.clip = raw ("cl"); p.eqOn = raw ("oE") > 0.5f;
    static const char* ef[] { "ef1", "ef2", "ef3", "ef4" }; static const char* eg[] { "eg1", "eg2", "eg3", "eg4" };
    for (size_t i = 0; i < 4; ++i) { p.eqFreq[i] = raw (ef[i]); p.eqGain[i] = raw (eg[i]); }
    p.eqQ[1] = raw ("eq2"); p.eqQ[2] = raw ("eq3");
    return p;
}

void TokkProcessor::prepareToPlay (double sr, int) { sampleRate = sr; bus.reset(); for (auto& v : voices) v.stop(); }

void TokkProcessor::noteOn (int note, float velocity, const tokk::Params& p)
{
    std::shared_ptr<const tokk::Kick> k;
    { const SpinLock::ScopedTryLockType lock (kickLock); if (lock.isLocked()) k = forAudio; }
    if (k == nullptr) return;
    tokk::Voice* target = nullptr;
    for (auto& v : voices) { if (v.active()) v.choke(); else if (target == nullptr) target = &v; }   // mono: a new kick cuts the last one
    if (target == nullptr) { target = &voices[0]; for (auto& v : voices) if (v.choking()) { target = &v; break; } }
    // FL's default velocity (100) plays at full level; lower values are softer
    target->start (std::move (k), note, jmin (1.0, velocity * 127.0 / 100.0), sampleRate, p);
    lastNote = note;
}

void TokkProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;
    buffer.clear();
    if (auto* head = getPlayHead()) if (auto pos = head->getPosition()) if (auto b = pos->getBpm()) if (*b > 20) bpm = *b;
    const auto p = readParams(); const int n = buffer.getNumSamples(); auto* l = buffer.getWritePointer (0); auto* r = buffer.getWritePointer (1);

    if (const int note = previewNote.exchange (-1); note >= 0) noteOn (note, 0.8f, p);
    int at = 0;
    auto renderTo = [&] (int end) { if (end > at) for (auto& v : voices) v.render (l + at, r + at, end - at, p, bpm); at = jmax (at, end); };
    for (const auto m : midi)
    {
        const auto msg = m.getMessage();
        if (msg.isNoteOn()) { renderTo (jlimit (0, n, m.samplePosition)); noteOn (msg.getNoteNumber(), msg.getFloatVelocity(), p); }
        else if (msg.isAllSoundOff()) { renderTo (jlimit (0, n, m.samplePosition)); for (auto& v : voices) v.choke(); }
    }
    renderTo (n);
    bus.process (l, r, n, p, sampleRate);
    buffer.applyGain (Decibels::decibelsToGain (raw ("vol")));
    midi.clear();

    level = jmax (level.load(), buffer.getMagnitude (0, n));
    double ms = -1; for (auto& v : voices) if (v.active() && ! v.choking()) ms = v.timeMs();
    playMs = ms;
}

void TokkProcessor::setKick (std::shared_ptr<const tokk::Kick> k, const String& name)
{
    if (current) retained.push_back (current);
    current = k; kickName = name;
    { const SpinLock::ScopedLockType lock (kickLock); std::swap (forAudio, k); }
    ++kickVersion;
}

void TokkProcessor::setParam (const String& id, float value)
{
    if (auto* p = state.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (value)); p->endChangeGesture(); }
}

bool TokkProcessor::loadKick (const File& file)
{
    AudioFormatManager formats; formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples < 64 || reader->sampleRate <= 0) return false;

    const int len = (int) std::min ((int64) reader->lengthInSamples, (int64) (reader->sampleRate * 6));
    AudioBuffer<float> in (2, len + 512); in.clear();
    if (! reader->read (&in, 0, len, 0, true, true)) return false;
    if (reader->numChannels == 1) in.copyFrom (1, 0, in, 0, 0, len);

    const double ratio = reader->sampleRate / tokk::kSampleRate; const int out = (int) (len / ratio);
    auto k = std::make_shared<tokk::Kick>(); std::vector<float>* dest[2] { &k->l, &k->r };
    for (int c = 0; c < 2; ++c)
    {
        dest[c]->resize ((size_t) out);
        if (std::abs (ratio - 1) < 1e-9) std::copy_n (in.getReadPointer (c), out, dest[c]->begin());
        else { WindowedSincInterpolator s; const auto delay = (int) (s.getBaseLatency() / ratio); std::vector<float> tmp ((size_t) (out + delay)); s.process (ratio, in.getReadPointer (c), tmp.data(), out + delay, len + 512, 0); std::copy_n (tmp.begin() + delay, out, dest[c]->begin()); }
    }
    // normalise, and trim silence before the punch
    float peak = 0; for (auto* d : dest) for (float v : *d) peak = jmax (peak, std::abs (v));
    if (peak < 1e-5f) return false;
    size_t a = 0; while (a < k->l.size() && jmax (std::abs (k->l[a]), std::abs (k->r[a])) < peak * 0.01f) ++a;
    a = a > 20 ? a - 20 : 0; const size_t keep = jmin (k->l.size() - a, (size_t) (tokk::kSampleRate * 4));
    for (auto* d : dest) { *d = std::vector<float> (d->begin() + (long) a, d->begin() + (long) (a + keep)); for (float& v : *d) v /= peak; }
    k->analyse();
    const double beat = 60000.0 / bpm - 8, natural = k->tailEnd (k->start / 1000 * tokk::kSampleRate) / tokk::kSampleRate * 1000;
    setKick (k, file.getFileNameWithoutExtension());
    setParam ("gap", (float) k->start); setParam ("len", (float) jmin (natural, beat)); setParam ("tt", 0); setParam ("pt", 0);
    return true;
}

void TokkProcessor::findTail() { if (current) setParam ("gap", (float) current->start); }

void TokkProcessor::resetSound()
{
    for (auto* p : getParameters()) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
    findTail();
}

// The kick travels inside the project, so it still plays if the file is moved or deleted.
void TokkProcessor::getStateInformation (MemoryBlock& dest)
{
    MemoryOutputStream out (dest, false); out.writeInt (0x544b4b31);
    if (auto xml = state.copyState().createXml()) out.writeString (xml->toString()); else out.writeString ({});
    const auto k = current; out.writeString (kickName); out.writeInt (k ? (int) k->l.size() : 0);
    if (k) { GZIPCompressorOutputStream zip (out, 5); zip.write (k->l.data(), k->l.size() * sizeof (float)); zip.write (k->r.data(), k->r.size() * sizeof (float)); }
}

void TokkProcessor::setStateInformation (const void* data, int size)
{
    MemoryInputStream in (data, (size_t) size, false); if (in.readInt() != 0x544b4b31) return;
    if (auto xml = parseXML (in.readString())) if (xml->hasTagName (state.state.getType())) state.replaceState (ValueTree::fromXml (*xml));
    const auto name = in.readString(); const int n = in.readInt(); if (n <= 0 || n > 44100 * 10) return;
    GZIPDecompressorInputStream zip (in); auto k = std::make_shared<tokk::Kick>(); k->l.resize ((size_t) n); k->r.resize ((size_t) n);
    const int bytes = n * (int) sizeof (float); if (zip.read (k->l.data(), bytes) != bytes || zip.read (k->r.data(), bytes) != bytes) return;
    k->analyse(); setKick (k, name);
}

AudioProcessorEditor* TokkProcessor::createEditor() { return new TokkEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TokkProcessor(); }
