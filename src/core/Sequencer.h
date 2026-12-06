#pragma once
// KOLV — SEKVENSERAREN
// Översätter host-positionen (PPQ) till sampelexakta händelser. Allt räknas från PPQ,
// så KOLV ligger sampelexakt i synk med Bitwig — även vid loopar och hopp.

#include "Conductor.h"
#include <cmath>

namespace kolv
{

struct Event
{
    int offset = 0;     // sampel in i blocket
    int lane = 0;
    int note = 0;       // MIDI-not
    float vel = 1.0f;   // 0..1
    bool accent = false;
    int gate = 0;       // längd i sampel
    float detune = 0.0f; // SVAJ: halvtoner för just det här slaget (sampelmotorn)
    float decayMul = 1.0f; // STEGLÅS: längd gånger
};

constexpr int kMaxEvents = 256;

struct Transport
{
    bool playing = false;
    double ppq = 0.0;     // position vid blockets början, i fjärdedelar
    double bpm = 126.0;
    double sampleRate = 44100.0;
    int numSamples = 0;
};

class Sequencer
{
public:
    Settings settings;
    int rootNote = 43;   // G1
    float swing = 0.0f;  // 0..1 → upp till 0.25 steg sent på udda 16-delar (plus stilens egen swing)

    // GROOVE (GLAPP + TOMRUM): mikrotiming och tomrum. Allt noll = exakt som KOLV 1.4.
    struct Groove
    {
        float dragMs[kLanes] {};   // GLAPP DRAG per spår: -15 (före) .. +40 ms (efter)
        float luft = 0.0f;         // TOMRUM LUFT: tar bort slag men behåller ankarna (0..1)
        float otakt = 0.0f;        // PERFEKT OTAKT: varje position får en egen fast förskjutning, samma varje takt (0..1)
        float troghet = 0.0f;      // GLAPP TRÖGHET: slag efter slag på samma spår kommer allt senare (0..1)
        float bana = 0.0f;         // GLAPP BANA: timingen kretsar långsamt över 8 takter (0..1)
        bool active() const noexcept { if (luft > 0 || otakt > 0 || troghet > 0 || bana > 0) return true; for (float d : dragMs) if (d != 0) return true; return false; }
    } groove;

    // NAV: BETONG berättar hur det svänger. on = false: allt som förut.
    struct Nav
    {
        bool on = false;
        bool muteKick = false;     // BETONG har kicken: KOLVs egen tystnar
        float swing = 0.0f;        // BETONGs swing 0..0,75 (andel av ett halvt steg, som i BETONG)
        float pocketMs = 0.0f;     // BETONGs släp, för allt utom kick och bas
        float kickMs = 0.0f;       // BETONGs kicks släp, för kick och bas (de sitter ihop)
        uint32_t kickMask = 0;     // var BETONGs kick slår i takten (16 bitar)
    } nav;
    // Var BETONGs kick slår i det senaste blocket (sampel in i blocket): pumpen och mullret följer dem.
    int ghostCount = 0;
    int ghostAt[32] {};

