// TAJT-test: med tight = true ska varje slag landa på en 16-del (utan SVÄNG) och PERC gå i 16 steg.
#include "core/Sequencer.h"
#include "core/Styles.h"
#include <cstdio>
#include <cmath>
using namespace kolv;
int main()
{
    int bad = 0;
    for (int style = 0; style < kNumStyles; ++style)
    {
        Sequencer seq;
        seq.settings.seed = 77; seq.settings.style = style; seq.settings.tight = true; seq.settings.kaos = 0.8f;
        seq.swing = 0.0f;
        const double sr = 48000, bpm = 130, spb = sr * 60 / bpm / 4;
        Event ev[kMaxEvents * 2];
        int off = 0, n = 0, maxErr = 0, trip = 0;
        for (long pos = 0; pos < (long) (sr * 60); pos += 512)
        {
            Transport tp { true, pos / sr * bpm / 60.0, bpm, sr, 512 };
            const int c = seq.process (tp, ev);
            for (int i = 0; i < c; ++i)
            {
                const double at = (pos + ev[i].offset) / spb;
                const double frac = std::fabs (at - std::round (at)) * spb;
                if (ev[i].lane != Stab && frac > 2.0 && ev[i].vel > 0.0f) { // rullar delar steget med avsikt
                    if (frac > maxErr) maxErr = (int) frac; ++off;
                    // TAJT: aldrig rullar på HAT/PERC, och aldrig trioler (1/3, 2/3 av ett steg) någonstans
                    const double f = at - std::floor (at);
                    if (ev[i].lane == Hat || ev[i].lane == Perc) ++trip;
                    else if (std::fabs (f - 1.0 / 3.0) < 0.03 || std::fabs (f - 2.0 / 3.0) < 0.03) ++trip; }
                ++n;
            }
        }
        const int pl = seq.now().lanes[Perc].length;
        std::printf ("%-16s events %5d  off-grid %4d (max %d smp)  perc len %d\n", kStyles[style].name, n, off, maxErr, pl);
        if (pl != 16 || trip > 0) { ++bad; std::printf ("  FEL: %d trioler/rullar på hats\n", trip); }
    }
    // EGEN: kicken spelar exakt användarens steg (ett icke-4x4-mönster), inga andra
    {
        Sequencer seq;
        seq.settings.seed = 5; seq.settings.style = 22; seq.settings.tight = true;
        const uint32_t pat = 0x0001u | 0x0008u | 0x0040u | 0x0400u | 0x2000u; // steg 0, 3, 6, 10, 13
        seq.settings.userOn[Kick] = true; seq.settings.userSteps[Kick] = pat;
        const double sr = 48000, bpm = 130, spb = sr * 60 / bpm / 4;
        Event ev[kMaxEvents * 2];
        int kicks = 0, wrong = 0;
        for (long pos = 0; pos < (long) (sr * 60); pos += 512)
        {
            Transport tp { true, pos / sr * bpm / 60.0, bpm, sr, 512 };
            const int c = seq.process (tp, ev);
            for (int i = 0; i < c; ++i)
            {
                if (ev[i].lane != Kick) continue;
                const double at = (pos + ev[i].offset) / spb;
                const long k = std::lround (at);
                ++kicks;
                if (std::fabs (at - k) * spb > 2.0 || ! ((pat >> (k % 16)) & 1u)) ++wrong;
            }
        }
        std::printf ("EGEN kick: %d slag, %d fel\n", kicks, wrong);
        if (kicks == 0 || wrong > 0) ++bad;
    }
    return bad;
}
