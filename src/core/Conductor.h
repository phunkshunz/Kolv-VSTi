#pragma once
// KOLV — DIRIGENTEN
// Bestämmer VAD som spelas och NÄR det ändras. Inget ljud här.
//
// Principer:
//  * Kicken är lagen: muteras aldrig, bara tystas i DROPP.
//  * Max en förändring per fras (4/8/16/32 takter) — det är det som ger hypnosen. KAOS lägger till fler.
//  * Mutationerna följer STILENS grammatik (Styles.h). Mönstret dras tillbaka mot stilens grund
//    ju längre det vandrat (gravitation): saker lämnar och kommer tillbaka.
//  * EVIGHET: när en båge tar slut föds en ny ur seed + varvnummer. Stilen kan glida över i en
//    granne (ett spår per fras, som en DJ-mix) och grundtonen kan vandra en kvart eller kvint.
//  * Primtalscykler (7, 11, 13, 17, 19, 23 takter) på klang och sväng: helheten upprepas aldrig.
//  * Densitetsbudget: less is more som regel. Ett spår som tar plats tvingar ett annat att lämna.
//  * Antirepetition: en fras som redan låtit exakt så nyligen tvingas mutera vidare.
//  * Allt är deterministiskt: tillståndet för takt N = f(inställningar, N). Hopp i tidslinjen
//    spelar om historiken från takt 0 (billigt: fasta arrayer, inga allokeringar).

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
constexpr int kMaxPins = 32;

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
    uint8_t roll = 1;    // 1 = ett slag, 2–4 = rulle inom steget
    uint8_t cond = 0;    // VILLKOR: 0 alltid, 1 = 1:2, 2 = 2:2, 3 = 4:4, 4 = bara i fill, 5 = aldrig i fill
    // STEGLÅS: bit 1 = egen ton, bit 2 = egen längd, bit 4 = alternativt ljud
    uint8_t lock = 0;
    int8_t lockPitch = 0;      // halvtoner
    float lockDecay = 1.0f;    // längd gånger
};

inline const char* condName (int c) noexcept
{
    static const char* n[] = { "", "1:2", "2:2", "4:4", "FILL", "!FILL" };
    return n[std::clamp (c, 0, 5)];
}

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
    int startBar = 0;   // relativt bågens start
    int bars = 16;
    float eAdd = 0.0f;  // BYGGSÄTT: energin lyfts eller sänks i den här delen
    float eMul = 1.0f;  // och kan göras plattare (< 1) eller brantare (> 1)
};

// BYGGSÄTT: olika sätt att bygga en båge. 0 = KLASSISK (som förut). VARIATION ändrar varje båge.
enum Plan : int { PlanKlassisk = 0, PlanTrappan, PlanHypnos, PlanPendel, PlanFalsktSlut, PlanDubtunnel,
                  PlanHartDirekt, PlanSmyg, PlanBrandvagg, PlanKaosstorm, kNumPlans };

inline const char* planName (int p) noexcept
{
    static const char* n[] = { "Klassisk", "Trappan", "Hypnos", "Pendel", "Falskt slut", "Dubtunnel",
                               "Hårt direkt", "Smyg", "Brandvägg", "Kaosstorm" };
    return (p >= 0 && p < kNumPlans) ? n[p] : n[0];
}

// GILLA: ett fäst läge. Från takten 'bar' blir dessa mönster den nya grunden allt kretsar kring.
struct Pin
{
    long bar = 0;
    LaneGenome lanes[kLanes];
};

struct Settings
{
    uint32_t seed = 126;
    int style = -1;          // -1 = seeden väljer, kNumStyles = LÄRD (custom)
    int phraseBars = 8;      // en mutation per fras
    int songBars = 128;      // längd per båge
    float kaos = 0.35f;      // 0..1
    float svaj = 0.0f;       // 0..1 tonsvaj per slag (SVAJ)
    bool energyAuto = true;
    float energyManual = 0.6f;
    bool eternity = true;    // nya bågar i stället för loop
    bool styleWander = true; // stilen glider vidare mellan bågar (bara när STIL = AUTO)
    bool keyWander = true;   // grundtonen vandrar mellan bågar
    int plan = 0;            // BYGGSÄTT (Plan)
    float vari = 0.5f;       // VARIATION: hur olika varje båge blir
    bool locked[kLanes] = {};
    int laneLen[kLanes] = {};  // LÄNGD per spår: 0 = AUTO (stilen bestämmer), annars 3..32 steg (polymeter)
    bool userOn[kLanes] = {};      // EGEN: spåret spelar användarens egna 16 steg i stället för dirigentens
    uint32_t userSteps[kLanes] = {}; // bit 0–15 = steg på, bit 16–31 = accent
    bool tight = false;        // TAJT: allt på rutnätet (bara SVÄNG-ratten svänger), HAT/CLICK/PERC hålls på 16 steg
    int effLen (int l) const noexcept
    {
        if (laneLen[l] >= 3) return laneLen[l];
        return (tight && (l == 1 || l == 2 || l == 3)) ? 16 : 0;   // HAT, CLICK, PERC
    }

