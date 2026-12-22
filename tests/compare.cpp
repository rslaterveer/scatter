// Renders the same loop and settings as the browser prototype, for a sample-by-sample comparison.
#include "../Source/Engine.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
int main (int c, char** v)
{
    std::vector<float> in; { FILE* f = fopen (v[1], "rb"); float b[4096]; size_t n; while ((n = fread (b, 4, 4096, f)) > 0) in.insert (in.end(), b, b + n); fclose (f); }
    const auto N = (int64_t) in.size() / 2; const int bars = 6;
    scatter::Engine e; e.prepare (44100); e.setTempo (124); e.set (atoi (v[2]), atof (v[3]), atoi (v[4]));
    const auto tot = (int64_t) std::floor (e.barSamples() * bars + .5); const int B = atoi (v[5]); const int cycle = c > 6 ? atoi (v[6]) : 0;
    std::vector<float> l ((size_t) B), r ((size_t) B); 
    double song = 0;
    for (int64_t p = 0; p < tot; p += B)
    {
        const int n = (int) std::min<int64_t> (B, tot - p);
        for (int i = 0; i < n; ++i) { l[(size_t) i] = in[(size_t) (((p + i) % N) * 2)]; r[(size_t) i] = in[(size_t) (((p + i) % N) * 2 + 1)]; }
        double sp = song; if (cycle) sp = std::fmod ((double) p, e.barSamples() * cycle);
        e.process (l.data(), r.data(), n, sp); song += n;
        for (int i = 0; i < n; ++i) { fwrite (&l[(size_t) i], 4, 1, stdout); fwrite (&r[(size_t) i], 4, 1, stdout); }
    }
}
