#include "Processor.h"
#include "Editor.h"
#include "Seeds.h"
using namespace juce;

const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> all = []
    {
        std::vector<ParamDef> v; const auto& first = tokk::kSeeds_Euphoric[0];
        for (int i = 0; i < 29; ++i)
        {
            const auto& d = tokk::kSynth[i]; float lo = (float) d.lo, hi = (float) d.hi; if (String (d.id) == "tst") { lo = 20; hi = 200; }
            const float step = hi > 100 ? 1.0f : 0.01f; const String layer = d.layer >= 0 ? String (kLayerNames[d.layer]) + " " : i == 13 ? "Punch synth " : i == 26 ? "Tail synth " : i == 24 ? "Tail " : "";
            v.push_back ({ d.id, layer + String (d.name).toLowerCase(), lo, hi, step, (float) tokk::synthValue (i, first[i]), d.unit, d.log });
        }
        for (int i = 0; i < tokk::kLayers; ++i)
        {
            const String n (i), l = String (kLayerNames[i]) + " "; v.push_back ({ "lv" + n, l + "level", 0, 150, 1, 100, " %", false }); v.push_back ({ "tn" + n, l + "tune", -24, 24, 0.1f, 0, " st", false }); v.push_back ({ "fr" + n, l + "from", 0, 400, 1, 0, " ms", false });
            v.push_back ({ "lo" + n, l + "low cut", 20, 5000, 1, 20, " Hz", true }); v.push_back ({ "hi" + n, l + "high cut", 200, 20000, 1, 20000, " Hz", true });
        }
        auto add = [&] (const char* id, const char* n, float a, float b, float s, float d, const char* u, bool g = false) { v.push_back ({ id, n, a, b, s, d, u, g }); };
        add ("tkp", "Tok pitch", 90, 420, 1, 190, " Hz", true); add ("tkd", "Tok length", 8, 90, 1, 35, " ms", true); add ("tks", "Tok snap", 0, 100, 1, 50, " %"); add ("ckf", "Click tone", 1200, 9000, 10, 4000, " Hz", true); add ("ckd", "Click length", 0.5f, 15, 0.1f, 3, " ms", true); add ("txd", "Texture length", 30, 900, 1, 200, " ms", true); add ("txl", "Texture low", 200, 5000, 10, 900, " Hz", true);
        add ("len", "Length", 100, 2400, 1, 392, " ms", true); add ("bend", "Tail drop", 0, 12, 0.5f, 0, " st");
        add ("gt", "Gate depth", 0, 100, 1, 0, " %"); add ("gr", "Gate rate", 2, 8, 1, 4, " /beat"); add ("gw", "Gate width", 15, 95, 1, 60, " %"); add ("gp", "Gate step", 0, 12, 1, 0, " st");
        const float fl[] { 60, 250, 800 }, fh[] { 600, 3000, 7000 }, fd[] { 140, 850, 2400 }; for (int i = 0; i < 3; ++i) { const String n (i + 1), d = "Dist " + n + " "; v.push_back ({ "d" + n, d + "drive", 0, 100, 1, 30, " %", false }); v.push_back ({ "f" + n, d + "freq", fl[i], fh[i], 5, fd[i], " Hz", true }); v.push_back ({ "q" + n, d + "boost", -12, 24, 0.5f, 8, " dB", false }); }
        add ("dm", "Dist mix", 0, 100, 1, 0, " %"); add ("br", "Dist tone", 0, 100, 1, 62, " %"); add ("ott", "OTT", 0, 100, 1, 0, " %"); add ("wd", "Width", 0, 100, 1, 30, " %"); add ("cl", "Clip", 0, 100, 1, 0, " %"); add ("vol", "Output", -24, 6, 0.1f, 0, " dB");
        const float el[] { 30, 60, 300, 2000 }, eh[] { 400, 2000, 8000, 15000 }, ed[] { 60, 300, 2000, 8000 }; for (int i = 0; i < 4; ++i) { const String n (i + 1), e = "EQ " + n + " "; v.push_back ({ "ef" + n, e + "freq", el[i], eh[i], 1, ed[i], " Hz", true }); v.push_back ({ "eg" + n, e + "gain", -15, 15, 0.5f, 0, " dB", false }); if (i == 1 || i == 2) v.push_back ({ "eq" + n, e + "Q", 0.3f, 8, 0.1f, 1, "", true }); }
        for (int i = 0; i < 5; ++i) { const String n (i + 1); v.push_back ({ "cv" + n, "Volume curve " + n, 0, 150, 1, 100, " %", false }); v.push_back ({ "cp" + n, "Pitch curve " + n, -12, 12, 0.1f, 0, " st", false }); }
        return v;
    }();
    return all;
}
static const char* const kSwitches[][2] { { "on0", "Punch on" }, { "on1", "Tok on" }, { "on2", "Click on" }, { "on3", "Tail on" }, { "on4", "Texture on" }, { "oG", "Gate on" }, { "o1", "Dist 1 on" }, { "o2", "Dist 2 on" }, { "o3", "Dist 3 on" }, { "oE", "EQ on" } };

static AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : paramDefs())
    {
        NormalisableRange<float> range (d.lo, d.hi, d.step); const float step = d.step;
        if (d.log) range = NormalisableRange<float> (d.lo, d.hi, [] (float a, float b, float v) { return a * std::pow (b / a, v); }, [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); }, [step] (float a, float b, float v) { return jlimit (a, b, step * std::round (v / step)); });
        const String u = d.unit; const int places = step >= 1 ? 0 : step >= 0.1f ? 1 : 2;
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { d.id, 1 }, d.name, range, d.def, AudioParameterFloatAttributes().withStringFromValueFunction ([u, places] (float v, int) { return (places == 0 ? String (roundToInt (v)) : String (v, places)) + u; }).withValueFromStringFunction ([] (const String& s) { return s.replaceCharacter (',', '.').getFloatValue(); })));
    }
    for (auto& s : kSwitches) { const String id (s[0]); layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, s[1], id != "on1" && id != "on2" && id != "on4")); }
    for (int i = 1; i <= 3; ++i) layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "y" + String (i), 1 }, "Dist " + String (i) + " type", TokkProcessor::distNames(), i - 1));
    return layout;
}

TokkProcessor::TokkProcessor() : AudioProcessor (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)), Thread ("Tokk render"), state (*this, nullptr, "Tokk", makeLayout())
{
    title = "Skyline"; remember(); touch(); startThread(); startTimerHz (40);
}
TokkProcessor::~TokkProcessor() { stopTimer(); signalThreadShouldExit(); notify(); stopThread (4000); }

tokk::Model TokkProcessor::model() const
{
    auto v = [this] (const String& id) { return (double) value (id); }; tokk::Model m;
    for (int i = 0; i < 29; ++i) m.s[(size_t) i] = v (tokk::kSynth[i].id);
    for (int i = 0; i < tokk::kLayers; ++i) { auto& l = m.layer[(size_t) i]; const String n (i); const auto& s = slots[(size_t) i]; l.on = v ("on" + n) > 0.5; l.level = v ("lv" + n) / 100 * (s.sound ? s.trim : 1); l.tune = v ("tn" + n); l.from = v ("fr" + n); l.low = v ("lo" + n); l.high = v ("hi" + n); l.sample = s.sound; }
    m.tokPitch = v ("tkp"); m.tokDecay = v ("tkd"); m.tokSnap = v ("tks"); m.clickFreq = v ("ckf"); m.clickDecay = v ("ckd"); m.texDecay = v ("txd"); m.texLow = v ("txl"); m.start = v ("tst"); m.length = v ("len"); m.drop = v ("bend"); m.bpm = bpm;
    for (int i = 0; i < 5; ++i) { m.volume[(size_t) i] = v ("cv" + String (i + 1)) / 100; m.pitch[(size_t) i] = v ("cp" + String (i + 1)); }
    m.gateOn = v ("oG") > 0.5; m.gateDepth = v ("gt") / 100; m.gateRate = v ("gr"); m.gateWidth = v ("gw") / 100; m.gateStep = v ("gp");
    for (size_t i = 0; i < 3; ++i) { const String n ((int) i + 1); m.distOn[i] = v ("o" + n) > 0.5; m.distType[i] = (int) v ("y" + n); m.drive[i] = v ("d" + n); m.freq[i] = v ("f" + n); m.boost[i] = v ("q" + n); }
    m.distMix = v ("dm") / 100; m.distTone = v ("br") / 100; m.ott = v ("ott") / 100; m.width = v ("wd") / 100; m.bus.clip = v ("cl"); m.bus.eqOn = v ("oE") > 0.5;
    for (size_t i = 0; i < 4; ++i) { const String n ((int) i + 1); m.bus.eqFreq[i] = v ("ef" + n); m.bus.eqGain[i] = v ("eg" + n); } m.bus.eqQ[1] = v ("eq2"); m.bus.eqQ[2] = v ("eq3"); return m;
}