    const Style* custom = nullptr;  // LÄRD stil (ägs av pluginet)
    uint32_t customVersion = 0;
    const Pin* pins = nullptr;      // sorterade på takt
    int numPins = 0;
    uint32_t pinsVersion = 0;

    bool sameStructure (const Settings& o) const noexcept
    {
        return seed == o.seed && style == o.style && phraseBars == o.phraseBars && songBars == o.songBars
            && eternity == o.eternity && styleWander == o.styleWander && keyWander == o.keyWander
            && plan == o.plan && vari == o.vari
            && customVersion == o.customVersion && pinsVersion == o.pinsVersion && custom == o.custom;
    }

    int resolvedStyle() const noexcept
    {
        if (style == kNumStyles && custom != nullptr) return kNumStyles;
        return style >= 0 ? style % kNumStyles : (int) (hashOf (seed, 0x57) % (uint64_t) kNumStyles);
    }

    const Style& styleRef (int idx) const noexcept
    {
        if (idx == kNumStyles && custom != nullptr) return *custom;
        return styleAt (idx);
    }
};

struct BarState
{
    long bar = -1;
    int style = 0;           // aktuell (global) stil
    int nextStyle = -1;      // stil som håller på att mixas in (-1 = ingen)
    LaneGenome lanes[kLanes];
    bool active[kLanes] = {};
    float macro[kLanes][kMacros] = {};  // ut till motorerna (vandring + primtalscykler)
    float energy = 0.5f;
    Phase phase = Phase::Intro;
    int arc = 0;             // bågens nummer (0 = första, med intro)
    long arcStart = 0;       // takt där bågen började
    int arcBars = 1;
    float stabDrift = 0.0f;  // extra sen-förskjutning för stabben, i steg
    float swingMod = 0.0f;   // primtalssväng (läggs till)
    int rootShift = 0;       // tonartsvandring i halvtoner
    int cutLane = -1;        // spår som är bortklippt en fras (Hawtin-mute)
    long cutUntil = -1;
    int density = 0;         // slag per takt (utom kick)
    int budget = 0;
    // VILLKOR
    int barInPhrase = 0;     // 0..fras-1
    bool fill = false;       // sista takten i frasen: fill
    bool preDrop = false;    // takten före ett dropp: virvelrulle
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
            buildArc (0, sec0, nSec0, arc0Len);
            reset();
            built = true;
        }
        used = s; // KAOS, lås, energi gäller framåt

        if (bar == state.bar) return state;
        if (bar != state.bar + 1) reset(); // hopp i tidslinjen: spela om från noll

        while (state.bar < bar)
            advance();

        return state;
    }

    // Aktuell båge (för GUI)
    int numSections() const noexcept { return curArc == 0 ? nSec0 : nSecC; }
    const Section& section (int i) const noexcept
    {
        const Section* s = curArc == 0 ? sec0 : secC;
        return s[std::clamp (i, 0, kMaxSections - 1)];
    }
    int arcBars() const noexcept { return state.arcBars; }

