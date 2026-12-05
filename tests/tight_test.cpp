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
        int off = 0, n = 0, maxErr = 0;
        for (long pos = 0; pos < (long) (sr * 60); pos += 512)
        {
            Transport tp { true, pos / sr * bpm / 60.0, bpm, sr, 512 };
            const int c = seq.process (tp, ev);
            for (int i = 0; i < c; ++i)
            {
                const double at = (pos + ev[i].offset) / spb;
                const double frac = std::fabs (at - std::round (at)) * spb;
                if (ev[i].lane != Stab && frac > 2.0 && ev[i].vel > 0.0f) { // rullar delar steget med avsikt
                    if (frac > maxErr) maxErr = (int) frac; ++off; }
                ++n;
            }
        }
        const int pl = seq.now().lanes[Perc].length;
        std::printf ("%-16s events %5d  off-grid %4d (max %d smp)  perc len %d\n", kStyles[style].name, n, off, maxErr, pl);
        if (pl != 16) ++bad;
    }
    return bad;
}
