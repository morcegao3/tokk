#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <regex>
#include "Synth.h"

// Finds kick parts in the user's own sample folders. Files are only read, never copied or changed.
class Library final : private juce::Thread
{
public:
    enum Kind { Kick = 1, Punch = 2, Tok = 4, Click = 8, Tail = 16, Texture = 32 };
    enum Style { Any, Euphoric, Raw, Anticlimax, Gated };
    struct Item { juce::File file; int kind = 0, style = Any; };

    Library() : Thread ("Tokk library")
    {
        juce::PropertiesFile::Options o; o.applicationName = "Tokk"; o.folderName = "Tokk"; o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support"; prefs = std::make_unique<juce::PropertiesFile> (o);
        juce::File f (prefs->getValue ("folder")); if (! f.isDirectory()) f = findPacks(); if (f.isDirectory()) scan (f);
    }
    ~Library() override { stopThread (4000); }

    void setFolder (const juce::File& f) { prefs->setValue ("folder", f.getFullPathName()); prefs->saveIfNeeded(); scan (f); }
    double getWindowScale() const { return juce::jlimit (0.7, 2.0, prefs->getDoubleValue ("windowScale", 1.2)); } void setWindowScale (double s) { if (s >= 0.7) prefs->setValue ("windowScale", s); }
    juce::File getFolder() const { return folder; }
    bool scanning() const { return isThreadRunning(); }
    std::atomic<int> version { 0 };
    std::vector<Item> items() const { const juce::ScopedLock l (lock); return list; }

    // drops the pack's own prefix ("OPS_MHK1_...") and underscores, so names fit on screen
    static juce::String niceName (const juce::String& n)
    {
        auto t = juce::StringArray::fromTokens (n.replaceCharacter ('_', ' '), " ", ""); auto code = [] (const juce::String& w) { return w == "OPS" || w == "-" || (w.length() <= 6 && w.containsAnyOf ("0123456789") && w.containsAnyOf ("ABCDEFGHIJKLMNOPQRSTUVWXYZ") && w == w.toUpperCase() && ! w.containsChar ('#')) || (w.length() == 4 && w.startsWith ("20") && w.containsOnly ("0123456789")); };
        while (t.size() > 2 && code (t[0])) t.remove (0); return t.joinIntoString (" ");
    }
    static int kindForLayer (int layer) { const int k[] { Punch | Kick, Tok, Click, Tail | Kick, Texture }; return k[layer]; }

    static Item classify (const juce::File& f, const juce::File& root)
    {
        const auto name = f.getFileNameWithoutExtension().toLowerCase(), path = f.getParentDirectory().getRelativePathFrom (root).toLowerCase(), all = path + " " + name; auto has = [] (const juce::String& s, std::initializer_list<const char*> w) { for (auto* x : w) if (s.contains (x)) return true; return false; };
        Item i; i.file = f;
        if (has (all, { "loop", "melod", "vocal", "fill", "break", "buildup", "build up", "template", "midi", "kickroll", "reverse cymbal", "screech", "lead", "bassline", "atmos", "riser" })) return i;
        if (has (name, { "crunch_begin", "crunch begin", "crunch_end", "crunch end", "noise", "resonator", "texture" })) i.kind = Texture;
        else if (has (name, { "click", "transient", "punch_character", "punch character" })) i.kind = Click;
        else if (has (name, { "_tail", " tail", "crunch" })) i.kind = Tail;
        else if (has (name, { "punch", "_tok", " tok" })) i.kind = Punch;
        else if (has (name, { "percussion", "snare", "clap" })) i.kind = Tok;
        else if (has (name, { "kick", "pixelrave" }) || has (path, { "kicks" })) i.kind = Kick;
        i.style = has (all, { "anticlimax" }) ? Anticlimax : has (all, { "gated" }) ? Gated : has (all, { "raw", "zaag" }) ? Raw : has (all, { "euphoric", "climax", "midintro", "mid intro", "reverse", "hardstyle" }) ? Euphoric : Any;
        return i;
    }