    // Fyller events (sorterade på offset). Returnerar antal.
    int process (const Transport& tp, Event* out) noexcept
    {
        int n = 0;
        ghostCount = 0;
        if (! tp.playing || tp.numSamples <= 0 || tp.bpm <= 1.0 || tp.sampleRate <= 0.0)
        {
            wasPlaying = false;
            return 0;
        }

        const double stepsPerSample = tp.bpm / 60.0 * 4.0 / tp.sampleRate;
        double p0 = tp.ppq * 4.0;
        // Kontinuitet: ligger host-positionen (nästan) där förra blocket slutade, använd exakt
        // samma gräns — annars kan en not på en blockgräns tappas eller spelas dubbelt.
        if (wasPlaying && std::fabs (p0 - lastP1) < 1.0e-3) p0 = lastP1;
        const double p1 = p0 + stepsPerSample * tp.numSamples;
        lastP1 = p1;
        wasPlaying = true;

        // Kandidatsteg: allt som kan landa i [p0, p1) efter senförskjutning (max 0.45 + 0.25 + stabdrift)
        constexpr double maxLate = 1.6;    // stil + sväng + GROOVE kan skjuta ett slag nästan ett steg sent
        constexpr double maxEarly = 0.4;   // GROOVE DRAG kan lägga ett slag före rutnätet
        const long k0 = (long) std::floor (p0 - maxLate);
        const long k1 = (long) std::floor (p1 + maxEarly);
        const double stepsPerMs = tp.bpm / 60.0 * 4.0 / 1000.0;

        for (long k = std::max (0L, k0); k <= k1; ++k)
        {
            // NAV: BETONGs kick som ett "spöke" (spelar inget, men pumpen och mullret viker undan)
            if (nav.on && ((nav.kickMask >> (k % 16)) & 1u) != 0 && ghostCount < 32)
            {
                const double t = (double) k + (double) std::clamp (nav.kickMs, 0.0f, 60.0f) * stepsPerMs;
                if (t >= p0 && t < p1) ghostAt[ghostCount++] = std::clamp ((int) ((t - p0) / stepsPerSample), 0, tp.numSamples - 1);
            }
            const long bar = k / 16;
            const BarState& st = stateFor (bar);

            for (int l = 0; l < kLanes; ++l)
            {
                if (! st.active[l]) continue;
                const auto& g = st.lanes[l];
                const int idx = (int) (k % g.length); // polymeter: löper över taktgränser
                Step s = g.steps[idx];
                const int inBar = (int) (k % 16);

                // VILLKOR på steget
                if (s.on && s.cond != 0)
                {
                    const long b = bar;
                    bool play = true;
                    switch (s.cond)
                    {
                        case 1: play = (b & 1) == 0; break;
                        case 2: play = (b & 1) == 1; break;
                        case 3: play = (b & 3) == 3; break;
                        case 4: play = st.fill; break;
                        case 5: play = ! st.fill; break;
                        default: break;
                    }
                    if (! play) s.on = false;
                }

                // EGEN: användarens steg (16 per takt) tar över; inga villkor, rullar, fills eller glidning
                const bool own = settings.userOn[l];
                if (own)
                {
                    const uint32_t m = settings.userSteps[l];
                    if ((m >> inBar) & 1u)
                    {
                        if (! s.on || s.vel < 60) s.vel = 100;
                        s.on = true; s.roll = 1; s.prob = 1.0f; s.cond = 0; s.micro = 0.0f;
                        s.accent = ((m >> (16 + inBar)) & 1u) != 0;
                        if (s.accent && s.vel < 118) s.vel = 118;
                    }
                    else s.on = false;
                }

                // FILL: andra halvan av frasens sista takt fylls med spöknoter och rullar
                if (! own && st.fill && inBar >= 8 && (l == Hat || l == Click || l == Perc))
                {
                    Rng f (hashOf (settings.seed, (uint64_t) k, (uint64_t) l + 555));
                    const float kaosF = 0.3f + 0.7f * settings.kaos;
                    if (! s.on && f.chance (0.3f * kaosF)) { s = Step {}; s.on = true; s.vel = (uint8_t) (52 + inBar * 2); }
                    else if (s.on && s.roll == 1 && f.chance (0.4f * kaosF)) s.roll = (uint8_t) (inBar >= 14 ? 3 : 2);
                }
                // FÖRE DROPP: virvelrulle på click som växer genom andra halvan
                if (! own && st.preDrop && l == Click && inBar >= 8)
                {
                    s = Step {}; s.on = true;
                    s.roll = (uint8_t) (inBar >= 14 ? 4 : (inBar >= 12 ? 3 : 2));
                    s.vel = (uint8_t) std::clamp (50 + (inBar - 8) * 10, 40, 124);
                }
                if (! s.on) continue;
                if (nav.on && nav.muteKick && l == Kick) continue;

                if (s.prob < 0.999f)
                {
                    Rng r (hashOf (settings.seed, (uint64_t) k, (uint64_t) l + 991));
                    if (! r.chance (s.prob)) continue;
                }

                // TOMRUM LUFT: tunnar ut, men aldrig kicken, accenter eller taktslagen (ankarna)
                if (! own && groove.luft > 0.0f && l != Kick && ! s.accent)
                {
                    const bool anchor = (inBar % 4) == 0 || (l == Bass && inBar == g.length / 4);
                    const float weight = anchor ? 0.15f : (s.vel < 70 ? 1.0f : 0.6f);
                    Rng r (hashOf (settings.seed, (uint64_t) k, (uint64_t) l + 4242));
                    if (r.chance (groove.luft * 0.7f * weight)) continue;
                }

                double late = s.micro;
                if (settings.tight || own)
                {
                    // TAJT: rakt på rutnätet, bara användarens SVÄNG-ratt får dra udda 16-delar
                    late = ((k & 1) == 1 && l != Kick) ? 0.25 * std::min (1.0f, swing) : 0.0;
                }
                else if (nav.on)
                {
                    // NAV: BETONGs swing i stället för KOLVs egen, och BETONGs släp
                    if ((k & 1) == 1 && l != Kick) late += 0.5 * std::clamp (nav.swing, 0.0f, 0.75f);
                    late += (double) std::clamp (l == Kick || l == Bass ? nav.kickMs : nav.pocketMs, 0.0f, 60.0f) * stepsPerMs;
                }
                else if ((k & 1) == 1 && l != Kick) late += 0.25 * std::min (1.0f, swing + settings.styleRef (st.style).swing + st.swingMod);
                if (l == Stab && ! settings.tight && ! own) late += st.stabDrift;
                if (groove.active() && ! settings.tight && ! own)
                {
                    double ms = groove.dragMs[l];
                    if (l != Kick)
                    {
                        // PERFEKT OTAKT: samma lilla fel på samma plats varje takt (+-10 ms), som en noga inspelad människa
                        const uint64_t h = hashOf (settings.seed ^ 0x0711u, (uint64_t) inBar, (uint64_t) l);
                        ms += groove.otakt * 10.0 * (((double) (h & 0xffff) / 65535.0) * 2.0 - 1.0);
                        // TRÖGHET: föregående steg på spåret spelade -> det här kommer senare
                        if (g.steps[(idx + g.length - 1) % g.length].on) ms += groove.troghet * 9.0;
                        // BANA: långsam cirkel över 8 takter, olika fas per spår
                        ms += groove.bana * 7.0 * std::sin (6.2831853 * ((double) k / 128.0) + l * 1.1);
                    }
                    late += ms * stepsPerMs;
                }
                late = std::clamp (late, -maxEarly, maxLate - 0.05);

                // en rulle delar steget i 2–4 slag; varje slag lite svagare, sista lite starkare igen
                int roll = std::clamp ((int) s.roll, 1, 4);
                if (settings.tight || own)
                {
                    // TAJT: inga rullar på hats/perc, och aldrig tre slag (triol) i ett steg
                    if (l == Hat || l == Perc) roll = 1;
                    else if (roll == 3) roll = 2;
                }
                for (int j = 0; j < roll; ++j)
                {
                    const double t = (double) k + late + (double) j / roll * (1.0 - std::clamp (late, 0.0, 0.5));
                    if (t < p0 || t >= p1) continue;
                    if (n >= kMaxEvents) return n;

                    Event e;
                    e.offset = std::clamp ((int) ((t - p0) / stepsPerSample), 0, tp.numSamples - 1);
                    e.lane = l;
                    e.accent = s.accent && j == 0;
                    const float rv = roll == 1 ? 1.0f : (j == roll - 1 ? 0.9f : 1.0f - 0.22f * (float) j);
                    e.vel = std::clamp (velocityFor (l, s, st) * rv, 0.05f, 1.0f);
                    e.note = noteFor (l, s, st);
                    e.gate = (int) (gateSteps (l, s) / roll / stepsPerSample);
                    e.detune = detuneFor (l, k, idx);
                    if (s.lock & 1) e.detune += (float) s.lockPitch;
                    if (s.lock & 2) e.decayMul = s.lockDecay;
                    if (s.lock & 4) { e.accent = true; if (l == Hat) e.note = 46; }
                    if (l == Stab) e.note += stabShift (k);
                    out[n++] = e;
                }
            }
        }

        // insättningssortering (få händelser per block)
        for (int i = 1; i < n; ++i)
        {
            Event x = out[i];
            int j = i - 1;
            while (j >= 0 && out[j].offset > x.offset) { out[j + 1] = out[j]; --j; }
            out[j + 1] = x;
        }

        // Uppdatera "nu"-tillståndet till taktens början där blocket slutar
        current = stateFor ((long) std::floor (p1) / 16);
        return n;
    }