// ---- rendering: 12 notes in the background, the last played one first
void TokkProcessor::touch() { auto m = model(); { const ScopedLock l (jobLock); job = std::move (m); } ++jobVersion; notify(); }
void TokkProcessor::timerCallback()
{
    std::vector<float> now; now.reserve (160); for (auto* p : getParameters()) now.push_back (p->getValue()); now.push_back ((float) bpm); if (now != seen || seenSlots != slotVersion) { seen = std::move (now); seenSlots = slotVersion; touch(); }
    if (fresh && ++ticks > 40 && ! library->scanning()) { fresh = false; if (haveParts()) { generate(); wantPreview = false; } }   // a new instance opens with a kick made of the user's samples
    const ScopedLock l (retainLock); std::erase_if (retained, [] (const auto& k) { return k.use_count() == 1; });
}
void TokkProcessor::run()
{
    int done = -1;
    while (! threadShouldExit())
    {
        const int v = jobVersion; if (v == done) { wait (500); continue; } tokk::Model m; { const ScopedLock l (jobLock); m = job; }
        const int first = lastNote % 12; bool stale = false;
        for (int i = 0; i < 12 && ! stale; ++i)
        {
            const int pc = (first + i) % 12; std::shared_ptr<const tokk::Rendered> k = std::make_shared<tokk::Rendered> (tokk::render (m, renderNote (pc + 24)));
            { const ScopedLock l (retainLock); retained.push_back (k); } { const SpinLock::ScopedLockType l (cacheLock); std::swap (cache[(size_t) pc], k); } if (i == 0) { ++soundVersion; if (v == jobVersion && wantPreview.exchange (false)) previewNote = lastNote.load(); } stale = threadShouldExit() || (jobVersion != v && i >= 0);
        }
        if (! stale) done = v;
    }
}

