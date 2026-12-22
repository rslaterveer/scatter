// Every pattern must change per bar, yet play back identically: across cycle passes, block sizes and start points.
#include "../Source/Engine.h"
#include <cstdio>
#include <random>
static constexpr int bar = 88200;   // 120 BPM at 44.1 kHz
static std::vector<float> play (int from, int bars, int cycle, int block, int variation, double amount, int pattern)
{
    std::mt19937 g (3); std::vector<float> in (bar), out; for (auto& x : in) x = (float) (g() % 2000) / 2000.0f - 0.5f;
    scatter::Engine e; e.prepare (44100); e.setTempo (120); e.set (pattern, amount, variation);
    for (int p = 0; p < bars * bar;)
    {
        int n = std::min (block, bars * bar - p); if (cycle) n = std::min (n, cycle * bar - p % (cycle * bar));
        std::vector<float> b ((size_t) n); for (int i = 0; i < n; ++i) b[(size_t) i] = in[(size_t) ((p + i) % bar)];
        e.process (b.data(), nullptr, n, (double) from * bar + (cycle ? p % (cycle * bar) : p)); out.insert (out.end(), b.begin(), b.end()); p += n;
    }
    return out;
}
static bool same (const std::vector<float>& a, int ba, const std::vector<float>& b, int bb, int n, int allowedRun = 0)
{
    // allowedRun: slices start 5 ms ahead of the grid, and before a cold start that sliver doesn't exist. Bar 1 only.
    for (int i = 0, run = 0; i < n * bar - 240; ++i)
    {
        run = std::abs (a[(size_t) (ba * bar + i)] - b[(size_t) (bb * bar + i)]) > 1e-6f ? run + 1 : 0;
        if (run > (i < bar ? allowedRun : 0)) return false;
    }
    return true;
}
int main()
{
    int bad = 0; auto ok = [&] (bool c, const char* t) { std::printf ("%s %s\n", c ? "ok   " : "FAIL ", t); bad += ! c; };
    bool blocks = true, passes = true, starts = true, bounce = true; int changed = 0, total = 0;
    for (int q = 0; q < scatter::numPatterns; ++q) for (int v = 1; v <= 10; ++v) for (double a : { 0.5, 0.8, 1.0 })
    {
        auto s = play (0, 12, 0, 512, v, a, q), t = play (0, 12, 0, 333, v, a, q), c = play (0, 12, 4, 512, v, a, q), m = play (5, 6, 0, 512, v, a, q);
        blocks &= same (s, 0, t, 0, 12); passes &= same (c, 4, c, 8, 4); bounce &= same (c, 0, s, 0, 4) && same (c, 8, s, 0, 4, 450); starts &= same (m, 0, s, 5, 6, 450);
        for (int b = 2; b < 12; ++b) { ++total; changed += ! same (s, b, s, b - 1, 1); }
    }
    ok (blocks, "same at any buffer size"); ok (passes, "every cycle pass identical"); ok (bounce, "cycle matches straight playback"); ok (starts, "starting halfway gives the same bars");
    std::printf ("bars that differ from the one before: %d of %d\n", changed, total);
    return bad;
}
