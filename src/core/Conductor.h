#pragma once
// KOLV — DIRIGENTEN
// Bestämmer VAD som spelas och NÄR det ändras. Inget ljud här.
//
// Principer:
//  * Kicken är lagen: muteras aldrig, bara tystas i DROPP.
//  * Max en förändring per fras (4/8/16/32 takter) — det är det som ger hypnosen. KAOS lägger till fler.
//  * Klang ändras ofta (makron vandrar varje takt), toner sällan (bas byter ton högst var fjärde fras).
//  * Allt är deterministiskt: tillståndet för takt N = f(seed, N). Hoppar du i tidslinjen spelas
//    historiken om från takt 0 (billigt: fasta arrayer, inga allokeringar).

#include "Rng.h"
#include <algorithm>
#include <initializer_list>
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
    float micro = 0.0f;  // fördröjning i steg, 0..0.45 (alltid sent — snubblar efter, landar alltid)
    int8_t note = 0;     // halvtoner från grundton (bas)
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
    int phraseBars = 8;     // en mutation per fras
    int songBars = 128;     // låtens båge; efter det fortsätter den i loopande bågar
    float kaos = 0.35f;     // 0..1
    bool energyAuto = true;
    float energyManual = 0.6f;
    bool locked[kLanes] = {};

    bool sameStructure (const Settings& o) const noexcept
    {
        return seed == o.seed && phraseBars == o.phraseBars && songBars == o.songBars;
    }
};

struct BarState
{
    long bar = -1;
    LaneGenome lanes[kLanes];
    bool active[kLanes] = {};
    float macro[kLanes][kMacros] = {};
    float energy = 0.5f;
    Phase phase = Phase::Intro;
    int sectionIndex = 0;
    float stabDrift = 0.0f; // extra sen-förskjutning för stabben, i steg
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
            buildSections();
            seedGenome();
            built = true;
        }
        used = s; // KAOS, lås, energi gäller framåt

        if (bar == state.bar) return state;

        if (bar != state.bar + 1)
        {
            seedGenome(); // hopp i tidslinjen: spela om från noll
        }

        while (state.bar < bar)
            advance();

        return state;
    }

    int numSections() const noexcept { return nSections; }
    const Section& section (int i) const noexcept { return sections[std::clamp (i, 0, kMaxSections - 1)]; }
    int arcBars() const noexcept { return arcLength; }