// ---- audio
void TokkProcessor::prepareToPlay (double sr, int) { sampleRate = sr; for (auto& v : voices) v.k.reset(); }
void TokkProcessor::noteOn (int note, float velocity, std::shared_ptr<const tokk::Rendered> k)
{
    lastNote = note; if (k == nullptr) return; Voice* free = nullptr;
    for (auto& v : voices) { if (v.k) v.step = 1 / (0.004 * sampleRate); else if (! free) free = &v; } if (! free) free = &voices[0];   // mono: a new kick cuts the last one
    free->k = std::move (k); free->pos = 0; free->fade = 1; free->step = 0; free->gain = jmin (1.0, velocity * 127.0 / 100.0);       // FL's default velocity (100) is full level
}
void TokkProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals; buffer.clear(); if (auto* head = getPlayHead()) if (auto pos = head->getPosition()) if (auto b = pos->getBpm()) if (*b > 20) bpm = *b;
    const int n = buffer.getNumSamples(); auto* l = buffer.getWritePointer (0); auto* r = buffer.getWritePointer (1); const double inc = tokk::kSampleRate / sampleRate;
    auto sound = [&] (int note) -> std::shared_ptr<const tokk::Rendered>
    {
        const auto pc = (size_t) (note % 12);
        if (isNonRealtime())   // exporting: always the exact settings of this moment, even if automated
        {
            std::vector<float> now; for (auto* p : getParameters()) now.push_back (p->getValue()); now.push_back ((float) bpm); if (now != offline || offlineSlots != slotVersion) { offline = now; offlineSlots = slotVersion; offlineDone.fill (false); }
            if (! offlineDone[pc]) { std::shared_ptr<const tokk::Rendered> k = std::make_shared<tokk::Rendered> (tokk::render (model(), renderNote (note))); { const ScopedLock g (retainLock); retained.push_back (k); } const SpinLock::ScopedLockType g (cacheLock); std::swap (cache[pc], k); offlineDone[pc] = true; }
        }
        const SpinLock::ScopedTryLockType g (cacheLock); return g.isLocked() ? cache[pc] : nullptr;
    };
    int at = 0; double shown = -1;
    auto renderTo = [&] (int end)
    {
        for (auto& v : voices) if (v.k)
        {
            const auto& a = v.k->l; const auto& b = v.k->r; const auto size = (long long) a.size(); auto cubic = [size] (const std::vector<float>& d, long long i, double t) { auto s = [&] (long long k) { return k >= 0 && k < size ? (double) d[(size_t) k] : 0.0; }; const double y0 = s (i - 1), y1 = s (i), y2 = s (i + 1), y3 = s (i + 2); return y1 + 0.5 * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0))); };
            for (int i = at; i < end; ++i) { const auto q = (long long) v.pos; if (q >= size || v.fade <= 0) { v.k.reset(); break; } const double t = v.pos - (double) q, g = v.gain * v.fade; l[i] += (float) (cubic (a, q, t) * g); r[i] += (float) (cubic (b, q, t) * g); v.pos += inc; v.fade -= v.step; }
        }
        at = jmax (at, end);
    };
    if (const int note = previewNote.exchange (-1); note >= 0) noteOn (note, 0.8f, sound (note));
    for (const auto m : midi) { const auto msg = m.getMessage(); const int when = jlimit (0, n, m.samplePosition); if (msg.isNoteOn()) { renderTo (when); noteOn (msg.getNoteNumber(), msg.getFloatVelocity(), sound (msg.getNoteNumber())); } else if (msg.isAllSoundOff()) { renderTo (when); for (auto& v : voices) v.step = 1 / (0.004 * sampleRate); } }
    renderTo (n); buffer.applyGain (Decibels::decibelsToGain (value ("vol"))); midi.clear(); level = jmax (level.load(), buffer.getMagnitude (0, n));
    for (auto& v : voices) if (v.k && v.step <= 0) shown = v.pos / tokk::kSampleRate * 1000; playMs = shown;
}

// ---- building kicks
void TokkProcessor::setParam (const String& id, float v) { if (auto* p = state.getParameter (id)) { const float x = p->convertTo0to1 (v); if (std::abs (p->getValue() - x) < 1e-6f) return; p->beginChangeGesture(); p->setValueNotifyingHost (x); p->endChangeGesture(); } }
void TokkProcessor::defaultsFor (int i) { const String n (i); setParam ("lv" + n, 100); setParam ("tn" + n, 0); setParam ("fr" + n, 0); setParam ("lo" + n, 20); setParam ("hi" + n, 20000); }
static double rmsDb (const tokk::Kick& k, double fromMs, double ms) { const auto a = (size_t) (fromMs * 44.1), b = std::min (k.mono.size(), (size_t) ((fromMs + ms) * 44.1)); double s = 0; for (size_t i = a; i < b; ++i) s += k.mono[i] * k.mono[i]; return b > a ? 10 * std::log10 (s / (double) (b - a) + 1e-9) : -60; }

