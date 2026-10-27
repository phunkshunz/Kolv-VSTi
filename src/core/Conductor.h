#pragma once
// KOLV — DIRIGENTEN
// Bestämmer VAD som spelas och NÄR det ändras. Inget ljud här.
//
// Principer:
//  * Kicken är lagen: muteras aldrig, bara tystas i DROPP.
//  * Max en förändring per fras (4/8/16/32 takter) — det är det som ger hypnosen. KAOS lägger till fler.
//  * Mutationerna följer STILENS grammatik (Styles.h): bara tillåtna steg fylls i, bara stilens
//    polymeter-längder används, bara stilens bastoner. Så blir det techno och inte brus.
//  * Klang ändras ofta (makron vandrar varje takt), toner sällan (bas byter ton högst var fjärde fras).
//  * Allt är deterministiskt: tillståndet för takt N = f(seed, stil, N). Hoppar du i tidslinjen
//    spelas historiken om från takt 0 (billigt: fasta arrayer, inga allokeringar).

#include "Rng.h"
#include "Styles.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kolv
{

enum Lane : int { Kick = 0, Hat, Click, Perc, Bass, Stab, kLanes };
constexpr int kMaxSteps = 32;
constexpr int kMacros = 4;
constexpr int kMaxSections = 64;

inline const char* laneName (int l) noexcept
{
    static const char* n[] = { "KICK", "HAT", "CLICK", "PERC", "BAS", "STAB" };
    return (l >= 0 && l < kLanes) ? n[l] : "?";
}

enum class Phase : int { Intro = 0, Groove, Tension, Drop, Release, kCount };

inline const char* phaseName (Phase p) noexcept
{
    static const char* n[] = { "INTRO", "GROOVE", "SPÄNNING", "DROPP", "SLÄPP" };
    const int i = (int) p;
    return (i >= 0 && i < (int) Phase::kCount) ? n[i] : "?";
}

struct Step
{
    bool on = false;
    bool accent = false;
    uint8_t vel = 100;   // 1..127
    float prob = 1.0f;   // 0..1
    float micro = 0.0f;  // fördröjning i steg (alltid sent — snubblar efter, landar alltid)
    int8_t note = 0;     // halvtoner från grundton (bas, perc)
};

struct LaneGenome
{
    int length = 16; // polymeter: 3..32 steg
    Step steps[kMaxSteps];

    int count() const noexcept
    {
        int c = 0;
        for (int i = 0; i < length; ++i) c += steps[i].on ? 1 : 0;
        return c;
    }
};

struct Section
{
    Phase phase = Phase::Groove;
    int startBar = 0;
    int bars = 16;
};

struct Settings
{
    uint32_t seed = 126;
    int style = -1;         // -1 = seeden väljer stil
    int phraseBars = 8;     // en mutation per fras
    int songBars = 128;     // låtens båge; efter det fortsätter den i loopande bågar
    float kaos = 0.35f;     // 0..1
    bool energyAuto = true;
    float energyManual = 0.6f;
    bool locked[kLanes] = {};

    bool sameStructure (const Settings& o) const noexcept
    {
        return seed == o.seed && style == o.style && phraseBars == o.phraseBars && songBars == o.songBars;
    }

    int resolvedStyle() const noexcept
    {
        return style >= 0 ? style % kNumStyles : (int) (hashOf (seed, 0x57) % (uint64_t) kNumStyles);
    }
};

struct BarState
{
    long bar = -1;
    int style = 0;
    LaneGenome lanes[kLanes];
    bool active[kLanes] = {};
    float macro[kLanes][kMacros] = {};
    float energy = 0.5f;
    Phase phase = Phase::Intro;
    int sectionIndex = 0;
    float stabDrift = 0.0f; // extra sen-förskjutning för stabben, i steg
    int cutLane = -1;       // spår som är bortklippt en fras (Hawtin-mute)
    long cutUntil = -1;
};

class Conductor
{
public:
    // Tillståndet för en given takt. Inkrementellt om bar == senaste+1, annars spelas historiken om.
    const BarState& stateForBar (long bar, const Settings& s) noexcept
    {
        if (bar < 0) bar = 0;

        if (! built || ! s.sameStructure (used))
        {
            used = s;
            style = &styleAt (s.resolvedStyle());
            buildSections();
            seedGenome();
            built = true;
        }
        used = s; // KAOS, lås, energi gäller framåt

        if (bar == state.bar) return state;
        if (bar != state.bar + 1) seedGenome(); // hopp i tidslinjen: spela om från noll

        while (state.bar < bar)
            advance();

        return state;
    }

    int numSections() const noexcept { return nSections; }
    const Section& section (int i) const noexcept { return sections[std::clamp (i, 0, kMaxSections - 1)]; }
    int arcBars() const noexcept { return arcLength; }
    const Style& currentStyle() const noexcept { return style ? *style : kStyles[0]; }

private:
    Settings used;
    const Style* style = nullptr;
    BarState state;
    Section sections[kMaxSections];
    float center[kLanes][kMacros] = {};
    LaneGenome base[kLanes];   // stilens grundmönster: attraktorn allt kretsar kring
    int nSections = 0;
    int arcLength = 0;
    bool built = false;

    // ---------------- Låtens båge ----------------
    void buildSections() noexcept
    {
        Rng r (hashOf (used.seed, 0xA4C));
        const int phrase = std::max (1, used.phraseBars);
        const int target = std::max (phrase * 4, used.songBars);
        auto len = [&] (int minPhr, int maxPhr) { return phrase * r.range (minPhr, maxPhr); };

        nSections = 0;
        int pos = 0;
        auto push = [&] (Phase p, int bars)
        {
            if (nSections >= kMaxSections - 1) return;
            bars = std::max (phrase, (bars / phrase) * phrase);
            sections[nSections++] = { p, pos, bars };
            pos += bars;
        };

        // Ingen vers/refräng. Markov-kedja mellan tillstånd.
        push (Phase::Intro, std::max (16, len (2, 3)));
        Phase p = Phase::Groove;
        while (pos < target - 16 && nSections < kMaxSections - 2)
        {
            switch (p)
            {
                case Phase::Groove:  push (p, std::max (16, len (2, 4))); p = r.chance (0.7f) ? Phase::Tension : Phase::Groove; break;
                case Phase::Tension: push (p, std::max (8,  len (1, 2))); p = r.chance (0.75f) ? Phase::Drop : Phase::Groove; break;
                case Phase::Drop:    push (p, r.chance (0.5f) ? 8 : 4);   p = Phase::Groove; break;
                default:             push (Phase::Groove, 16);            p = Phase::Tension; break;
            }
        }
        push (Phase::Release, std::max (16, target - pos));
        arcLength = pos;
    }

    // Efter låtens slut loopar bågen från första GROOVE (aldrig ny intro mitt i natten).
    int sectionFor (long bar, float& t) const noexcept
    {
        long b = bar;
        if (b >= arcLength && nSections > 1)
        {
            const long loopStart = sections[1].startBar;
            const long loopLen = std::max (1L, (long) arcLength - loopStart);
            b = loopStart + (b - arcLength) % loopLen;
        }
        for (int i = nSections - 1; i >= 0; --i)
        {
            if (b >= sections[i].startBar)
            {
                t = (float) (b - sections[i].startBar) / (float) std::max (1, sections[i].bars);
                return i;
            }
        }
        t = 0.0f;
        return 0;
    }

    static float energyOf (Phase p, float t) noexcept
    {
        switch (p)
        {
            case Phase::Intro:   return 0.15f + 0.35f * t;
            case Phase::Groove:  return 0.58f + 0.08f * std::sin (t * 3.14159f);
            case Phase::Tension: return 0.62f + 0.36f * t * t;
            case Phase::Drop:    return 0.34f;
            case Phase::Release: return 0.6f - 0.4f * t;
            default:             return 0.5f;
        }
    }

    // ---------------- Grundmönstret från stilen ----------------
    static void parse (LaneGenome& g, const char* pat) noexcept
    {
        g = LaneGenome {};
        const int n = std::clamp (strLen (pat), 1, kMaxSteps);
        g.length = std::max (3, n);
        for (int i = 0; i < n; ++i)
        {
            const char c = pat[i];
            if (c == '.' || c == 0) continue;
            Step s;
            s.on = true;
            switch (c)
            {
                case 'X': s.vel = 124; break;
                case 'g': s.vel = 66; break;
                case 'O': s.vel = 96; s.accent = true; break;
                case 'l': s.vel = 100; s.micro = 0.15f; break;
                default:  s.vel = 100; s.note = noteOfChar (c); break;
            }
            g.steps[i] = s;
        }
    }

    void seedGenome() noexcept
    {
        BarState fresh;
        fresh.style = used.resolvedStyle();
        for (int l = 0; l < kLanes; ++l) { parse (fresh.lanes[l], style->pattern[l]); base[l] = fresh.lanes[l]; }

        // stilens klangtendenser
        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
                center[l][m] = 0.5f;
        center[Kick][3] = style->drive;
        center[Bass][2] = style->drive;
        center[Stab][1] = style->dub;
        center[Stab][2] = style->dub;
        center[Hat][1] = style->bright;
        center[Click][3] = 0.3f + 0.5f * style->drive;

        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
                fresh.macro[l][m] = center[l][m];

        fresh.bar = -1;
        state = fresh;

        // Varje seed får sitt eget utgångsläge inom stilen: 2 förmutationer.
        for (int i = 0; i < 2; ++i)
        {
            Rng r (hashOf (used.seed, 0x5EED, (uint64_t) i));
            mutateOnce (r, 0.4f, true);
        }
    }

    // ---------------- En takt framåt ----------------
    void advance() noexcept
    {
        const long bar = state.bar + 1;
        const int phrase = std::max (1, used.phraseBars);

        float t = 0.0f;
        const int si = sectionFor (bar, t);
        const Phase ph = sections[si].phase;
        state.sectionIndex = si;
        state.phase = ph;

        const float e = used.energyAuto ? energyOf (ph, t) : std::clamp (used.energyManual, 0.0f, 1.0f);
        state.energy = e;

        // Mutationer på frasgränser (aldrig takt 0)
        if (bar > 0 && bar % phrase == 0)
        {
            Rng r (hashOf (used.seed, (uint64_t) bar, 0x77));
            int n = 1;
            if (used.kaos > 0.55f && r.chance (used.kaos)) ++n;
            if (used.kaos > 0.85f && r.chance (used.kaos)) ++n;
            const bool tonal = (bar / phrase) % 4 == 3; // tonbyte högst var fjärde fras
            for (int i = 0; i < n; ++i)
                mutateOnce (r, used.kaos, tonal && i == 0);

            // Hawtin-klipp: ett spår försvinner en hel fras och kommer tillbaka
            if (r.chance (style->cutChance * (0.5f + used.kaos)))
            {
                static const int cuttable[] = { Hat, Click, Perc, Stab };
                const int l = cuttable[r.range (0, 3)];
                if (! used.locked[l]) { state.cutLane = l; state.cutUntil = bar + phrase; }
            }
        }
        if (bar >= state.cutUntil) state.cutLane = -1;

        // Aktiva spår styrs av energi
        const bool drop = ph == Phase::Drop;
        state.active[Kick]  = ! drop && e > 0.12f;
        state.active[Hat]   = e > 0.28f;
        state.active[Click] = e > 0.2f;
        state.active[Perc]  = e > 0.55f || (ph == Phase::Tension);
        state.active[Bass]  = ! drop && e > 0.36f;
        state.active[Stab]  = true;
        if (state.cutLane >= 0) state.active[state.cutLane] = false;

        // Klangmakron: slumpvandring varje takt, dras mot energin (makro 0) och stilens tendens (övriga)
        Rng w (hashOf (used.seed, (uint64_t) bar, 0x3A));
        const float step = 0.025f * (0.4f + used.kaos);
        for (int l = 0; l < kLanes; ++l)
        {
            if (used.locked[l]) continue;
            for (int m = 0; m < kMacros; ++m)
            {
                float v = state.macro[l][m] + w.bi() * step;
                v += ((m == 0 ? e : center[l][m]) - v) * (m == 0 ? 0.08f : 0.03f);
                state.macro[l][m] = std::clamp (v, 0.0f, 1.0f);
            }
        }
        if (drop) state.macro[Stab][1] = std::max (state.macro[Stab][1], 0.8f); // dub-svans i droppet

        // Stabben driver sent i en 11-taktscykel, så långt stilen tillåter
        state.stabDrift = style->microMax * (0.5f + 0.5f * std::sin (6.2831853f * (float) bar / 11.0f));

        state.bar = bar;
    }

    // ---------------- Mutationsoperatorer (styrda av stilen) ----------------
    static bool isKickSlot (int i) noexcept { return i % 4 == 0; }

    template <int N>
    static int pickWeighted (Rng& r, const float (&w)[N]) noexcept
    {
        float total = 0.0f;
        for (float x : w) total += std::max (0.0f, x);
        if (total <= 0.0f) return -1;
        float pick = r.uni() * total;
        for (int i = 0; i < N; ++i)
        {
            const float x = std::max (0.0f, w[i]);
            if (pick < x) return i;
            pick -= x;
        }
        return N - 1;
    }

    void mutateOnce (Rng& r, float kaos, bool allowTonal) noexcept
    {
        float lw[kLanes];
        for (int l = 0; l < kLanes; ++l) lw[l] = (used.locked[l] || l == Kick) ? 0.0f : style->laneWeight[l];
        const int lane = pickWeighted (r, lw);
        if (lane < 0) return;

        float ow[6];
        for (int i = 0; i < 6; ++i) ow[i] = style->opWeight[i];
        if (! allowTonal && lane != Stab) ow[5] = 0.0f;
        const int op = pickWeighted (r, ow);

        auto& g = state.lanes[lane];

        // Gravitation: ju längre spåret har vandrat från stilens grundmönster, desto troligare att det
        // tar ett steg hemåt. Saker lämnar och kommer tillbaka — det är hypnos, inte drift.
        const int dist = distance (g, base[lane]);
        if (r.chance (std::min (0.85f, (0.08f + 0.09f * (float) dist) * (1.2f - 0.6f * kaos))))
        {
            home (g, base[lane], r);
            return;
        }

        switch (op)
        {
            case 0: rotate (g, r.chance (0.5f) ? 1 : -1, lane); break;
            case 1: toggleGhost (g, r, lane); break;
            case 2: nudgeMicro (g, r, kaos); break;
            case 3: changeLength (g, r, lane); break;
            case 4: changeProb (g, r, lane); break;
            case 5:
                if (lane == Stab) moveStab (g, r);
                else if (lane == Bass || lane == Perc) changeNote (g, r);
                else toggleGhost (g, r, lane);
                break;
            default: break;
        }
    }

    static int distance (const LaneGenome& a, const LaneGenome& b) noexcept
    {
        int d = a.length != b.length ? 3 : 0;
        const int n = std::max (a.length, b.length);
        for (int i = 0; i < n; ++i)
        {
            const bool ao = i < a.length && a.steps[i].on, bo = i < b.length && b.steps[i].on;
            if (ao != bo) ++d;
            else if (ao && a.steps[i].note != b.steps[i].note) ++d;
        }
        return d;
    }

    static void home (LaneGenome& g, const LaneGenome& b, Rng& r) noexcept
    {
        if (g.length != b.length && r.chance (0.5f)) { resize (g, b.length); return; }
        const int n = g.length;
        const int start = r.range (0, n - 1);
        for (int k = 0; k < n; ++k)
        {
            const int i = (start + k) % n;
            const Step want = i < b.length ? b.steps[i] : Step {};
            auto& s = g.steps[i];
            if (s.on != want.on || (s.on && s.note != want.note)) { s = want; return; }
        }
        if (g.length != b.length) resize (g, b.length);
    }

    void rotate (LaneGenome& g, int dir, int lane) const noexcept
    {
        // bara polymeter-slingorna roteras; hats, bas och stab ska ligga kvar i sina rum (offbeat är heligt)
        if (lane != Perc && lane != Click) return;
        Step tmp[kMaxSteps];
        const int n = g.length;
        for (int i = 0; i < n; ++i) tmp[(i + dir + n) % n] = g.steps[i];
        for (int i = 0; i < n; ++i) g.steps[i] = tmp[i];
    }

    void toggleGhost (LaneGenome& g, Rng& r, int lane) const noexcept
    {
        const int n = g.length;
        const int minHits = lane == Bass ? 1 : (lane == Stab ? 0 : 1);
        const int maxHits = lane == Stab ? 2 : (lane == Bass ? 6 : n * 3 / 4);
        const int c = g.count();
        const bool add = c <= minHits || (c < maxHits && r.chance (0.55f));

        for (int tries = 0; tries < 24; ++tries)
        {
            const int i = r.range (0, n - 1);
            auto& s = g.steps[i];
            if (add)
            {
                if (s.on || ! slotAllowed (*style, lane, i)) continue;
                if (lane == Bass && isKickSlot (i)) continue;
                s = Step {};
                s.on = true;
                s.vel = (uint8_t) r.range (58, 84); // spöknot
                return;
            }
            if (s.on)
            {
                s.on = false;
                return;
            }
        }
    }

    void nudgeMicro (LaneGenome& g, Rng& r, float kaos) const noexcept
    {
        const float maxLate = std::max (0.02f, style->microMax);
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.micro = std::clamp (s.micro + r.bi() * maxLate * (0.3f + 0.5f * kaos), 0.0f, maxLate);
            return;
        }
    }

    void changeLength (LaneGenome& g, Rng& r, int lane) const noexcept
    {
        const int row = lane == Hat ? 0 : (lane == Click ? 1 : (lane == Perc ? 2 : -1));
        if (row < 0) return;
        int opts[4], n = 0;
        for (int v : style->lens[row]) if (v >= 3) opts[n++] = v;
        if (n == 0) return;
        resize (g, opts[r.range (0, n - 1)]);
    }

    static void resize (LaneGenome& g, int newLen) noexcept
    {
        newLen = std::clamp (newLen, 3, kMaxSteps);
        for (int i = g.length; i < newLen; ++i) g.steps[i] = Step {};
        g.length = newLen;
        if (g.count() == 0) { g.steps[0].on = true; g.steps[0].vel = 90; }
    }

    static void changeProb (LaneGenome& g, Rng& r, int lane) noexcept
    {
        if (lane == Bass || lane == Stab) return;
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.prob = s.prob < 0.99f ? 1.0f : 0.45f + 0.45f * r.uni();
            return;
        }
    }

    void changeNote (LaneGenome& g, Rng& r) const noexcept
    {
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.note = style->scale[r.range (0, 7)];
            return;
        }
    }

    void moveStab (LaneGenome& g, Rng& r) const noexcept
    {
        int from = -1;
        for (int i = 0; i < g.length; ++i) if (g.steps[i].on) { from = i; break; }
        for (int tries = 0; tries < 16; ++tries)
        {
            const int to = r.range (0, g.length - 1);
            if (! slotAllowed (*style, Stab, to) || to == from) continue;
            if (from < 0) { g.steps[to] = Step {}; g.steps[to].on = true; g.steps[to].vel = 96; return; }
            const Step s = g.steps[from];
            g.steps[from] = Step {};
            g.steps[to] = s;
            return;
        }
    }
};

} // namespace kolv
