// Loads the plugin code, plays a kick, checks tuning, state and stability, and saves pictures of the window.
#include "Editor.h"
#include <iostream>
using namespace juce;
static void shot (TokkProcessor& p, const File& f, int w = TokkEditor::W)
{
    std::unique_ptr<AudioProcessorEditor> e (p.createEditor()); e->setSize (w, w * TokkEditor::H / TokkEditor::W); e->setVisible (true); e->addToDesktop (0); MessageManager::getInstance()->runDispatchLoopUntil (900);
    f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (e->createComponentSnapshot (e->getLocalBounds()), o);
}
static AudioBuffer<float> play (AudioProcessor& p, int note, double sr, int block, int vel = 100)
{
    p.setPlayConfigDetails (0, 2, sr, block); p.prepareToPlay (sr, block); const int total = (int) (sr * 0.5) / block * block; AudioBuffer<float> all (2, total), b (2, block);
    for (int at = 0; at < total; at += block) { MidiBuffer m; if (at == 0) m.addEvent (MidiMessage::noteOn (1, note, (uint8) vel), 0); p.processBlock (b, m); for (int c = 0; c < 2; ++c) all.copyFrom (c, at, b, c, 0, block); } return all;
}
static double cents (const AudioBuffer<float>& b, double sr, int note)
{
    std::vector<float> v; for (int i = 0; i < (int) (b.getNumSamples() / sr * 44100) - 1; ++i) { const double q = i * sr / 44100; const int k = (int) q; const auto* d = b.getReadPointer (0); v.push_back (d[k] + (d[jmin (k + 1, b.getNumSamples() - 1)] - d[k]) * (float) (q - k)); } v.resize (16800);
    const double hz = tokk::detectPitch (v); if (hz <= 0) return 9999; const double c = 1200 * std::log2 (hz / tokk::midiHz (note)); return c - 1200 * std::round (c / 1200);
}
int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const File kick (argv[1]), dir (argv[2]); int bad = 0; auto check = [&] (const String& n, bool ok) { std::cout << (ok ? "ok    " : "FAIL  ") << n << std::endl; bad += ! ok; };
    TokkProcessor p; shot (p, dir.getChildFile ("empty.png")); check ("silent without a kick", play (p, 40, 44100, 256).getMagnitude (0, 1000) == 0.0f); check ("rejects a bad file", ! p.loadKick (dir.getChildFile ("empty.png"))); check ("loads kick", p.loadKick (kick)); std::cout << "      " << p.getKick()->hz << " Hz, tail " << p.getKick()->start << " ms" << std::endl;
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int n : { 41, 45, 48, 51 }) { const auto c = cents (play (p, n, sr, 256), sr, n); check ("tuning at " + String (sr) + " note " + String (n) + ": " + String (c, 1) + " cents", std::abs (c) < 12); }
    const auto big = play (p, 45, 44100, 512), small = play (p, 45, 44100, 37); float diff = 0; for (int i = 0; i < 20000; ++i) diff = jmax (diff, std::abs (big.getSample (0, i) - small.getSample (0, i))); check ("same sound at any block size, diff " + String (diff, 7), diff < 1e-4f);
    check ("velocity makes it softer", play (p, 45, 44100, 256, 50).getMagnitude (0, 20000) < big.getMagnitude (0, 20000) * 0.7f);
    MemoryBlock s; p.setParam ("d1", 71); p.setParam ("y2", 4); p.getStateInformation (s); TokkProcessor q; q.setStateInformation (s.getData(), (int) s.getSize()); check ("project recall: settings", std::abs (q.readParams().drive[0] - 71) < 0.5 && q.readParams().distType[1] == 4); check ("project recall: kick, " + String ((int) s.getSize() / 1024) + " KB", q.getKick() && q.getKick()->l == p.getKick()->l && q.getKickName() == p.getKickName()); q.setStateInformation ("junk", 4);
    Random r (5); bool finite = true; float peak = 0; const auto t0 = Time::getMillisecondCounterHiRes(); int blocks = 0; q.setPlayConfigDetails (0, 2, 44100, 128); q.prepareToPlay (44100, 128); AudioBuffer<float> b (2, 128); double worst = 0;
    for (int i = 0; i < 12000; ++i) { MidiBuffer m; if (r.nextInt (12) == 0) m.addEvent (MidiMessage::noteOn (1, r.nextInt (128), (uint8) (1 + r.nextInt (127))), r.nextInt (128)); if (i % 3 == 0) { auto* x = q.getParameters()[r.nextInt (q.getParameters().size())]; x->setValueNotifyingHost (r.nextFloat()); } const auto a = Time::getMillisecondCounterHiRes(); q.processBlock (b, m); worst = jmax (worst, Time::getMillisecondCounterHiRes() - a); ++blocks; for (int c = 0; c < 2; ++c) for (int k = 0; k < 128; ++k) { const float v = b.getSample (c, k); finite = finite && std::isfinite (v); peak = jmax (peak, std::abs (v)); } }
    const double cpu = (Time::getMillisecondCounterHiRes() - t0) / (blocks * 128 / 44.1) * 100; check ("random automation stays finite, peak " + String (peak, 1) + ", cpu " + String (cpu, 1) + " %, worst block " + String (worst, 2) + " ms of 2.9", finite && peak < 60);
    p.resetSound(); p.setParam ("gt", 100); p.setParam ("dm", 45); p.setParam ("len", 780); p.setParam ("eg2", -6); shot (p, dir.getChildFile ("full.png")); shot (p, dir.getChildFile ("small.png"), 700);
    if (argc > 3)   // the built plugin, loaded the way a DAW does
    {
        AudioPluginFormatManager fm; fm.addFormat (std::make_unique<VST3PluginFormat>()); OwnedArray<PluginDescription> found; for (auto* f : fm.getFormats()) f->findAllTypesForFile (found, argv[3]); check ("host finds the VST3", found.size() == 1);
        if (found.size()) { String err; auto v = fm.createPluginInstance (*found[0], 44100, 256, err); check ("host opens it as instrument " + err, v && found[0]->isInstrument); if (v) { MemoryBlock ms; std::cout << "      " << v->getName() << ", " << v->getParameters().size() << " parameters" << std::endl; v->getStateInformation (ms); v->setStateInformation (ms.getData(), (int) ms.getSize()); check ("host runs it", std::isfinite (play (*v, 45, 44100, 256).getMagnitude (0, 1000))); std::unique_ptr<AudioProcessorEditor> ed (v->createEditorIfNeeded()); check ("host opens the window", ed && ed->getWidth() > 600); } }
    }
    std::cout << (bad ? "FAILED " + String (bad) : String ("ALL OK")) << std::endl; return bad;
}