    // decodes, trims silence, normalises and analyses; null if unreadable
    static std::shared_ptr<const tokk::Kick> load (const juce::File& file)
    {
        using namespace juce; AudioFormatManager formats; formats.registerBasicFormats(); std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples < 64 || reader->sampleRate <= 0) return {};
        const int len = (int) std::min ((int64) reader->lengthInSamples, (int64) (reader->sampleRate * 6)); AudioBuffer<float> in (2, len + 512); in.clear(); if (! reader->read (&in, 0, len, 0, true, true)) return {}; if (reader->numChannels == 1) in.copyFrom (1, 0, in, 0, 0, len);
        const double ratio = reader->sampleRate / tokk::kSampleRate; const int out = (int) (len / ratio); auto k = std::make_shared<tokk::Kick>(); std::vector<float>* dest[2] { &k->l, &k->r };
        for (int c = 0; c < 2; ++c)
        {
            dest[c]->resize ((size_t) out); if (std::abs (ratio - 1) < 1e-9) { std::copy_n (in.getReadPointer (c), out, dest[c]->begin()); continue; }
            WindowedSincInterpolator s; const auto delay = (int) (s.getBaseLatency() / ratio); std::vector<float> tmp ((size_t) (out + delay)); s.process (ratio, in.getReadPointer (c), tmp.data(), out + delay, len + 512, 0); std::copy_n (tmp.begin() + delay, out, dest[c]->begin());
        }
        float peak = 0; for (auto* d : dest) for (float v : *d) peak = jmax (peak, std::abs (v)); if (peak < 1e-5f) return {};
        size_t a = 0; while (a < k->l.size() && jmax (std::abs (k->l[a]), std::abs (k->r[a])) < peak * 0.01f) ++a; a = a > 20 ? a - 20 : 0; const size_t keep = std::min (k->l.size() - a, (size_t) (tokk::kSampleRate * 4));
        for (auto* d : dest) { *d = std::vector<float> (d->begin() + (std::ptrdiff_t) a, d->begin() + (std::ptrdiff_t) (a + keep)); for (float& v : *d) v /= peak; }
        k->analyse(); if (const double named = keyFromName (file.getFileNameWithoutExtension()); named > 0) k->hz = named; return k;
    }
    // "..._F#_150" or "... - G": packs name the key, which is more reliable than measuring a very dirty tail
    static double keyFromName (const juce::String& name)
    {
        static const std::regex re ("(?:^|[_ -])([A-G])(#?)(?=$|[_ .-])"); const std::string s = name.toStdString(); std::smatch m; int semis = -1; const int base[] { 9, 11, 0, 2, 4, 5, 7 };
        for (auto it = std::sregex_iterator (s.begin(), s.end(), re); it != std::sregex_iterator(); ++it) semis = base[(*it)[1].str()[0] - 'A'] + ((*it)[2].length() ? 1 : 0);
        if (semis < 0) return 0; int note = 24 + semis; if (note < 28) note += 12; return tokk::midiHz (note);
    }

private:
    static juce::File findPacks()
    {
        const juce::File base (juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Image-Line")); juce::File best;
        for (const auto& d : base.findChildFiles (juce::File::findDirectories, false, "FL Studio*")) if (const auto p = d.getChildFile ("Data/Patches/Packs"); p.isDirectory()) best = p; return best;
    }
    void scan (const juce::File& f) { stopThread (4000); folder = f; { const juce::ScopedLock l (lock); list.clear(); } ++version; startThread(); }
    void run() override
    {
        std::vector<Item> found;
        for (const auto& e : juce::RangedDirectoryIterator (folder, true, "*.wav;*.aif;*.aiff;*.flac", juce::File::findFiles)) { if (threadShouldExit()) return; if (auto i = classify (e.getFile(), folder); i.kind != 0) found.push_back (i); if (found.size() >= 40000) break; }
        std::sort (found.begin(), found.end(), [] (const Item& a, const Item& b) { return a.file.getFileName().compareNatural (b.file.getFileName()) < 0; }); { const juce::ScopedLock l (lock); list = std::move (found); } ++version;
    }
    std::unique_ptr<juce::PropertiesFile> prefs; juce::File folder; std::vector<Item> list; juce::CriticalSection lock;
};