    const BarState& now() const noexcept { return current; }

    // Anropas när seed/fras/låtlängd ändrats: allt beräknas om från takt 0.
    void invalidate() noexcept { cache[0].bar = cache[1].bar = -2; }
    Conductor& conductor() noexcept { return cond; }

    static int noteForLane (int lane) noexcept
    {
        static const int n[] = { 36, 42, 37, 75, 43, 55 };
        return n[std::clamp (lane, 0, kLanes - 1)];
    }

private:
    Conductor cond;
    BarState cache[2];
    BarState current;
    bool wasPlaying = false;
    double lastP1 = 0.0;

    const BarState& stateFor (long bar) noexcept
    {
        auto& slot = cache[bar & 1];
        if (slot.bar != bar)
            slot = cond.stateForBar (bar, settings);
        return slot;
    }

    // SVAJ: perc och click får toner ur en mörk skala, samma steg får samma ton genom hela frasen,
    // och varje fras kan byta tonart. Hats svajar lite, allt vandrar långsamt som ett band.
    float detuneFor (int l, long k, int idx) const noexcept
    {
        const float sv = std::clamp (settings.svaj, 0.0f, 1.0f);
        if (sv <= 0.001f || l == Kick || l == Bass || l == Stab) return 0.0f;
        static const float scale[8] = { 0.0f, -2.0f, -5.0f, -7.0f, 3.0f, -12.0f, 1.0f, -4.0f };   // moll med frygisk sekund
        const long phrase = k / (16L * std::max (1, settings.phraseBars));
        Rng r (hashOf ((uint64_t) settings.seed ^ 0x5A5Aull, (uint64_t) (phrase * 64 + idx), (uint64_t) l + 77));
        float d = 0.0f;
        if (l == Perc || l == Click)
        {
            if (r.chance (sv)) d = scale[r.range (0, l == Perc ? 7 : 4)];
            Rng q (hashOf ((uint64_t) settings.seed ^ 0x7777ull, (uint64_t) phrase, (uint64_t) l));
            if (q.chance (sv * 0.6f)) d += scale[q.range (0, 3)];
        }
        else if (l == Hat) d = r.bi() * 0.9f * sv;
        static const double rate[kLanes] = { 0.0, 0.37, 0.23, 0.29, 0.0, 0.17 };
        d += (float) (std::sin ((double) k / 16.0 * rate[l] * 6.283185307 + l * 1.7) * 0.3 * sv);
        return d;
    }

