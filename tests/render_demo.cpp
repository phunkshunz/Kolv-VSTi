// KOLV testrigg — kör kärnan utan JUCE.
//  1) Synktest: samma låt med blockstorlek 64 och slumpade block måste ge exakt samma händelser.
//  2) Hopptest: hoppa till takt 40 direkt ska ge samma tillstånd som att spela fram dit.
//  3) Renderar en demo-WAV och kollar nivåer/NaN.
// Bygg: c++ -std=c++17 -O2 -I../src tests/render_demo.cpp -o render_demo

#include "core/Rack.h"
#include "core/Learner.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <vector>
#include <algorithm>

using namespace kolv;

struct Hit { long sample; int lane; int note; };

static std::vector<Hit> runEvents (int bars, double sr, double bpm, uint32_t seed, int fixedBlock, int style = -1)
{
    Sequencer seq;
    seq.settings.seed = seed;
    seq.settings.style = style;
    seq.settings.kaos = 0.9f;
    seq.settings.phraseBars = 4;
    std::vector<Hit> hits;
    Event ev[kMaxEvents];
    std::mt19937 rng (7);
    const long total = (long) (bars * 4 * 60.0 / bpm * sr);
    long pos = 0;
    while (pos < total)
    {
        const int n = fixedBlock > 0 ? fixedBlock : (int) (rng() % 1500) + 1;
        Transport tp { true, pos / sr * bpm / 60.0, bpm, sr, n };
        const int c = seq.process (tp, ev);
        for (int i = 0; i < c; ++i) if (pos + ev[i].offset < total) hits.push_back ({ pos + ev[i].offset, ev[i].lane, ev[i].note });
        pos += n;
    }
    return hits;
}

static void writeWav (const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    std::ofstream f (path, std::ios::binary);
    const uint32_t n = (uint32_t) L.size(), dataBytes = n * 4;
    auto u32 = [&] (uint32_t v) { f.write ((const char*) &v, 4); };
    auto u16 = [&] (uint16_t v) { f.write ((const char*) &v, 2); };
    f.write ("RIFF", 4); u32 (36 + dataBytes); f.write ("WAVEfmt ", 8);
    u32 (16); u16 (1); u16 (2); u32 ((uint32_t) sr); u32 ((uint32_t) sr * 4); u16 (4); u16 (16);
    f.write ("data", 4); u32 (dataBytes);
    for (uint32_t i = 0; i < n; ++i)
    {
        int16_t a = (int16_t) std::lround (std::clamp (L[i], -1.0f, 1.0f) * 32767.0f);
        int16_t b = (int16_t) std::lround (std::clamp (R[i], -1.0f, 1.0f) * 32767.0f);
        f.write ((const char*) &a, 2); f.write ((const char*) &b, 2);
    }
}