void TokkProcessor::place_ (int layer, std::shared_ptr<const tokk::Kick> k, const File& f, bool whole)
{
    auto& s = slots[(size_t) layer]; defaultsFor (layer); s.file = f; s.name = f.getFileNameWithoutExtension(); double from = 0;
    if (layer == tokk::Tail) { from = whole ? k->start : 0; }
    // balance measured on professional kicks: punch about -6.5 dB RMS, tail about -5.5 dB
    const double target[] { -6.5, -16, -21, -5.5, -24 }, window[] { 40, 60, 12, 200, 200 }; const double now = rmsDb (*k, from + (layer == tokk::Tail ? 15 : 0), window[layer]); s.trim = std::pow (10.0, tokk::clampd (target[layer] - now, -30, 9) / 20);
    if (layer == tokk::Tail) setParam ("fr3", (float) from);
    if (layer == tokk::Punch)   // the tail starts where this punch ends
    {
        double end = k->start; if (! whole) { double top = 0; for (double e : k->env) top = std::max (top, e); size_t i = std::min ((size_t) 14, k->env.size()); while (i > 1 && k->env[i - 1] < top * 0.13) --i; end = (double) i * 10; } setParam ("tst", (float) tokk::clampd (end, 60, 118));
    }
    s.sound = std::move (k); setParam ("on" + String (layer), 1); ++slotVersion;
}
bool TokkProcessor::loadLayer (int layer, const File& f, bool play)
{
    auto k = Library::load (f); if (! k) return false; const int kind = Library::classify (f, f.getParentDirectory().getParentDirectory()).kind; const bool whole = (kind & Library::Kick) || (kind == 0 && k->l.size() > 11000);
    place_ (layer, k, f, whole); if (play) previewWhenReady(); return true;
}
bool TokkProcessor::loadWhole (const File& f)
{
    auto k = Library::load (f); if (! k) return false; for (int i : { 1, 2, 4 }) setParam ("on" + String (i), 0); place_ (tokk::Tail, k, f, true); place_ (tokk::Punch, k, f, true);
    slots[tokk::Tail].trim = slots[tokk::Punch].trim = 1; setParam ("tst", (float) k->start); setParam ("fdr", 0.6f); for (auto* id : { "ott", "cl", "dm", "gt" }) setParam (id, 0); setParam ("len", (float) jmin (60000.0 / bpm - 8, k->tailEnd (k->start * 44.1) / 44.1)); title = f.getFileNameWithoutExtension(); ++slotVersion; remember(); previewWhenReady(); return true;
}
void TokkProcessor::useSynth (int layer) { slots[(size_t) layer] = {}; defaultsFor (layer); setParam ("on" + String (layer), 1); ++slotVersion; previewWhenReady(); }