private:
    Settings used;
    BarState state;

    Section sec0[kMaxSections];  // första bågen (med intro)
    int nSec0 = 0, arc0Len = 0;
    Section secC[kMaxSections];  // aktuell båge efter den första
    int nSecC = 0, arcCLen = 0;
    int curArc = 0;

    const Style* laneStyle[kLanes] = {};
    const Style* gStyle = nullptr;
    LaneGenome base[kLanes];      // attraktorn allt kretsar kring
    float walk[kLanes][kMacros] = {};
    float center[kLanes][kMacros] = {};
    uint64_t phraseFp[16] = {};
    int fpPos = 0;
    int pinIdx = 0;
    bool built = false;

    // ---------------- Bågar ----------------
    int eternalArcLen() const noexcept
    {
        const int phrase = std::max (1, used.phraseBars);
        return std::max (phrase * 8, (std::max (64, used.songBars) / phrase) * phrase);
    }

    struct PlanStep { Phase p; int bars; float add, mul; };

    static int planSteps (int plan, const PlanStep*& out) noexcept
    {
        using P = Phase;
        static const PlanStep trappan[] = { { P::Intro, 16, 0, 1 }, { P::Groove, 8, -0.12f, 0.6f }, { P::Groove, 8, -0.04f, 0.6f },
            { P::Groove, 16, 0.08f, 0.6f }, { P::Tension, 8, 0, 1 }, { P::Groove, 16, 0.22f, 0.5f }, { P::Drop, 4, 0, 1 },
            { P::Tension, 4, 0.05f, 1 }, { P::Groove, 32, 0.32f, 0.4f }, { P::Release, 16, 0, 1 } };
        static const PlanStep hypnos[] = { { P::Intro, 16, 0.1f, 0.6f }, { P::Groove, 32, 0.02f, 0.4f }, { P::Groove, 24, 0.08f, 0.4f },
            { P::Tension, 8, -0.05f, 0.5f }, { P::Groove, 24, 0.05f, 0.4f }, { P::Drop, 8, 0.1f, 1 }, { P::Groove, 32, 0.0f, 0.4f } };
        static const PlanStep pendel[] = { { P::Intro, 8, 0, 1 }, { P::Groove, 16, 0.25f, 0.6f }, { P::Drop, 8, 0, 1 },
            { P::Groove, 16, 0.3f, 0.6f }, { P::Release, 8, 0, 1 }, { P::Tension, 8, 0, 1 }, { P::Groove, 16, 0.35f, 0.5f },
            { P::Drop, 8, 0, 1 }, { P::Tension, 8, 0.05f, 1 }, { P::Groove, 24, 0.38f, 0.5f } };
        static const PlanStep falskt[] = { { P::Intro, 8, 0, 1 }, { P::Tension, 16, 0, 1 }, { P::Groove, 24, 0.25f, 0.6f },
            { P::Release, 12, -0.1f, 1.2f }, { P::Drop, 4, -0.15f, 1 }, { P::Tension, 4, 0.05f, 1.1f }, { P::Groove, 40, 0.4f, 0.3f },
            { P::Release, 20, 0, 1 } };
        static const PlanStep dub[] = { { P::Intro, 16, 0.05f, 1 }, { P::Groove, 16, -0.05f, 0.6f }, { P::Drop, 16, -0.08f, 1 },
            { P::Tension, 8, 0, 1 }, { P::Groove, 16, 0.18f, 0.6f }, { P::Drop, 16, -0.08f, 1 }, { P::Groove, 24, 0.28f, 0.5f },
            { P::Release, 16, 0, 1 } };
        static const PlanStep hart[] = { { P::Groove, 32, 0.3f, 0.4f }, { P::Drop, 4, 0, 1 }, { P::Groove, 32, 0.38f, 0.3f },
            { P::Drop, 2, 0, 1 }, { P::Tension, 2, 0.1f, 1 }, { P::Groove, 40, 0.42f, 0.2f }, { P::Release, 16, 0.15f, 1 } };
        static const PlanStep smyg[] = { { P::Intro, 32, -0.05f, 1.4f }, { P::Tension, 32, -0.1f, 1.2f }, { P::Groove, 32, 0.28f, 0.5f },
            { P::Release, 32, 0.05f, 1 } };
        static const PlanStep vagg[] = { { P::Groove, 16, 0.36f, 0.2f }, { P::Drop, 2, -0.25f, 1 }, { P::Groove, 16, 0.38f, 0.2f },
            { P::Drop, 2, -0.25f, 1 }, { P::Groove, 16, 0.0f, 0.3f }, { P::Groove, 16, 0.35f, 0.3f }, { P::Drop, 4, -0.25f, 1 },
            { P::Groove, 32, 0.42f, 0.1f }, { P::Release, 24, 0, 1 } };
        switch (plan)
        {
            case PlanTrappan:    out = trappan; return (int) (sizeof (trappan) / sizeof (PlanStep));
            case PlanHypnos:     out = hypnos;  return (int) (sizeof (hypnos) / sizeof (PlanStep));
            case PlanPendel:     out = pendel;  return (int) (sizeof (pendel) / sizeof (PlanStep));
            case PlanFalsktSlut: out = falskt;  return (int) (sizeof (falskt) / sizeof (PlanStep));
            case PlanDubtunnel:  out = dub;     return (int) (sizeof (dub) / sizeof (PlanStep));
            case PlanHartDirekt: out = hart;    return (int) (sizeof (hart) / sizeof (PlanStep));
            case PlanSmyg:       out = smyg;    return (int) (sizeof (smyg) / sizeof (PlanStep));
            case PlanBrandvagg:  out = vagg;    return (int) (sizeof (vagg) / sizeof (PlanStep));
            default:             out = nullptr; return 0;
        }
    }

    void buildArc (int arc, Section* out, int& n, int& total) noexcept
    {
        Rng r (hashOf (used.seed, 0xA4C, (uint64_t) arc));
        const int phrase = std::max (1, used.phraseBars);
        const bool first = arc == 0;
        const int target = first ? std::max (phrase * 4, used.songBars) : eternalArcLen();
        auto len = [&] (int minPhr, int maxPhr) { return phrase * r.range (minPhr, maxPhr); };
        const float v = std::clamp (used.vari, 0.0f, 1.0f);

        n = 0;
        int pos = 0;
        auto push = [&] (Phase p, int bars, float add = 0.0f, float mul = 1.0f)
        {
            if (n >= kMaxSections - 1) return;
            bars = std::max (phrase, (bars / phrase) * phrase);
            if (! first) bars = std::min (bars, target - pos);
            if (bars <= 0) return;
            out[n++] = { p, pos, bars, add, mul };
            pos += bars;
        };

        // VARIATION: en båge (inte den första) kan få ett helt annat byggsätt
        int plan = std::clamp (used.plan, 0, kNumPlans - 1);
        {
            Rng pr (hashOf (used.seed, 0xB16, (uint64_t) arc));
            if (! first && pr.chance (v * 0.45f)) plan = pr.range (0, kNumPlans - 1);
        }

        if (plan == PlanKlassisk)
        {
            Phase p = Phase::Groove;
            if (first) push (Phase::Intro, std::max (16, len (2, 3)));
            while (pos < target - phrase * 2 && n < kMaxSections - 2)
            {
                switch (p)
                {
                    case Phase::Groove:  push (p, std::max (16, len (2, 4))); p = r.chance (0.7f) ? Phase::Tension : Phase::Groove; break;
                    case Phase::Tension: push (p, std::max (8,  len (1, 2))); p = r.chance (0.75f) ? Phase::Drop : Phase::Groove; break;
                    case Phase::Drop:    push (p, r.chance (0.5f) ? 8 : 4);   p = Phase::Groove; break;
                    default:             push (Phase::Groove, 16);            p = Phase::Tension; break;
                }
            }
            if (first) push (Phase::Release, std::max (16, target - pos));
            else if (target - pos > 0) push (r.chance (0.5f) ? Phase::Release : Phase::Groove, target - pos);
            total = std::max (1, pos);
            return;
        }

        // Mallen läggs ut, varieras och upprepas tills bågen är full
        Section tmp[kMaxSections];
        int tn = 0, tsum = 0;
        if (plan == PlanKaosstorm)
        {
            static const Phase ph[] = { Phase::Groove, Phase::Groove, Phase::Tension, Phase::Drop, Phase::Release };
            if (first) { tmp[tn++] = { Phase::Intro, 0, 16, 0, 1 }; tsum += 16; }
            while (tsum < target && tn < kMaxSections - 2)
            {
                const Phase p = ph[r.range (0, 4)];
                static const int lens[] = { 4, 8, 8, 16, 16, 32 };
                int b = lens[r.range (0, 5)];
                if (p == Phase::Drop) b = std::min (b, 8);
                tmp[tn++] = { p, 0, b, (r.uni() - 0.4f) * 0.5f, 0.3f + r.uni() * 0.9f };
                tsum += b;
            }
        }
        else
        {
            const PlanStep* t = nullptr;
            const int sn = planSteps (plan, t);
            int pass = 0;
            while (tsum < target && tn < kMaxSections - 4 && pass < 8)
            {
                for (int i = 0; i < sn && tn < kMaxSections - 4; ++i)
                {
                    PlanStep st = t[i];
                    if (st.p == Phase::Intro && (! first || pass > 0)) { if (i == 0) continue; st.p = Phase::Groove; }
                    if (st.p == Phase::Release && ! first && i == sn - 1 && pass == 0 && r.chance (0.5f)) st.p = Phase::Groove;
                    if (r.chance (v * 0.6f))   // längden: halva, tre kvart, en och en halv eller dubbla
                    {
                        static const float mul[] = { 0.5f, 0.75f, 1.5f, 2.0f };
                        st.bars = std::max (2, (int) std::lround (st.bars * mul[r.range (0, 3)] / 4.0f) * 4);
                    }
                    const float de = (r.uni() - 0.5f) * 0.16f * v;
                    if (i > 0 && st.p != Phase::Intro && r.chance (v * 0.15f)) continue;   // hoppa över en del
                    tmp[tn++] = { st.p, 0, st.bars, st.add + de, st.mul };
                    tsum += st.bars;
                    if (r.chance (v * 0.12f) && tn < kMaxSections - 4)                    // ett oväntat break eller en extra våg
                    {
                        const bool brk = r.chance (0.5f);
                        tmp[tn++] = brk ? Section { Phase::Drop, 0, 4, 0, 1 } : Section { Phase::Groove, 0, 8, 0.1f, 0.5f };
                        tsum += brk ? 4 : 8;
                    }
                }
                ++pass;
            }
            if (tn > 3 && r.chance (v * 0.5f))   // två grannar byter plats
            {
                const int a = 1 + r.range (0, tn - 3);
                std::swap (tmp[a], tmp[a + 1]);
            }
        }
        // sträck så att delarna fyller bågen
        const double k = tsum > 0 ? (double) target / (double) tsum : 1.0;
        for (int i = 0; i < tn && pos < target; ++i)
        {
            const int b = (i == tn - 1) ? target - pos : (int) std::lround (tmp[i].bars * k);
            push (tmp[i].phase, b, tmp[i].eAdd, tmp[i].eMul);
        }
        if (pos < target && n > 0 && n < kMaxSections - 1) push (Phase::Groove, target - pos);
        total = std::max (1, pos);
    }

    // Var i tiden är vi? Ger båge, takt i bågen och sektion.
    void locate (long bar, int& arc, long& arcStart, int& arcLen) const noexcept
    {
        if (bar < arc0Len) { arc = 0; arcStart = 0; arcLen = arc0Len; return; }
        if (used.eternity)
        {
            const int L = eternalArcLen();
            const long k = (bar - arc0Len) / L;
            arc = 1 + (int) std::min<long> (k, 1000000L);
            arcStart = arc0Len + k * L;
            arcLen = L;
            return;
        }
        // utan EVIGHET: loopa första bågen från första GROOVE
        const long loopStart = nSec0 > 1 ? sec0[1].startBar : 0;
        const long loopLen = std::max (1L, (long) arc0Len - loopStart);
        const long k = (bar - arc0Len) / loopLen;
        arc = 0;
        arcStart = arc0Len + k * loopLen - loopStart;
        arcLen = arc0Len;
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

    // ---------------- Mönster ur stil ----------------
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
                case 'r': s.vel = 96;  s.roll = 2; break;
                case 'R': s.vel = 110; s.roll = 3; break;
                case 'T': s.vel = 104; s.roll = 4; break;
                default:  s.vel = 100; s.note = noteOfChar (c); break;
            }
            g.steps[i] = s;
        }
    }

    void setGlobalStyle (int idx) noexcept
    {
        state.style = idx;
        gStyle = &used.styleRef (idx);
        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
                center[l][m] = 0.5f;
        center[Kick][3] = gStyle->drive;
        center[Bass][2] = gStyle->drive;
        center[Stab][1] = gStyle->dub;
        center[Stab][2] = gStyle->dub;
        center[Hat][1] = gStyle->bright;
        center[Bass][1] = gStyle->reso;
        center[Click][3] = 0.3f + 0.5f * gStyle->drive;
    }

    void adoptLane (int l, int styleIdx) noexcept
    {
        const Style& s = used.styleRef (styleIdx);
        laneStyle[l] = &s;
        parse (base[l], s.pattern[l]);
        if (! used.locked[l]) state.lanes[l] = base[l];
    }

    void reset() noexcept
    {
        state = BarState {};
        curArc = 0;
        fpPos = 0;
        pinIdx = 0;
        for (auto& f : phraseFp) f = 0;

        const int st = used.resolvedStyle();
        setGlobalStyle (st);
        for (int l = 0; l < kLanes; ++l)
        {
            laneStyle[l] = gStyle;
            parse (base[l], gStyle->pattern[l]);
            state.lanes[l] = base[l];
        }
        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
                walk[l][m] = center[l][m];

        // Varje seed får sitt eget utgångsläge inom stilen
        for (int i = 0; i < 2; ++i)
        {
            Rng r (hashOf (used.seed, 0x5EED, (uint64_t) i));
            mutateOnce (r, 0.4f, true, true);
        }
        state.bar = -1;
    }

    // ---------------- En takt framåt ----------------
    void advance() noexcept
    {
        const long bar = state.bar + 1;
        const int phrase = std::max (1, used.phraseBars);

        int arc; long arcStart; int arcLen;
        locate (bar, arc, arcStart, arcLen);
        if (arc != curArc && arc > 0)
        {
            buildArc (arc, secC, nSecC, arcCLen);
            beginArc (arc);
        }
        curArc = arc;
        state.arc = arc;
        state.arcStart = arcStart;
        state.arcBars = arcLen;
        const long local = bar - arcStart;

        const Section* secs = arc == 0 ? sec0 : secC;
        const int ns = arc == 0 ? nSec0 : nSecC;
        int si = 0;
        for (int i = ns - 1; i >= 0; --i) if (local >= secs[i].startBar) { si = i; break; }
        const float t = (float) (local - secs[si].startBar) / (float) std::max (1, secs[si].bars);
        const Phase ph = secs[si].phase;
        state.phase = ph;
        // VILLKOR: frasens sista takt blir oftast en fill, takten före ett dropp en virvelrulle
        state.barInPhrase = (int) (local % phrase);
        {
            Rng fr (hashOf (used.seed, (uint64_t) bar, 0xF111));
            state.fill = state.barInPhrase == phrase - 1 && bar > 0 && fr.chance (0.45f + 0.5f * used.kaos);
            state.preDrop = si + 1 < ns && secs[si + 1].phase == Phase::Drop && local + 1 == secs[si + 1].startBar;
            if (state.preDrop) state.fill = true;
        }

        const float eBase = energyOf (ph, t);
        const float shaped = 0.5f + (eBase - 0.5f) * secs[si].eMul + secs[si].eAdd;
        const float e = used.energyAuto ? std::clamp (shaped, 0.05f, 1.0f) : std::clamp (used.energyManual, 0.0f, 1.0f);
        state.energy = e;

        // Stilmix: ett spår per fras byter till den nya stilen (bas sist, kick först)
        if (state.nextStyle >= 0 && local % phrase == 0)
        {
            static const int order[] = { Kick, Perc, Click, Hat, Stab, Bass };
            const int k = (int) (local / phrase);
            if (k < 6) adoptLane (order[k], state.nextStyle);
            if (k == 2) setGlobalStyle (state.nextStyle);
            if (k >= 5) state.nextStyle = -1;
        }

        // GILLA-fästen
        while (used.pins != nullptr && pinIdx < used.numPins && used.pins[pinIdx].bar <= bar)
        {
            if (used.pins[pinIdx].bar == bar)
                for (int l = 0; l < kLanes; ++l) { base[l] = used.pins[pinIdx].lanes[l]; state.lanes[l] = base[l]; }
            ++pinIdx;
        }

        // Mutationer på frasgränser (aldrig takt 0)
        if (bar > 0 && bar % phrase == 0)
        {
            Rng r (hashOf (used.seed, (uint64_t) bar, 0x77));
            int n = 1;
            if (used.kaos > 0.55f && r.chance (used.kaos)) ++n;
            if (used.kaos > 0.85f && r.chance (used.kaos)) ++n;
            const bool tonal = (bar / phrase) % 4 == 3; // tonbyte högst var fjärde fras
            for (int i = 0; i < n; ++i)
                mutateOnce (r, used.kaos, tonal && i == 0, false);

            enforceBudget (e, r);

            // Antirepetition: har exakt denna fras låtit nyligen? Tvinga vidare.
            for (int tries = 0; tries < 3 && seenRecently (fingerprint()); ++tries)
                mutateOnce (r, std::max (0.5f, used.kaos), false, true);
            phraseFp[fpPos++ % 16] = fingerprint();

            // Hawtin-klipp: ett spår försvinner en hel fras och kommer tillbaka
            if (r.chance (gStyle->cutChance * (0.5f + used.kaos)))
            {
                static const int cuttable[] = { Hat, Click, Perc, Stab };
                const int l = cuttable[r.range (0, 3)];
                if (! used.locked[l]) { state.cutLane = l; state.cutUntil = bar + phrase; }
            }
        }
        if (bar >= state.cutUntil) state.cutLane = -1;

        // LÄNGD: spår med egen längd hålls på den, mönstret upprepas för att fylla ut
        for (int l = 0; l < kLanes; ++l)
        {
            const int L = used.effLen (l);
            if (L < 3) continue;
            if (state.lanes[l].length != L) fitLength (state.lanes[l], L);
            if (base[l].length != L) fitLength (base[l], L);
        }

        // Aktiva spår styrs av energi
        const bool drop = ph == Phase::Drop;
        state.active[Kick]  = ! drop && e > 0.12f;
        state.active[Hat]   = e > 0.28f;
        state.active[Click] = e > 0.2f;
        state.active[Perc]  = e > 0.55f || (ph == Phase::Tension);
        state.active[Bass]  = ! drop && e > 0.36f;
        state.active[Stab]  = true;
        if (state.cutLane >= 0) state.active[state.cutLane] = false;

        // Klang: slumpvandring varje takt + primtalscykler per spår
        Rng w (hashOf (used.seed, (uint64_t) bar, 0x3A));
        const float step = 0.025f * (0.4f + used.kaos);
        static const float primes[kLanes][kMacros] = {
            { 7, 23, 29, 31 }, { 11, 13, 37, 41 }, { 13, 17, 43, 47 },
            { 17, 19, 53, 59 }, { 19, 7, 61, 67 }, { 23, 11, 71, 73 } };
        for (int l = 0; l < kLanes; ++l)
        {
            for (int m = 0; m < kMacros; ++m)
            {
                if (! used.locked[l])
                {
                    float v = walk[l][m] + w.bi() * step;
                    v += ((m == 0 ? e : center[l][m]) - v) * (m == 0 ? 0.08f : 0.03f);
                    walk[l][m] = std::clamp (v, 0.0f, 1.0f);
                }
                const float lfo = used.locked[l] ? 0.0f : 0.07f * std::sin (6.2831853f * (float) bar / primes[l][m]);
                state.macro[l][m] = std::clamp (walk[l][m] + lfo, 0.0f, 1.0f);
            }
        }
        if (drop) state.macro[Stab][1] = std::max (state.macro[Stab][1], 0.8f); // dub-svans i droppet

        state.stabDrift = gStyle->microMax * (0.5f + 0.5f * std::sin (6.2831853f * (float) bar / 11.0f));
        state.swingMod = 0.12f * std::max (0.0f, (float) std::sin (6.2831853f * (float) bar / 13.0f));
        state.density = densityOf();
        state.bar = bar;
    }

    // Ny båge: kanske ny stil (granne) och ny grundton
    void beginArc (int arc) noexcept
    {
        Rng r (hashOf (used.seed, (uint64_t) arc, 0x5717));
        if (used.style < 0 && used.styleWander && state.style < kNumStyles && r.chance (0.7f))
        {
            const Style& cur = styleAt (state.style);
            const int nb = cur.near[r.range (0, 3)];
            if (nb >= 0 && nb < kNumStyles && nb != state.style) state.nextStyle = nb;
        }
        if (used.keyWander && r.chance (0.6f))
        {
            static const int moves[] = { 5, -5, 7, -7 };
            int s = state.rootShift + moves[r.range (0, 3)];
            while (s > 6) s -= 12;
            while (s < -5) s += 12;
            state.rootShift = s;
        }
    }

    // ---------------- Budget och minne ----------------
    int laneDensity (int l) const noexcept
    {
        const auto& g = state.lanes[l];
        return (g.count() * 16 + g.length / 2) / std::max (1, g.length);
    }

    int densityOf() const noexcept
    {
        int d = 0;
        for (int l = Hat; l < kLanes; ++l) d += laneDensity (l);
        return d;
    }

    void enforceBudget (float e, Rng& r) noexcept
    {
        const int budget = (int) std::lround (9.0f + 15.0f * e + 6.0f * used.kaos);
        state.budget = budget;
        for (int guard = 0; guard < 24 && densityOf() > budget; ++guard)
        {
            int worst = -1, wd = 0;
            for (int l : { (int) Hat, (int) Click, (int) Perc })
                if (! used.locked[l] && laneDensity (l) > wd) { wd = laneDensity (l); worst = l; }
            if (worst < 0) return;
            auto& g = state.lanes[worst];
            // ta bort den svagaste noten som inte hör till grunden; annars den svagaste
            int pick = -1, low = 999;
            for (int pass = 0; pass < 2 && pick < 0; ++pass)
                for (int i = 0; i < g.length; ++i)
                {
                    if (! g.steps[i].on) continue;
                    const bool inBase = i < base[worst].length && base[worst].steps[i].on;
                    if (pass == 0 && inBase) continue;
                    const int v = g.steps[i].vel + (r.chance (0.5f) ? 1 : 0);
                    if (v < low) { low = v; pick = i; }
                }
            if (pick < 0 || g.count() <= 1) return;
            g.steps[pick].on = false;
        }
    }

    uint64_t fingerprint() const noexcept
    {
        uint64_t h = 0x9E37;
        for (int l = 0; l < kLanes; ++l)
        {
            const auto& g = state.lanes[l];
            h = hashOf (h, (uint64_t) g.length, (uint64_t) l);
            for (int i = 0; i < g.length; ++i)
                if (g.steps[i].on) h = hashOf (h, (uint64_t) i, (uint64_t) (g.steps[i].note + 64));
        }
        return h;
    }

    bool seenRecently (uint64_t fp) const noexcept
    {
        const int n = std::min (fpPos, 16);
        for (int i = 0; i < n; ++i) if (phraseFp[i] == fp) return true;
        return false;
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

    void mutateOnce (Rng& r, float kaos, bool allowTonal, bool noHome) noexcept
    {
        float lw[kLanes];
        for (int l = 0; l < kLanes; ++l) lw[l] = (used.locked[l] || l == Kick) ? 0.0f : gStyle->laneWeight[l];
        const int lane = pickWeighted (r, lw);
        if (lane < 0) return;

        float ow[6];
        for (int i = 0; i < 6; ++i) ow[i] = gStyle->opWeight[i];
        if (! allowTonal && lane != Stab) ow[5] = 0.0f;
        const int op = pickWeighted (r, ow);

        auto& g = state.lanes[lane];

        // Gravitation: ju längre från grunden, desto troligare ett steg hemåt
        const int dist = distance (g, base[lane]);
        if (! noHome && r.chance (std::min (0.85f, (0.08f + 0.09f * (float) dist) * (1.2f - 0.6f * kaos))))
        {
            home (g, base[lane], r);
            return;
        }

        // steglås: ett steg får egen ton, egen längd eller kitets andra ljud
        if ((lane == Hat || lane == Click || lane == Perc) && r.chance (0.2f * (0.3f + kaos)))
        {
            toggleLock (g, r, lane);
            return;
        }

        // villkor: ett steg börjar spela bara varannan takt, var fjärde, eller bara i fills
        if (lane != Kick && lane != Bass && r.chance (0.22f * (0.3f + kaos)))
        {
            toggleCond (g, r);
            return;
        }

        // rullar: stilar med psykos i sig rullar oftare, och mer ju mer KAOS
        if ((lane == Hat || lane == Click || lane == Perc) && r.chance (gStyle->rolls * (0.35f + 0.65f * kaos)))
        {
            toggleRoll (g, r);
            return;
        }

        switch (op)
        {
            case 0: rotate (g, r.chance (0.5f) ? 1 : -1, lane); break;
            case 1: toggleGhost (g, r, lane); break;
            case 2: nudgeMicro (g, r, kaos, lane); break;
            case 3: changeLength (g, r, lane); break;
            case 4: changeProb (g, r, lane); break;
            case 5:
                if (lane == Stab) moveStab (g, r);
                else if (lane == Bass || lane == Perc) changeNote (g, r, lane);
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

    static void rotate (LaneGenome& g, int dir, int lane) noexcept
    {
        // bara polymeter-slingorna roteras; hats, bas och stab ligger kvar i sina rum
        if (lane != Perc && lane != Click) return;
        Step tmp[kMaxSteps];
        const int n = g.length;
        for (int i = 0; i < n; ++i) tmp[(i + dir + n) % n] = g.steps[i];
        for (int i = 0; i < n; ++i) g.steps[i] = tmp[i];
    }

    void toggleGhost (LaneGenome& g, Rng& r, int lane) const noexcept
    {
        const Style& ls = *laneStyle[lane];
        const int n = g.length;
        const int minHits = lane == Stab ? 0 : 1;
        const int maxHits = lane == Stab ? 2 : (lane == Bass ? 6 : n * 3 / 4);
        const int c = g.count();
        const bool add = c <= minHits || (c < maxHits && r.chance (0.55f));

        for (int tries = 0; tries < 24; ++tries)
        {
            const int i = r.range (0, n - 1);
            auto& s = g.steps[i];
            if (add)
            {
                if (s.on || ! slotAllowed (ls, lane, i)) continue;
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

    static void toggleLock (LaneGenome& g, Rng& r, int lane) noexcept
    {
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            if (s.lock != 0 && r.chance (0.5f)) { s.lock = 0; s.lockPitch = 0; s.lockDecay = 1.0f; return; }
            const int kind = r.range (0, lane == Click ? 1 : 2);
            if (kind == 0) { static const int8_t p[] = { -12, -7, -5, -2, 3, 7 }; s.lock |= 1; s.lockPitch = p[r.range (0, 5)]; }
            else if (kind == 1) { static const float d[] = { 0.3f, 0.5f, 1.8f, 2.6f }; s.lock |= 2; s.lockDecay = d[r.range (0, 3)]; }
            else s.lock |= 4;
            return;
        }
    }

    static void toggleCond (LaneGenome& g, Rng& r) noexcept
    {
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (s.cond != 0) { s.cond = 0; return; }
            if (s.on) { static const uint8_t pick[] = { 1, 2, 3, 3, 5 }; s.cond = pick[r.range (0, 4)]; return; }
            // ett tomt steg kan bli ett fill-slag
            if (r.chance (0.5f)) { s = Step {}; s.on = true; s.vel = (uint8_t) r.range (70, 100); s.cond = 4; return; }
        }
    }

    static void toggleRoll (LaneGenome& g, Rng& r) noexcept
    {
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.roll = s.roll > 1 ? 1 : (uint8_t) (r.chance (0.6f) ? 2 : (r.chance (0.6f) ? 3 : 4));
            return;
        }
    }

    void nudgeMicro (LaneGenome& g, Rng& r, float kaos, int lane) const noexcept
    {
        const float maxLate = std::max (0.02f, laneStyle[lane]->microMax);
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.micro = std::clamp (s.micro + r.bi() * maxLate * (0.3f + 0.5f * kaos), 0.0f, maxLate);
            return;
        }
    }

    // som resize, men när spåret blir längre upprepas mönstret i stället för att lämna tomt
    static void fitLength (LaneGenome& g, int newLen) noexcept
    {
        newLen = std::clamp (newLen, 3, kMaxSteps);
        const int old = std::max (1, g.length);
        for (int i = old; i < newLen; ++i) g.steps[i] = g.steps[i % old];
        g.length = newLen;
        if (g.count() == 0) { g.steps[0].on = true; g.steps[0].vel = 90; }
    }

    void changeLength (LaneGenome& g, Rng& r, int lane) const noexcept
    {
        if (used.effLen (lane) >= 3) return;   // användaren (eller TAJT) har bestämt längden
        const int row = lane == Hat ? 0 : (lane == Click ? 1 : (lane == Perc ? 2 : -1));
        if (row < 0) return;
        int opts[4], n = 0;
        for (int v : laneStyle[lane]->lens[row]) if (v >= 3) opts[n++] = v;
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

    void changeNote (LaneGenome& g, Rng& r, int lane) const noexcept
    {
        for (int tries = 0; tries < 16; ++tries)
        {
            auto& s = g.steps[r.range (0, g.length - 1)];
            if (! s.on) continue;
            s.note = laneStyle[lane]->scale[r.range (0, 7)];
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
            if (! slotAllowed (*laneStyle[Stab], Stab, to) || to == from) continue;
            if (from < 0) { g.steps[to] = Step {}; g.steps[to].on = true; g.steps[to].vel = 96; return; }
            const Step s = g.steps[from];
            g.steps[from] = Step {};
            g.steps[to] = s;
            return;
        }
    }
};

} // namespace kolv