int main (int argc, char** argv)
{
    const double sr = 48000.0, bpm = 126.0;
    const uint32_t seed = argc > 2 ? (uint32_t) std::atoi (argv[2]) : 126;
    int fails = 0;

    // 0) stiltabellen
    for (int si = 0; si < kNumStyles; ++si)
    {
        const auto& st = kStyles[si];
        bool ok = true;
        for (int l = 0; l < kLanes; ++l)
        {
            const int n = strLen (st.pattern[l]);
            if ((l == Kick || l == Bass || l == Stab) && n != 16) ok = false;
            if (n < 3 || n > kMaxSteps) ok = false;
            for (int i = 0; i < n; ++i) if (! std::strchr (".xXgOlo357brRT", st.pattern[l][i])) ok = false;
            const int sl = strLen (st.slots[l]);
            if (sl != 0 && sl != 16) ok = false;
            if (l == Bass) for (int i = 0; i < 16; i += 4) if (st.pattern[l][i] != '.' || (sl && st.slots[l][i] == 'x')) ok = false;
        }
        for (auto& row : st.lens) for (int v : row) if (v != 0 && (v < 3 || v > kMaxSteps)) ok = false;
        if (! ok) { std::printf ("STIL  %s: ogiltig tabell\n", st.name); ++fails; }
    }
    std::printf ("STIL  %d stilar kontrollerade\n", kNumStyles);

    // 1) synk
    auto a = runEvents (64, sr, bpm, seed, 64);
    auto b = runEvents (64, sr, bpm, seed, 0);
    bool same = a.size() == b.size();
    for (size_t i = 0; same && i < a.size(); ++i)
        same = std::labs (a[i].sample - b[i].sample) <= 1 && a[i].lane == b[i].lane && a[i].note == b[i].note;
    std::printf ("SYNK  block 64 vs slump: %zu vs %zu händelser -> %s\n", a.size(), b.size(), same ? "OK" : "FEL");
    fails += same ? 0 : 1;
    for (int si = 0; si < kNumStyles; ++si)
    {
        auto x = runEvents (48, sr, bpm, seed + si, 64, si);
        auto y = runEvents (48, sr, bpm, seed + si, 0, si);
        bool eq = x.size() == y.size();
        for (size_t i = 0; eq && i < x.size(); ++i) eq = std::labs (x[i].sample - y[i].sample) <= 1 && x[i].lane == y[i].lane && x[i].note == y[i].note;
        if (! eq) { std::printf ("SYNK  stil %s -> FEL\n", kStyles[si].name); ++fails; }
    }

    // 2) hopp
    {
        Conductor c1, c2;
        Settings s; s.seed = seed;
        for (long bar = 0; bar <= 40; ++bar) c1.stateForBar (bar, s);
        const auto& x = c1.stateForBar (40, s);
        c2.stateForBar (3, s);
        const auto& y = c2.stateForBar (40, s);
        bool eq = true;
        for (int l = 0; l < kLanes && eq; ++l)
        {
            eq = x.lanes[l].length == y.lanes[l].length;
            for (int i = 0; i < x.lanes[l].length && eq; ++i)
                eq = x.lanes[l].steps[i].on == y.lanes[l].steps[i].on && x.lanes[l].steps[i].micro == y.lanes[l].steps[i].micro;
        }
        std::printf ("HOPP  takt 40 direkt == spelad fram -> %s\n", eq ? "OK" : "FEL");
        fails += eq ? 0 : 1;
    }

    // 2b) EVIGHET: två timmar framåt — unika fraser, stilbyten, tonarter, budget, hopp långt fram
    {
        Settings es; es.seed = seed; es.phraseBars = 8; es.songBars = 128; es.kaos = 0.4f;
        Conductor c;
        const long bars = 3800; // ~2 h vid 126 BPM
        std::vector<uint64_t> fps;
        int styleChanges = 0, keyChanges = 0, overBudget = 0, lastStyle = -1, lastKey = 0;
        for (long bb = 0; bb < bars; ++bb)
        {
            const auto& st = c.stateForBar (bb, es);
            if (bb % 8 == 7)
            {
                uint64_t h = (uint64_t) st.rootShift * 31 + (uint64_t) st.style;
                for (int l = 0; l < kLanes; ++l)
                {
                    h = hashOf (h, (uint64_t) st.lanes[l].length, st.active[l]);
                    for (int i = 0; i < st.lanes[l].length; ++i)
                        if (st.lanes[l].steps[i].on) h = hashOf (h, (uint64_t) i, (uint64_t) (st.lanes[l].steps[i].note + 64 + l * 100));
                }
                fps.push_back (h);
                if (st.budget > 0 && st.density > st.budget + 2) ++overBudget;
            }
            if (st.style != lastStyle) { if (lastStyle >= 0) ++styleChanges; lastStyle = st.style; }
            if (st.rootShift != lastKey) { ++keyChanges; lastKey = st.rootShift; }
        }
        std::vector<uint64_t> u = fps; std::sort (u.begin(), u.end()); u.erase (std::unique (u.begin(), u.end()), u.end());
        // längsta exakt upprepade sekvens av 4 fraser (32 takter)
        int repeats32 = 0;
        for (size_t i = 0; i + 4 <= fps.size(); ++i)
            for (size_t j = i + 4; j + 4 <= fps.size() && j < i + 200; ++j)
                if (std::equal (fps.begin() + (long) i, fps.begin() + (long) i + 4, fps.begin() + (long) j)) { ++repeats32; break; }
        std::printf ("EVIG  %ld takter: %zu fraser, %zu unika (%.0f%%), stilbyten %d, tonbyten %d, över budget %d, upprepade 32-taktsblock %d\n",
                     bars, fps.size(), u.size(), 100.0 * u.size() / fps.size(), styleChanges, keyChanges, overBudget, repeats32);
        if (u.size() < fps.size() * 7 / 10) ++fails;

        Conductor d; d.stateForBar (10, es);
        const auto& far = d.stateForBar (3000, es);
        Conductor e2; for (long bb = 0; bb <= 3000; ++bb) e2.stateForBar (bb, es);
        const auto& seqS = e2.stateForBar (3000, es);
        bool eq = far.style == seqS.style && far.rootShift == seqS.rootShift && far.arc == seqS.arc;
        for (int l = 0; l < kLanes && eq; ++l)
            for (int i = 0; i < kMaxSteps && eq; ++i) eq = far.lanes[l].steps[i].on == seqS.lanes[l].steps[i].on;
        std::printf ("EVIG  hopp till takt 3000 (båge %d) == spelad fram -> %s\n", far.arc, eq ? "OK" : "FEL");
        fails += eq ? 0 : 1;
    }

    // 2c) LÄR: syntetiska loopar (swingad hood-groove, kanal 10 trummor + bas kanal 1) -> stil
    {
        std::vector<LearnNote> in;
        std::mt19937 g (3);
        const char* hatP = "g.Og.gO.g.Og.gO.";
        const char* bas  = ".x.o..x..5.x..x.";
        for (int bar = 0; bar < 8; ++bar)
            for (int st = 0; st < 16; ++st)
            {
                const double sw = (st & 1) ? 0.06 : 0.0; // 24 % swing i ppq-fjärdedelar (0.06 kvart = 0.24 steg)
                const double ppq = bar * 4 + st * 0.25 + sw;
                if (st % 4 == 0) in.push_back ({ ppq, 36, 120, 10 });
                if (hatP[st] != '.' && g() % 10 < 8) in.push_back ({ ppq, hatP[st] == 'O' ? 46 : 42, hatP[st] == 'g' ? 60 : 100, 10 });
                if (st == 4 || st == 12) in.push_back ({ ppq, 39, 100, 10 });
                if (bas[st] != '.') in.push_back ({ ppq, 31 + (bas[st] == 'o' ? 12 : bas[st] == '5' ? 7 : 0), 100, 1 });
            }
        LearnedStyle ls; char rep[200];
        const bool ok = learnStyle (in.data(), (int) in.size(), 32.0, 132, ls, rep, sizeof (rep));
        std::printf ("LÄR   %s -> %s\n", ok ? "OK" : "FEL", rep);
        for (int l = 1; l < 6; ++l) std::printf ("      %-5s %s  (tillåtet %s)\n", laneName (l), ls.pat[l], ls.slot[l]);
        std::printf ("      swing %.2f  mikro %.2f\n", ls.style.swing, ls.style.microMax);
        if (! ok || ls.style.swing < 0.1f || std::strcmp (ls.pat[4], ".x.o..x..5.x..x.") != 0) { std::printf ("LÄR   oväntat resultat\n"); ++fails; }

        // Kör dirigenten på den lärda stilen
        Settings cs; cs.seed = 9; cs.style = kNumStyles; cs.custom = &ls.style; cs.customVersion = 1;
        Conductor c1, c2;
        for (long bb = 0; bb <= 300; ++bb) c1.stateForBar (bb, cs);
        c2.stateForBar (7, cs);
        const BarState s1 = c1.stateForBar (300, cs);
        const BarState& s2 = c2.stateForBar (300, cs);
        bool eq = true;
        for (int l = 0; l < kLanes && eq; ++l)
        {
            eq = s1.lanes[l].length == s2.lanes[l].length;
            for (int i = 0; i < s1.lanes[l].length && eq; ++i) eq = s1.lanes[l].steps[i].on == s2.lanes[l].steps[i].on;
        }
        fails += eq ? 0 : 1;
        std::printf ("LÄR   dirigenten kör lärd stil i 300 takter -> %s\n", eq ? "OK" : "FEL");
    }

    // 3) rendera
    const int bars = 96;
    Sequencer seq; seq.settings.seed = seed; seq.settings.songBars = bars;
    Rack rack; rack.prepare (sr, 512); rack.setTempo (bpm);
    const long total = (long) (bars * 4 * 60.0 / bpm * sr);
    std::vector<float> L ((size_t) total), R ((size_t) total);
    Event ev[kMaxEvents];
    int laneCount[kLanes] = {};
    int lastPhase = -1;
    for (long pos = 0; pos < total; pos += 512)
    {
        const int n = (int) std::min<long> (512, total - pos);
        Transport tp { true, pos / sr * bpm / 60.0, bpm, sr, n };
        const int c = seq.process (tp, ev);
        for (int i = 0; i < c; ++i) laneCount[ev[i].lane]++;
        rack.applyMacros (seq.now());
        rack.render (ev, c, L.data() + pos, R.data() + pos, n);
        const auto& st = seq.now();
        if ((int) st.phase != lastPhase)
        {
            lastPhase = (int) st.phase;
            std::printf ("  takt %3ld  %-9s energi %.2f\n", st.bar + 1, phaseName (st.phase), st.energy);
        }
    }

    float peak = 0; double sum = 0; long bad = 0;
    for (long i = 0; i < total; ++i)
    {
        if (! std::isfinite (L[(size_t) i])) ++bad;
        peak = std::max (peak, std::max (std::fabs (L[(size_t) i]), std::fabs (R[(size_t) i])));
        sum += L[(size_t) i] * L[(size_t) i];
    }
    const double rms = std::sqrt (sum / (double) total);
    std::printf ("LJUD  topp %.3f  rms %.3f (%.1f dBFS)  NaN %ld\n", peak, rms, 20 * std::log10 (rms + 1e-9), bad);
    std::printf ("SPÅR  ");
    for (int l = 0; l < kLanes; ++l) std::printf ("%s %d  ", laneName (l), laneCount[l]);
    std::printf ("\n");
    if (bad || peak < 0.1f || peak > 1.0f) ++fails;

    writeWav (argc > 1 ? argv[1] : "kolv_demo.wav", L, R, (int) sr);

    // 4) stilvisning: 16 takter per stil, full energi, mutation var 4:e takt
    if (argc > 3)
    {
        const int per = 16;
        const long perLen = (long) (per * 4 * 60.0 / bpm * sr);
        std::vector<float> SL ((size_t) (perLen * kNumStyles)), SR (SL.size());
        for (int si = 0; si < kNumStyles; ++si)
        {
            Sequencer q; q.settings.seed = seed; q.settings.style = si; q.settings.songBars = 512;
            q.settings.phraseBars = 4; q.settings.energyAuto = false; q.settings.energyManual = 0.75f; q.settings.kaos = 0.5f;
            Rack k; k.prepare (sr, 512); k.setTempo (kStyles[si].bpmHint);
            const double sb = kStyles[si].bpmHint;
            const long len = (long) (per * 4 * 60.0 / sb * sr);
            for (long pos = 0; pos < std::min (len, perLen); pos += 512)
            {
                const int n = (int) std::min<long> (512, std::min (len, perLen) - pos);
                Transport tp { true, pos / sr * sb / 60.0, sb, sr, n };
                const int c = q.process (tp, ev);
                k.applyMacros (q.now());
                k.render (ev, c, SL.data() + si * perLen + pos, SR.data() + si * perLen + pos, n);
            }
            std::printf ("VISA  %2d:%02d  %s\n", (int) (si * perLen / sr) / 60, (int) (si * perLen / sr) % 60, kStyles[si].name);
        }
        writeWav (argv[3], SL, SR, (int) sr);
    }
    std::printf (fails ? "RESULTAT: %d FEL\n" : "RESULTAT: allt OK\n", fails);
    return fails ? 1 : 0;
}
