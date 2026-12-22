// Tempo-locked glitch engine. No JUCE in here, no allocation after prepare().
// Every glitch reads audio from earlier in the SAME bar (stutters grab the live hit), so there is no latency,
// it works from the first bar on, and a bounce that starts on any bar line matches playback.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace scatter
{
enum Pattern { Stutter, Reverse, Jump, Roll, Broken, Chaos, numPatterns };
enum class Kind { none, stutter, reverse, jump };

struct Segment
{
    Kind kind = Kind::none;
    int start = 0, size = 1, src = 0;    // in 1/16 steps
    double chunk = 1.0;                  // length that repeats, in steps
    double g0 = 1.0, g1 = 1.0;           // gain at the first and last repeat
};
using Plan = Segment[16];

class Random
{
public:
    explicit Random (uint32_t seed) : a (seed * 2654435761u) {}
    double next()
    {
        a += 0x6D2B79F5u;
        uint32_t t = (a ^ (a >> 15)) * (1u | a);
        t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }
    int index (int n) { return (int) std::floor (next() * n); }
private:
    uint32_t a;
};

// How long the repeating slice is, in 1/16 steps. It always fits the stutter a whole number of times.
inline double pickRate (Random& r, int size)
{
    static constexpr double t = 1.0 / 3.0;
    static constexpr double one[] { 0.5, 0.5, t, 0.25 }, two[] { 1.0, 2 * t, 2 * t, 0.5, t, 0.25 },
                            three[] { 1.5, 1.0, 0.75, 0.5 }, four[] { 2.0, 4 * t, 1.0, 2 * t, 0.5 };
    switch (size) { case 1: return one[r.index (4)]; case 2: return two[r.index (6)]; case 3: return three[r.index (4)]; default: return four[r.index (5)]; }
}

// Intensity is roughly the number of glitches. Within one bar, raising it only ever ADDS to what is there.
inline void makePlan (Plan& steps, int pattern, double intensity, int variation)
{
    for (auto& s : steps) s = {};
    if (intensity <= 0.001) return;
    Random r ((uint32_t) variation * 31u + (uint32_t) pattern + 1u);

    // Some bars come out busier than others, so a long run at one setting doesn't sound flat. 100% is always full.
    intensity = std::min (1.0, intensity * (0.7 + 0.3 * intensity + 0.6 * r.next()));

    if (pattern == Roll)
    {
        const int len = intensity > 0.72 ? 8 : intensity > 0.36 ? 4 : 2;
        static constexpr int back[] { 0, 1, 2, 3, 4, 6, 8 };       // the hit where the roll starts, or one just before it
        const int src = 16 - len - back[r.index (7)];
        static constexpr double t = 1.0 / 3.0;
        const int style = r.index (4);                          // speeding up, the same in triplets, even, slowing down
        int sizes[4], n = 0;
        for (int left = len, s = len / 2; left > 0; left -= sizes[n++], s = std::max (1, s / 2)) sizes[n] = std::min (s, left);
        if (style == 3) std::reverse (sizes, sizes + n);
        for (int j = 0, at = 16 - len; j < n; at += sizes[j++])
        {
            Segment p;
            p.kind = Kind::stutter; p.start = at; p.size = sizes[j]; p.src = src;
            p.chunk = style == 1 ? p.size * t : style == 2 ? 0.5 : p.size * 0.25;
            p.g0 = 0.6 + 0.4 * (p.start - (16 - len)) / len;
            p.g1 = 0.6 + 0.4 * (p.start + p.size - (16 - len)) / len;
            for (int i = 0; i < p.size; ++i) steps[p.start + i] = p;
        }
        return;
    }

    enum Move { mStutter, mReverse, mJump, mHop, mFlip };
    static constexpr int maxFill[] { 13, 12, 14, 0, 12, 15 };
    const int limit = maxFill[pattern];

    // Lay out the full-intensity bar first, then reveal it in order.
    bool taken[16] {};
    Segment order[16];
    int count = 0, filled = 0;
    int bag[3] { 0, 1, 2 }; bool shuffle = true;             // Chaos deals stutter, reverse and jump in turn

    for (int tries = 0; tries < 200 && filled < limit; ++tries)
    {
        Move move = mStutter;
        switch (pattern)
        {
            case Stutter: r.next(); move = mStutter; break;
            case Reverse: r.next(); move = mReverse; break;
            case Jump:    r.next(); move = mJump; break;
            case Broken:  { static constexpr Move m[] { mHop, mHop, mFlip }; move = m[r.index (3)]; break; }
            default: break;
        }

        Segment c;
        if (pattern == Chaos)
        {
            if (shuffle) { for (int i = 2; i > 0; --i) std::swap (bag[i], bag[r.index (i + 1)]); shuffle = false; }
            static constexpr int z[] { 1, 2, 2 }, st[] { 1, 2, 3 }; static constexpr Kind kinds[] { Kind::stutter, Kind::reverse, Kind::jump };
            c.kind = kinds[bag[count % 3]];
            c.size = c.kind == Kind::stutter ? st[r.index (3)] : z[r.index (3)];
            c.chunk = c.kind == Kind::stutter ? pickRate (r, c.size) : c.size;
        }
        else switch (move)
        {
            case mStutter: { static constexpr int z[] { 1, 2, 2, 3, 4, 4 }; c.kind = Kind::stutter; c.size = z[r.index (6)]; c.chunk = pickRate (r, c.size); break; }
            case mReverse: { static constexpr int z[] { 1, 2, 2, 4 }; c.kind = Kind::reverse; c.size = z[r.index (4)]; c.chunk = c.size; break; }
            case mJump:    { static constexpr int z[] { 2, 2, 4 }; c.kind = Kind::jump; c.size = z[r.index (3)]; c.chunk = c.size; break; }
            case mHop:     c.kind = Kind::jump; break;
            case mFlip:    c.kind = Kind::reverse; break;
        }

        int slots[64], n = 0;
        for (int s = 0; s + c.size <= 16; s += c.size)
        {
            bool ok = s > 0 || (count > 5 && c.kind == Kind::stutter);   // the downbeat goes last, and only live
            for (int i = 0; i < c.size; ++i) if (taken[s + i]) ok = false;
            if (ok) for (int w = 0; w < 1 + s / 4; ++w) slots[n++] = s;   // favour the end of the bar
        }
        if (n == 0 || filled + c.size > limit) continue;

        c.start = slots[r.index (n)];
        c.src = c.kind == Kind::reverse ? c.start - c.size : c.start;      // reverse plays what you just heard, backwards
        if (c.kind == Kind::jump)
        {
            static constexpr int big[] { -12, -8, -4 }, small[] { -8, -6, -4, -3, -2, -1 },
                                 offBeat[] { -7, -6, -5, -3, -2, -1 };   // never a whole beat: that sounds the same on hats
            int offs[6], m = 0;
            auto add = [&] (int o) { if (c.start + o >= 0 && o <= -c.size) offs[m++] = o; };
            if (pattern == Chaos) for (int o : offBeat) add (o);
            else if (c.size == 4) for (int o : big) add (o); else for (int o : small) add (o);
            c.src = c.start + offs[r.index (m)];
        }
        c.g1 = c.kind == Kind::stutter ? 0.75 : 1.0;
        for (int i = 0; i < c.size; ++i) taken[c.start + i] = true;
        filled += c.size;
        order[count++] = c;
        if (count % 3 == 0) shuffle = true;
    }

    int used = 0;
    for (int j = 0; j < count; ++j)
    {
        const double at = 0.03 + 0.94 * ((double) used / filled);
        used += order[j].size;
        if (intensity < at) break;
        const Segment& s = order[j];
        for (int i = 0; i < s.size; ++i) steps[s.start + i] = s;
    }
}

// Every bar gets its own layout. It depends only on the bar number in the song and the variation,
// so playback and bounce always match.
inline int layoutFor (int variation, int songBar) { return variation * 1009 + songBar; }

class Engine
{
public:
    static constexpr double minBpm = 40.0;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        cut  = (int64_t) std::floor (0.005 * sr + 0.5);      // cut ahead of the grid, so early hits keep their attack
        fade = (int64_t) std::floor (0.002 * sr + 0.5);
        size = (int64_t) std::ceil (sr * 240.0 / minBpm * 2.0) + (int64_t) sr;
        buf[0].assign ((size_t) size, 0.0f); buf[1].assign ((size_t) size, 0.0f);
        bpm = 0; reset();
    }

    void setTempo (double newBpm)
    {
        newBpm = std::max (minBpm, newBpm);
        if (std::abs (newBpm - bpm) < 1.0e-4) return;
        bpm = newBpm; step = sr * 60.0 / bpm / 4.0; bar = step * 16.0;
        reset();
    }

    void set (int p, double i, int v) { pattern = std::clamp (p, 0, (int) numPatterns - 1); intensity = i; variation = v; }

    void reset() { running = false; voice = tail = {}; tailLeft = 0; curStep = -1; haveKey = false; active = {}; stepIn = -1; }

    // songPos: samples since a bar line in the song. A jump by whole bars (cycle mode) keeps the captured bar.
    void process (float* l, float* r, int n, double songPos)
    {
        if (running)
        {
            const double off = songPos - ((double) pos - shift);
            const double bars = std::round (off / bar);
            if (std::abs (off - bars * bar) > 8.0) reset();
            else if (bars != 0.0) { shift -= bars * bar; curStep = -1; }   // new place in the song: look the layout up again
        }
        if (! running)
        {
            const double lift = songPos < 0.0 ? std::ceil (-songPos / bar) + 1.0 : 0.0;   // count-in: keep positions positive
            shift = lift * bar;
            pos = (int64_t) std::floor (songPos + shift + 0.5);
            origin = pos;
            running = true;
        }
        for (int i = 0; i < n; ++i, ++pos) tick (l[i], r != nullptr ? r + i : nullptr);
    }

    int currentStep() const { return stepIn; }
    int songBar() const { return (int) (barNo - (int64_t) std::floor (shift / bar + 0.5)); }
    double barSamples() const { return bar; }

private:
    struct Voice { bool dry = true, rev = false; int64_t from = 0, t0 = 0; float gain = 1; };
    struct Key { int64_t barNo = 0; Kind kind = Kind::none; int start = 0, src = 0, k = 0; double chunk = 0;
                 bool operator== (const Key& o) const { return kind == o.kind && (kind == Kind::none || (barNo == o.barNo && start == o.start && src == o.src && k == o.k && chunk == o.chunk)); } };

    float read (const Voice& v, int ch) const
    {
        if (v.dry) return buf[ch][(size_t) (pos % size)];
        const int64_t i = v.rev ? v.from - (pos - v.t0) : v.from + (pos - v.t0);
        return i < origin || i > pos || i < pos - size + 1 ? 0.0f : buf[ch][(size_t) (i % size)] * v.gain;
    }

    void switchTo (const Voice& v) { if (haveKey) { tail = voice; tailLeft = fade; } voice = v; }

    void tick (float& l, float* r)
    {
        buf[0][(size_t) (pos % size)] = l;
        buf[1][(size_t) (pos % size)] = r != nullptr ? *r : l;

        const double g = (double) (pos + cut);
        const auto st = (int64_t) std::floor (g / step);
        if (st != curStep)                                   // all changes land on a 1/16
        {
            curStep = st;
            barNo = st / 16; stepIn = (int) (st - barNo * 16);
            active = {};
            if (intensity > 0.001)
            {
                Plan plan; makePlan (plan, pattern, intensity, layoutFor (variation, songBar()));
                const auto& s = plan[stepIn];
                const double needs = (double) barNo * bar + s.src * step - (double) cut;
                if (needs >= (double) (origin - cut - 2)) active = s;       // started mid-bar: wait until that audio has been heard
            }
        }

        Key key;
        if (active.kind != Kind::none)
        {
            const double barStart = (double) barNo * bar;
            const double t = g - barStart - active.start * step, c = active.chunk * step;
            const int reps = (int) std::floor (active.size / active.chunk + 0.5);
            const int k = std::clamp ((int) std::floor (t / c), 0, reps - 1);   // rounding must not open a stray slice
            key.barNo = barNo; key.kind = active.kind; key.start = active.start; key.src = active.src; key.k = k; key.chunk = active.chunk;
            if (! haveKey || ! (key == lastKey))
            {
                const double src = barStart + active.src * step - (double) cut, p = t - k * c;
                const double frac = active.size > active.chunk ? k / std::max (1.0, active.size / active.chunk - 1.0) : 0.0;
                Voice v; v.dry = false; v.rev = active.kind == Kind::reverse; v.t0 = pos;
                v.gain = (float) ((active.g0 + (active.g1 - active.g0) * frac)
                                  * (active.kind == Kind::stutter ? std::pow (std::min (1.0, active.chunk), 0.4) : 1.0));  // faster repeats are denser
                v.from = (int64_t) std::floor ((v.rev ? src + c - 1.0 - p : src + p) + 0.5);
                switchTo (v);
            }
        }
        else if (! haveKey || lastKey.kind != Kind::none) switchTo (Voice {});
        lastKey = key; haveKey = true;

        float a = read (voice, 0), b = read (voice, 1);
        if (tailLeft > 0)
        {
            const double x = (double) tailLeft / (double) fade;
            const auto w = (float) std::pow (std::cos ((1.0 - x) * 1.5707963267948966), 2.0);
            a = a * (1 - w) + read (tail, 0) * w;
            b = b * (1 - w) + read (tail, 1) * w;
            --tailLeft;
        }
        l = a; if (r != nullptr) *r = b;
    }

    double sr = 44100, bpm = 0, step = 1, bar = 16, shift = 0, intensity = 0;
    int pattern = 0, variation = 1, stepIn = -1;
    int64_t cut = 0, fade = 1, size = 1, pos = 0, origin = 0, curStep = -1, barNo = 0, tailLeft = 0;
    bool running = false, haveKey = false;
    std::vector<float> buf[2];
    Segment active; Voice voice, tail; Key lastKey;
};
} // namespace scatter