bool TokkProcessor::haveParts() const { int p = 0, t = 0; for (const auto& i : library->items()) { p += (i.kind & Library::kindForLayer (0)) != 0; t += (i.kind & Library::kindForLayer (3)) != 0; if (p > 3 && t > 3) return true; } return false; }
bool TokkProcessor::pick (int layer, int)
{
    const int want = Library::kindForLayer (layer), st = style(); std::vector<Library::Item> all, match; for (auto& i : library->items()) if (i.kind & want) { all.push_back (i); if (st == Library::Any || i.style == st) match.push_back (i); }
    auto& from = match.size() > 2 ? match : all; for (int tries = 0; tries < 6 && ! from.empty(); ++tries) { const auto& i = from[(size_t) rng.nextInt ((int) from.size())]; if (auto k = Library::load (i.file)) { if (layer == tokk::Tail && (k->hz <= 0 || (i.file == slots[tokk::Punch].file && from.size() > 3))) continue; place_ (layer, k, i.file, (i.kind & Library::Kick) != 0); return true; } } return false;
}
void TokkProcessor::seed (int st, int index, bool vary)
{
    const float (*set)[29] = tokk::kSeeds_Euphoric; int n = (int) std::size (tokk::kSeeds_Euphoric); if (st == Library::Raw) { set = tokk::kSeeds_raw; n = (int) std::size (tokk::kSeeds_raw); } if (st == Library::Anticlimax) { set = tokk::kSeeds_anti; n = (int) std::size (tokk::kSeeds_anti); } if (st == Library::Gated) { set = tokk::kSeeds_gated; n = (int) std::size (tokk::kSeeds_gated); }
    const int a = index >= 0 ? index % n : rng.nextInt (n), b = rng.nextInt (n); const float mix = vary ? rng.nextFloat() * 0.6f : 0;
    for (int i = 0; i < 29; ++i)
    {
        const int layer = tokk::kSynth[i].layer >= 0 ? tokk::kSynth[i].layer : i == 13 ? (int) tokk::Punch : i == 26 ? (int) tokk::Tail : -1; if (vary && layer >= 0 && (locked (layer) || slots[(size_t) layer].sound)) continue; if (i == 24 && slots[tokk::Punch].sound) continue;
        double u = set[a][i] * (1 - mix) + set[b][i] * mix; if (vary) u += (rng.nextFloat() + rng.nextFloat() - 1) * 0.12; setParam (tokk::kSynth[i].id, (float) tokk::synthValue (i, tokk::clampd (u, 0, 1)));
    }
}
static String inventName (Random& r) { const char* a[] { "Neon", "Iron", "Velvet", "Static", "Solar", "Hollow", "Crystal", "Midnight", "Savage", "Golden", "Phantom", "Cobalt", "Rapid", "Royal", "Toxic", "Silent" }; const char* b[] { "Anthem", "Hammer", "Skyline", "Pulse", "Horizon", "Engine", "Riot", "Mirage", "Titan", "Signal", "Fortress", "Comet", "Vault", "Storm", "Legacy", "Drop" }; return String (a[r.nextInt (16)]) + " " + b[r.nextInt (16)]; }
void TokkProcessor::generate()
{
    remember(); const bool parts = ! synthOnly() && haveParts(); const int st = style();
    for (int i : { 0, 3 }) if (! locked (i)) { if (! parts || ! pick (i)) { slots[(size_t) i] = {}; defaultsFor (i); setParam ("on" + String (i), 1); ++slotVersion; } }
    seed (st, -1, true); if (slots[tokk::Tail].sound) setParam ("fdr", 0.6f + rng.nextFloat() * 0.25f);
    const float chance[] { 1, 0.15f, 0.4f, 1, 0.2f }; for (int i : { 1, 2, 4 }) if (! locked (i)) { const bool on = rng.nextFloat() < chance[i]; if (on && (! parts || ! pick (i))) { slots[(size_t) i] = {}; defaultsFor (i); ++slotVersion; } setParam ("on" + String (i), on); setParam ("lv" + String (i), 35 + 40 * rng.nextFloat()); }
    if (! locked (tokk::Tail)) { for (int i = 1; i <= 5; ++i) { setParam ("cv" + String (i), 100); setParam ("cp" + String (i), 0); } setParam ("dm", 0); const bool gate = st == Library::Gated && (! slots[tokk::Tail].sound || rng.nextFloat() < 0.35f); setParam ("gt", gate ? 100 : 0); if (gate) { setParam ("gr", rng.nextBool() ? 4 : 3); setParam ("gw", 50 + 25 * rng.nextFloat()); } }
    setParam ("ott", slots[tokk::Tail].sound ? 0 : 30 * rng.nextFloat()); title = inventName (rng); remember(); previewWhenReady();
}
void TokkProcessor::regenerate (int layer)
{
    remember(); if (synthOnly() || ! pick (layer)) { slots[(size_t) layer] = {}; ++slotVersion; std::array<bool, 5> was; for (int i = 0; i < 5; ++i) { was[(size_t) i] = locked (i); setLocked (i, i != layer); } seed (style(), -1, true); for (int i = 0; i < 5; ++i) setLocked (i, was[(size_t) i]); setParam ("on" + String (layer), 1); } remember(); previewWhenReady();
}
void TokkProcessor::step (int layer, int dir)
{
    std::vector<File> f; const int want = Library::kindForLayer (layer), st = style(); for (auto& i : library->items()) if ((i.kind & want) && (st == Library::Any || i.style == st || layer == 1 || layer == 2 || layer == 4)) f.push_back (i.file); if (f.empty()) return;
    int at = -1; for (size_t i = 0; i < f.size(); ++i) if (f[i] == slots[(size_t) layer].file) at = (int) i; const int n = (int) f.size(); at = at < 0 ? (dir > 0 ? 0 : n - 1) : (at + dir + n) % n; loadLayer (layer, f[(size_t) at]);
}
void TokkProcessor::startSynthPreset (int st, int index) { remember(); for (int i = 0; i < 5; ++i) { slots[(size_t) i] = {}; defaultsFor (i); setParam ("on" + String (i), i == 0 || i == 3); } seed (st, index, false); for (auto* id : { "ott", "cl", "dm", "gt", "bend" }) setParam (id, 0); setParam ("len", 392); ++slotVersion; title = String (kStyleNames[st]) + " synth " + String (index + 1); remember(); previewWhenReady(); }