    int stabShift (long k) const noexcept
    {
        const float sv = std::clamp (settings.svaj, 0.0f, 1.0f);
        if (sv <= 0.001f) return 0;
        const long phrase = k / (16L * std::max (1, settings.phraseBars));
        Rng q (hashOf ((uint64_t) settings.seed ^ 0x9191ull, (uint64_t) phrase, 5));
        static const int shift[5] = { 0, -2, -5, 3, -7 };
        return q.chance (sv * 0.5f) ? shift[q.range (0, 4)] : 0;
    }

    float velocityFor (int l, const Step& s, const BarState& st) const noexcept
    {
        float v = (float) s.vel / 127.0f;
        if (l == Hat) v *= 0.75f + 0.35f * st.energy;
        if (l == Perc) v *= 0.6f + 0.4f * st.energy;
        return std::clamp (v, 0.05f, 1.0f);
    }

    int noteFor (int l, const Step& s, const BarState& st) const noexcept
    {
        switch (l)
        {
            case Bass: return std::clamp (rootNote + st.rootShift + s.note, 24, 72);
            case Perc: return std::clamp (75 + s.note, 40, 110); // perc-melodi (Perlon)
            case Stab: return std::clamp (rootNote + st.rootShift + 12, 36, 84); // ackordets grundton, motorn bygger m7
            case Hat:  return s.accent ? 46 : 42;
            default:   return noteForLane (l);
        }
    }

    static double gateSteps (int l, const Step& s) noexcept
    {
        switch (l)
        {
            case Bass: return 0.8;
            case Stab: return 1.0;
            case Hat:  return s.accent ? 1.0 : 0.3;
            case Kick: return 1.0;
            default:   return 0.25;
        }
    }
};

} // namespace kolv
