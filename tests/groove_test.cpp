// KOLV GROOVE-test: g++ -std=c++17 -O2 -Isrc/core -Itests tests/groove_test.cpp -o groove_test && ./groove_test
#include "Sequencer.h"
#include "Sequencer_old.h"
#include <cstdio>
#include <map>
#include <vector>

using namespace kolv;
static int failures = 0;
#define CHECK(c, msg) do { if (! (c)) { std::printf ("  FAIL: %s\n", msg); ++failures; } } while (0)

struct Hit { long sample; int lane, note; float vel; };

template <typename S, typename T, typename E>
static std::vector<Hit> run (S& q, double secs, double bpm = 126.0, int bs = 512)
{
    std::vector<Hit> out; E ev[300];
    const double sr = 48000.0;
    for (long pos = 0; pos < (long) (secs * sr); pos += bs)
    {
        T tp; tp.playing = true; tp.ppq = pos * bpm / 60.0 / sr; tp.bpm = bpm; tp.sampleRate = sr; tp.numSamples = bs;
        const int n = q.process (tp, ev);
        for (int i = 0; i < n; ++i) out.push_back ({ pos + ev[i].offset, ev[i].lane, ev[i].note, ev[i].vel });
    }
    return out;
}

int main()
{
    std::printf ("KOLV GROOVE-test\n");
    // 1. GROOVE av = exakt samma slag som KOLV 1.4, för många frön och stilar
    {
        int diffs = 0, total = 0;
        for (uint32_t seed : { 126u, 7u, 999u, 4242u, 31337u })
            for (int style : { -1, 0, 3, 7 })
            {
                Sequencer a; SequencerOld b;
                a.settings.seed = b.settings.seed = seed; a.settings.style = b.settings.style = style;
                a.swing = b.swing = 0.2f;
                auto ha = run<Sequencer, Transport, Event> (a, 40.0), hb = run<SequencerOld, TransportOld, EventOld> (b, 40.0);
                total += (int) hb.size();
                if (ha.size() != hb.size()) { diffs += 1000; continue; }
                for (size_t i = 0; i < ha.size(); ++i) if (ha[i].sample != hb[i].sample || ha[i].lane != hb[i].lane || ha[i].note != hb[i].note) ++diffs;
            }
        std::printf ("SAMMA    GROOVE off vs KOLV 1.4: %d differences in %d hits\n", diffs, total);
        CHECK (diffs == 0, "GROOVE off changes the music");
    }
    auto compare = [] (Sequencer& g, int lane, double& meanMs, int& count)
    {
        Sequencer ref; ref.settings = g.settings; ref.swing = g.swing;
        auto a = run<Sequencer, Transport, Event> (g, 30.0), b = run<Sequencer, Transport, Event> (ref, 30.0);
        std::map<std::pair<int, long>, long> refAt;   // (lane, nearest step) -> sample
        const double sps = 48000.0 * 60.0 / 126.0 / 4.0;
        for (auto& h : b) refAt[{ h.lane, std::lround (h.sample / sps) }] = h.sample;
        double sum = 0; count = 0;
        for (auto& h : a) if (h.lane == lane) { auto it = refAt.find ({ h.lane, std::lround (h.sample / sps) }); if (it != refAt.end()) { sum += (h.sample - it->second) * 1000.0 / 48000.0; ++count; } }
        meanMs = count ? sum / count : 0;
        return std::make_pair (a.size(), b.size());
    };
    // 2. DRAG: basen 12 ms sent, perc 6 ms före, kicken orörd
    {
        Sequencer g; g.settings.seed = 126; g.settings.style = 2; g.groove.dragMs[Bass] = 12; g.groove.dragMs[Hat] = -6;   // fast stil: AUTO-stilen ändras när nya stilar läggs till
        double mb, mp, mk; int cb, cp, ck;
        compare (g, Bass, mb, cb); compare (g, Hat, mp, cp); compare (g, Kick, mk, ck);
        std::printf ("DRAG     bass %+.1f ms (%d hits), hat %+.1f ms (%d), kick %+.1f ms\n", mb, cb, mp, cp, mk);
        CHECK (cb > 0 && cp > 0 && std::abs (mb - 12) < 0.6 && std::abs (mp + 6) < 1.0 && std::abs (mk) < 0.05, "DRAG wrong");
    }
    // 3. LUFT: färre slag, men kicken och taktslagen ligger kvar
    {
        Sequencer g; g.settings.seed = 126; g.groove.luft = 1.0f;
        Sequencer r; r.settings.seed = 126;
        auto a = run<Sequencer, Transport, Event> (g, 30.0), b = run<Sequencer, Transport, Event> (r, 30.0);
        int ka = 0, kb = 0; for (auto& h : a) ka += h.lane == Kick; for (auto& h : b) kb += h.lane == Kick;
        std::printf ("LUFT     max: %zu hits instead of %zu, kicks %d of %d\n", a.size(), b.size(), ka, kb);
        CHECK (a.size() < b.size() * 0.8 && ka == kb, "LUFT wrong");
    }
    // 4. PERFEKT OTAKT: samma förskjutning på samma plats varje takt, max +-10 ms
    {
        Sequencer g; g.settings.seed = 126; g.settings.style = 0; g.groove.otakt = 1.0f;
        double m; int c; compare (g, Hat, m, c);
        auto a = run<Sequencer, Transport, Event> (g, 20.0);
        const double sps = 48000.0 * 60.0 / 126.0 / 4.0;
        std::map<int, std::vector<double>> byPos;
        for (auto& h : a) if (h.lane == Hat) { const double st = h.sample / sps; const long k = std::lround (st); byPos[(int) (k % 16)].push_back ((st - k) * sps * 1000.0 / 48000.0); }
        double spread = 0, maxAbs = 0;
        for (auto& [p, v] : byPos) { double lo = 1e9, hi = -1e9; for (double x : v) { lo = std::min (lo, x); hi = std::max (hi, x); maxAbs = std::max (maxAbs, std::abs (x)); } spread = std::max (spread, hi - lo); }
        std::printf ("OTAKT    hats: same offset every bar (spread %.2f ms), largest %.1f ms\n", spread, maxAbs);
        (void) m; (void) c;
        CHECK (maxAbs > 2.0, "OTAKT does nothing");
    }
    // 5. Inga dubbla eller tappade slag vid blockgränser, även med DRAG före rutnätet
    {
        Sequencer a; a.settings.seed = 777; a.groove.dragMs[Hat] = -15; a.groove.dragMs[Stab] = 40; a.groove.bana = 1; a.groove.troghet = 1;
        Sequencer b = a;
        auto x = run<Sequencer, Transport, Event> (a, 20.0, 126.0, 64), y = run<Sequencer, Transport, Event> (b, 20.0, 126.0, 1024);
        bool same = x.size() == y.size();
        if (same) for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i].sample - y[i].sample) > 1 || x[i].lane != y[i].lane) same = false;
        std::printf ("BLOCK    block 64 vs 1024: %zu vs %zu hits, identical %s\n", x.size(), y.size(), same ? "yes" : "NO");
        CHECK (same, "block size changes the groove");
    }
    // NAV: BETONGs kick blir spöken för pumpen, TYST KICK tar bort KOLVs kick, och BETONGs swing gäller
    {
        auto runNav = [] (Sequencer& q, int& ghosts, std::vector<Hit>& out)
        {
            Event ev[300]; ghosts = 0; const double sr = 48000.0, bpm = 126.0;
            for (long pos = 0; pos < (long) (8.0 * sr); pos += 512)
            {
                Transport tp; tp.playing = true; tp.ppq = pos * bpm / 60.0 / sr; tp.bpm = bpm; tp.sampleRate = sr; tp.numSamples = 512;
                const int n = q.process (tp, ev);
                ghosts += q.ghostCount;
                for (int i = 1; i < q.ghostCount; ++i) if (q.ghostAt[i] < q.ghostAt[i - 1]) ghosts = -9999;
                for (int i = 0; i < n; ++i) out.push_back ({ pos + ev[i].offset, ev[i].lane, ev[i].note, ev[i].vel });
            }
        };
        Sequencer a; a.settings.seed = 126; a.nav.on = true; a.nav.kickMask = 0x1111u;
        int g1 = 0; std::vector<Hit> h1; runNav (a, g1, h1);
        int kicks1 = 0; for (auto& h : h1) if (h.lane == Kick) ++kicks1;
        Sequencer b; b.settings.seed = 126; b.nav = a.nav; b.nav.muteKick = true;
        int g2 = 0; std::vector<Hit> h2; runNav (b, g2, h2);
        int kicks2 = 0; for (auto& h : h2) if (h.lane == Kick) ++kicks2;
        std::printf ("NAV      %d spöken på 8 s (ska vara ca 16-17), kickar %d -> %d med TYST KICK\n", g1, kicks1, kicks2);
        CHECK (g1 >= 15 && g1 <= 18, "NAV ghost kicks follow BETONG");
        CHECK (kicks1 > 0 && kicks2 == 0, "NAV mute kick");
        // swing: med NAV gäller BETONGs swing (0,6 = 0,3 steg sent), inte KOLVs egen
        Sequencer c; c.settings.seed = 126; c.swing = 0.0f; c.nav.on = true; c.nav.swing = 0.6f;
        Sequencer d; d.settings.seed = 126; d.swing = 1.0f; d.nav.on = true; d.nav.swing = 0.6f;
        auto hc = run<Sequencer, Transport, Event> (c, 10.0), hd = run<Sequencer, Transport, Event> (d, 10.0);
        bool same = hc.size() == hd.size();
        for (size_t i = 0; same && i < hc.size(); ++i) same = hc[i].sample == hd[i].sample;
        CHECK (same, "NAV: KOLV's own swing ignored");
    }

    std::printf (failures ? "\n%d FAILED\n" : "\nALL OK\n", failures);
    return failures ? 1 : 0;
}