void TokkProcessor::remember()
{
    if (place >= 0) fresh = false;
    Snapshot s; for (auto* p : getParameters()) s.values.push_back (p->getValue()); s.slots = slots; s.title = title; if (place >= 0 && past[(size_t) place].values == s.values && past[(size_t) place].title == s.title) return;
    past.resize ((size_t) (place + 1)); past.push_back (std::move (s)); if (past.size() > 60) past.erase (past.begin()); place = (int) past.size() - 1;
}
void TokkProcessor::restore (const Snapshot& s) { const float vol = state.getParameter ("vol")->getValue(); int i = 0; for (auto* p : getParameters()) if (i < (int) s.values.size()) { const float v = s.values[(size_t) i++]; if (std::abs (v - p->getValue()) > 1e-6f) p->setValueNotifyingHost (v); } state.getParameter ("vol")->setValueNotifyingHost (vol); slots = s.slots; title = s.title; ++slotVersion; previewWhenReady(); }
void TokkProcessor::history (int d) { if (d < 0) { const int before = place; remember(); if (place != before) --place; } if (! canGo (d)) return; place += d; restore (past[(size_t) place]); }

bool TokkProcessor::exportWav (const File& f, int note) const
{
    const auto k = rendered (note); if (! k) return false; f.deleteFile(); std::unique_ptr<OutputStream> out = f.createOutputStream(); if (! out) return false; WavAudioFormat wav;
    auto w = wav.createWriterFor (out, AudioFormatWriterOptions().withSampleRate (tokk::kSampleRate).withNumChannels (2).withBitsPerSample (24)); if (! w) return false; const float* d[] { k->l.data(), k->r.data() }; return w->writeFromFloatArrays (d, 2, (int) k->l.size());
}

// The DAW keeps pointing at the file it is given, so it goes in Documents and not in a temporary folder.
File TokkProcessor::wavForDrag() const
{
    const int note = lastNote; const auto name = File::createLegalFileName (title + " " + MidiMessage::getMidiNoteName (note, true, true, 5)); const auto temp = dragFolder().getChildFile ("." + name + ".tmp"); if (dragFolder().createDirectory().failed() || ! exportWav (temp, note)) return {};
    for (int i = 1; i < 1000; ++i) { const auto f = dragFolder().getChildFile (name + (i > 1 ? " " + String (i) : String()) + ".wav"); if (f.existsAsFile()) { if (! f.hasIdenticalContentTo (temp)) continue; temp.deleteFile(); return f; } return temp.moveFileTo (f) ? f : File(); } return {};
}

// The sounds in use travel inside the project, so it still plays if a file is moved.
void TokkProcessor::getStateInformation (MemoryBlock& dest)
{
    MemoryOutputStream out (dest, false); out.writeInt (0x544b4b32); if (auto xml = state.copyState().createXml()) out.writeString (xml->toString()); else out.writeString ({}); out.writeString (title);
    GZIPCompressorOutputStream zip (out, 5); for (auto& s : slots) { zip.writeInt (s.sound ? (int) s.sound->l.size() : 0); if (! s.sound) continue; zip.writeString (s.name); zip.writeString (s.file.getFullPathName()); zip.writeDouble (s.trim); zip.writeDouble (s.sound->hz); zip.write (s.sound->l.data(), s.sound->l.size() * 4); zip.write (s.sound->r.data(), s.sound->r.size() * 4); }
}
void TokkProcessor::setStateInformation (const void* data, int size)
{
    MemoryInputStream in (data, (size_t) jmax (0, size), false); fresh = false; if (size < 8 || in.readInt() != 0x544b4b32) return; if (auto xml = parseXML (in.readString())) if (xml->hasTagName (state.state.getType())) state.replaceState (ValueTree::fromXml (*xml)); title = in.readString();
    GZIPDecompressorInputStream zip (in); for (auto& s : slots) { s = {}; const int n = zip.readInt(); if (n <= 0) continue; if (n > 44100 * 10) break; s.name = zip.readString(); s.file = File::isAbsolutePath (s.name) ? File() : File(); const auto path = zip.readString(); if (File::isAbsolutePath (path)) s.file = File (path); s.trim = zip.readDouble(); const double hz = zip.readDouble(); auto k = std::make_shared<tokk::Kick>(); k->l.resize ((size_t) n); k->r.resize ((size_t) n); if (zip.read (k->l.data(), n * 4) != n * 4 || zip.read (k->r.data(), n * 4) != n * 4) break; k->analyse(); k->hz = hz; s.sound = k; }
    past.clear(); place = -1; remember(); ++slotVersion; touch();
}
AudioProcessorEditor* TokkProcessor::createEditor() { return new TokkEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TokkProcessor(); }