private:
    Settings used;
    BarState state;
    Section sections[kMaxSections];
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

        // Fråga aldrig techno om vers/refräng. Markov-kedja mellan tillstånd.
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

    // Var i bågen är vi? Efter låtens slut loopar den från första GROOVE (aldrig ny intro mitt i natten).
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

    // ---------------- Grundmönstret (dekodat från reelen) ----------------
    static void set (LaneGenome& g, std::initializer_list<int> steps1, uint8_t vel)
    {
        for (int s : steps1)
        {
            auto& st = g.steps[s - 1];
            st.on = true;
            st.vel = vel;
        }
    }

    void seedGenome() noexcept
    {
        BarState fresh;
        auto& L = fresh.lanes;
        for (auto& g : L) g = LaneGenome {};

        set (L[Kick],  { 1, 5, 9, 13 }, 120);
        L[Kick].steps[0].vel = 127;
        set (L[Hat],   { 3, 7, 11, 14, 15 }, 96);
        L[Hat].steps[14].accent = true; // öppen hat
        set (L[Click], { 4, 8, 11 }, 92);
        L[Click].steps[10].micro = 0.1f;
        L[Perc].length = 5;
        set (L[Perc],  { 1 }, 90);
        set (L[Bass],  { 2, 7, 12 }, 104);
        set (L[Stab],  { 7 }, 100);

        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
                fresh.macro[l][m] = 0.5f;

        fresh.bar = -1;
        state = fresh;

        // Varje seed får sitt eget utgångsläge: 3 förmutationer.
        for (int i = 0; i < 3; ++i)
        {
            Rng r (hashOf (used.seed, 0x5EED, (uint64_t) i));
            mutateOnce (r, 0.5f, true);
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
        }

        // Aktiva spår styrs av energi
        const bool drop = ph == Phase::Drop;
        state.active[Kick]  = ! drop && e > 0.12f;
        state.active[Hat]   = e > 0.28f;
        state.active[Click] = e > 0.2f;
        state.active[Perc]  = e > 0.55f || (ph == Phase::Tension);
        state.active[Bass]  = ! drop && e > 0.36f;
        state.active[Stab]  = true;

        // Klangmakron: slumpvandring varje takt, dras mot energin
        Rng w (hashOf (used.seed, (uint64_t) bar, 0x3A));
        const float step = 0.025f * (0.4f + used.kaos);
        for (int l = 0; l < kLanes; ++l)
        {
            if (used.locked[l]) continue;
            for (int m = 0; m < kMacros; ++m)
            {
                float v = state.macro[l][m] + w.bi() * step;
                if (m == 0) v += (e - v) * 0.08f; // makro 0 = "öppenhet", följer energin
                state.macro[l][m] = std::clamp (v, 0.0f, 1.0f);
            }
        }
        if (drop) state.macro[Stab][1] = std::max (state.macro[Stab][1], 0.8f); // dub-svans i droppet

        // Stabben driver sent i en 11-taktscykel
        state.stabDrift = 0.08f + 0.08f * std::sin (6.2831853f * (float) bar / 11.0f);

        state.bar = bar;
    }

    // ---------------- Mutationsoperatorer ----------------
    static bool isKickSlot (int i) noexcept { return i % 4 == 0; }

    void mutateOnce (Rng& r, float kaos, bool allowTonal) noexcept
    {
        // Vikter: hats/clicks/perc ändras ofta, bas sällan, stab sällast. Kick aldrig.
        static const float weight[kLanes] = { 0.0f, 3.0f, 2.5f, 2.5f, 1.2f, 0.6f };
        float total = 0.0f;
        for (int l = 0; l < kLanes; ++l) total += used.locked[l] ? 0.0f : weight[l];
        if (total <= 0.0f) return;

        float pick = r.uni() * total;
        int lane = Hat;
        for (int l = 0; l < kLanes; ++l)
        {
            const float wl = used.locked[l] ? 0.0f : weight[l];
            if (pick < wl) { lane = l; break; }
            pick -= wl;
        }

        auto& g = state.lanes[lane];
        const int op = r.range (0, 5);

        switch (op)
        {
            case 0: rotate (g, r.chance (0.5f) ? 1 : -1, lane); break;
            case 1: toggleGhost (g, r, lane); break;
            case 2: nudgeMicro (g, r, kaos); break;
            case 3: changeLength (g, r, lane); break;
            case 4: changeProb (g, r, lane); break;
            default:
                if (lane == Bass && allowTonal) changeNote (g, r);
                else if (lane == Stab) moveStab (g, r);
                else toggleGhost (g, r, lane);
                break;
        }
    }

    static void rotate (LaneGenome& g, int dir, int lane) noexcept
    {
        if (lane == Bass) return; // basen roteras inte: den får aldrig hamna på kicken
        Step tmp[kMaxSteps];
        const int n = g.length;
        for (int i = 0; i < n; ++i) tmp[(i + dir + n) % n] = g.steps[i];
        for (int i = 0; i < n; ++i) g.steps[i] = tmp[i];
    }

    static void toggleGhost (LaneGenome& g, Rng& r, int lane) noexcept
    {
        const int n = g.length;
        const int minHits = lane == Bass ? 2 : 1;
        const int maxHits = lane == Stab ? 2 : (lane == Bass ? 5 : n / 2 + 1);
        const int c = g.count();
        const bool add = c <= minHits || (c < maxHits && r.chance (0.55f));

        for (int tries = 0; tries < 16; ++tries)
        {
            const int i = r.range (0, n - 1);
            auto& s = g.steps[i];
            if (lane == Bass && isKickSlot (i)) continue;
            if (add && ! s.on)
            {
                s = Step {};
                s.on = true;
                s.vel = (uint8_t) r.range (58, 84); // spöknot
                s.note = 0;
                return;
            }
            if (! add && s.on)
            {
                s.on = false;
                return;
            }
        }
    }

    static void nudgeMicro (LaneGenome& g, Rng& r, float kaos) noexcept
    {
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.micro = std::clamp (s.micro + r.bi() * (0.05f + 0.1f * kaos), 0.0f, 0.45f);
            return;
        }
    }

    static void changeLength (LaneGenome& g, Rng& r, int lane) noexcept
    {
        if (lane == Perc)
        {
            static const int opts[] = { 3, 5, 7, 9, 11, 13 };
            const int newLen = opts[r.range (0, 5)];
            resize (g, newLen);
        }
        else if (lane == Click)
        {
            static const int opts[] = { 16, 16, 12, 10, 7 };
            resize (g, opts[r.range (0, 4)]);
        }
        else if (lane == Hat)
        {
            // hats får rubbas lite: 16 eller 15 (snubblar mot kicken var 15:e steg)
            resize (g, r.chance (0.7f) ? 16 : 15);
        }
        // bas, stab och kick behåller 16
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

    static void changeNote (LaneGenome& g, Rng& r) noexcept
    {
        static const int8_t scale[] = { 0, 0, 0, 3, 7, 10, 12, -2 }; // moll, mest grundton
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.note = scale[r.range (0, 7)];
            return;
        }
    }

    static void moveStab (LaneGenome& g, Rng& r) noexcept
    {
        static const int slots[] = { 6, 3, 10, 14, 9, 7 }; // 0-indexerat; offbeat-rum
        int from = -1;
        for (int i = 0; i < g.length; ++i) if (g.steps[i].on) { from = i; break; }
        const int to = slots[r.range (0, 5)];
        if (from < 0 || from == to) return;
        Step s = g.steps[from];
        g.steps[from] = Step {};
        g.steps[to] = s;
    }
};

} // namespace kolv
