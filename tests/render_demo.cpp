// KOLV testrigg — kör kärnan utan JUCE.
//  1) Synktest: samma låt med blockstorlek 64 och slumpade block måste ge exakt samma händelser.
//  2) Hopptest: hoppa till takt 40 direkt ska ge samma tillstånd som att spela fram dit.
//  3) Renderar en demo-WAV och kollar nivåer/NaN.
// Bygg: c++ -std=c++17 -O2 -I../src tests/render_demo.cpp -o render_demo

#include "core/Rack.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <vector>

using namespace kolv;

struct Hit { long sample; int lane; int note; };

static std::vector<Hit> runEvents (int bars, double sr, double bpm, uint32_t seed, int fixedBlock)
{
    Sequencer seq;
    seq.settings.seed = seed;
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
        for (int i = 0; i < c; ++i) hits.push_back ({ pos + ev[i].offset, ev[i].lane, ev[i].note });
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

    // 1) synk
    auto a = runEvents (64, sr, bpm, seed, 64);
    auto b = runEvents (64, sr, bpm, seed, 0);
    bool same = a.size() == b.size();
    for (size_t i = 0; same && i < a.size(); ++i)
        same = std::labs (a[i].sample - b[i].sample) <= 1 && a[i].lane == b[i].lane && a[i].note == b[i].note;
    std::printf ("SYNK  block 64 vs slump: %zu vs %zu händelser -> %s\n", a.size(), b.size(), same ? "OK" : "FEL");
    fails += same ? 0 : 1;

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
    std::printf (fails ? "RESULTAT: %d FEL\n" : "RESULTAT: allt OK\n", fails);
    return fails ? 1 : 0;
}
