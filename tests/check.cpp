// Headless check of the whole plugin: a fake DAW transport, saved state, and a picture of the window.
#include "../Source/Plugin.h"
#include <iostream>
struct Head : juce::AudioPlayHead
{
    double ppq = 0, bpm = 124, bar0 = 0; bool play = true;
    juce::Optional<PositionInfo> getPosition() const override
    { PositionInfo p; p.setPpqPosition (ppq); p.setBpm (bpm); p.setIsPlaying (play); p.setPpqPositionOfLastBarStart (bar0 + std::floor ((ppq - bar0) / 4) * 4); return p; }
};
static int fails = 0;
static void ok (bool c, const char* what) { std::cout << (c ? "ok    " : "FAIL  ") << what << "\n"; if (! c) ++fails; }

// Returns per-bar "was it changed" for a run of blocks. Input is noise, so any glitch shows up.
static juce::String run (ScatterProcessor& p, Head& h, double sr, int block, int bars, int cycle, double start, int ch = 2)
{
    p.setPlayConfigDetails (ch, ch, sr, block); p.setPlayHead (&h); p.prepareToPlay (sr, block);
    juce::Random r (5); juce::AudioBuffer<float> a (ch, block), d; juce::MidiBuffer m; juce::String out;
    const double perQ = sr * 60 / h.bpm; const auto total = (juce::int64) (bars * 4 * perQ); std::vector<int> hit ((size_t) bars + 1, 0); bool bad = false;
    for (juce::int64 s = 0; s < total; s += block)
    {
        for (int c = 0; c < ch; ++c) for (int i = 0; i < block; ++i) a.setSample (c, i, r.nextFloat() - 0.5f);
        d.makeCopyOf (a); double q = (double) s / perQ; h.ppq = start + (cycle ? std::fmod (q, cycle * 4.0) : q);
        p.processBlock (a, m);
        for (int c = 0; c < ch; ++c) for (int i = 0; i < block; ++i) { const float x = a.getSample (c, i); if (! std::isfinite (x) || std::abs (x) > 1.0f) bad = true; if (x != d.getSample (c, i)) hit[(size_t) juce::jmin (bars, (int) (((double) (s + i) + 400) / (4 * perQ)))]++; }
    }
    for (int i = 0; i < bars; ++i) out << (hit[(size_t) i] > 0 ? "X" : "-"); if (bad) out << " BAD"; return out;
}
int main()
{
    juce::ScopedJuceInitialiser_GUI gui; ScatterProcessor p; Head h;
    ok (run (p, h, 48000, 512, 5, 0, 0) == "-----", "intensity 0 leaves the audio untouched");
    *p.intensity = 70.0f; *p.pattern = 5;
    for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int b : { 32, 333, 1024 }) ok (run (p, h, sr, b, 5, 0, 0) == "XXXXX", "glitches from bar 1");
    ok (run (p, h, 48000, 512, 5, 1, 0) == "XXXXX", "1-bar cycle keeps glitching");
    ok (run (p, h, 48000, 512, 5, 2, 8) == "XXXXX", "2-bar cycle keeps glitching");
    ok (run (p, h, 48000, 512, 5, 0, -8) == "XXXXX", "count-in before bar 1");
    ok (run (p, h, 48000, 512, 5, 0, 0, 1) == "XXXXX", "mono");
    h.bpm = 137.5; ok (run (p, h, 48000, 512, 5, 0, 0) == "XXXXX", "odd tempo"); h.bpm = 124;
    h.play = false; ok (run (p, h, 48000, 512, 3, 0, 0) == "---", "stopped passes through"); h.play = true;
    *p.variation = 42; juce::MemoryBlock mb; p.getStateInformation (mb); ScatterProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
    ok (q.pattern->getIndex() == 5 && q.variation->get() == 42 && std::abs (q.intensity->get() - 70.0f) < 0.2f, "settings survive save and reopen");
    *p.variation = 1; p.playingStep = 6;
    std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
    auto img = e->createComponentSnapshot (e->getLocalBounds(), true, 2.0f); juce::File f ("/tmp/scatter.png"); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    return fails;
}
