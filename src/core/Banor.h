#pragma once
// KOLV — BANOR (från den gamla KOLV-synten)
// Åtta euklidiska banor med egen takt som rycker i ljudet, helt oberoende av dirigentens mönster.
// Varje bana slår "slag av steg" (t.ex. 5 av 16) i sin takt och skickar en puls som klingar av.
// Pulsen styr ett MÅL på ett SPÅR: filter, ton, eko-kast, kross, hacka, stutter, makro M1–M4
// (även rattar i inladdade VST:er) eller roterar nästa bana.
//
// Banorna räknas fram ur host-positionen, så de ligger i takt och landar likadant när man spolar.
// Bara ROTERA NÄSTA har ett minne (den knuffar nästa bana), och det nollas vid stopp och hopp.

#include "Sequencer.h"
#include <algorithm>
#include <cmath>

namespace kolv
{

constexpr int kBanor = 8;
constexpr int kBanaChunk = 512;

enum BanaTarget : int { BOff = 0, BFilter, BTon, BEko, BKross, BHacka, BStutter, BM1, BM2, BM3, BM4, BRotate, kNumBanaTargets };

inline const char* banaTargetName (int t) noexcept
{
    static const char* n[kNumBanaTargets] = { "Av", "Filter", "Ton", "Eko-kast", "Kross", "Hacka", "Stutter",
                                              "M1", "M2", "M3", "M4", "Rotera nästa" };
    return (t >= 0 && t < kNumBanaTargets) ? n[t] : "?";
}

// Takter: längd i 16-delar per steg. 1/32, 1/16, 1/8, 1/4, 1/16T, 1/8T, 3/16, 5/16, 5-del
constexpr int kNumBanaRates = 9;
inline const char* banaRateName (int r) noexcept
{
    static const char* n[kNumBanaRates] = { "1/32", "1/16", "1/8", "1/4", "1/16T", "1/8T", "3/16", "5/16", "5-del" };
    return n[std::clamp (r, 0, kNumBanaRates - 1)];
}
inline double banaRateSteps (int r) noexcept
{
    static const double v[kNumBanaRates] = { 0.5, 1.0, 2.0, 4.0, 2.0 / 3.0, 4.0 / 3.0, 3.0, 5.0, 0.8 };
    return v[std::clamp (r, 0, kNumBanaRates - 1)];
}

constexpr int kBanaAllLanes = kLanes; // spårval "ALLA"

inline bool euclidHit (int steps, int hits, int rotation, long index) noexcept
{
    if (steps <= 0 || hits <= 0) return false;
    hits = std::min (hits, steps);
    const long i = (((index - rotation) % steps) + steps) % steps;
    return (i * hits) % steps < hits;
}

struct BanaSettings
{
    int target = BOff;
    int lane = 0;        // 0..5 eller kBanaAllLanes
    int steps = 16, hits = 4, rot = 0, rate = 1;
    float depth = 0.7f;  // -1..1
    float decay = 0.35f; // 0..1
    bool actsOn (int l) const noexcept { return target != BOff && (lane == l || lane == kBanaAllLanes); }
};

class Banor
{
public:
    BanaSettings set[kBanor];

    // Utdata för senaste process(): kuvert per sampel och slagens positioner
    float env[kBanor][kBanaChunk] {};
    int hitOffset[kBanor][16] {};
    int numHits[kBanor] {};
    long stepIndexNow[kBanor] {}; // för GUI:t
    float level[kBanor] {};       // kuvertet i slutet av blocket, för GUI:t

    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() noexcept
    {
        for (int k = 0; k < kBanor; ++k) { e[k] = 0.0f; extraRot[k] = 0; last[k] = -1; }
    }
    int extraRotation (int k) const noexcept { return extraRot[k]; }

    void process (bool playing, double ppq, double bpm, int n) noexcept
    {
        n = std::clamp (n, 0, kBanaChunk);
        const double ppqPerSample = bpm / 60.0 / sr;
        if (! playing)
        {
            if (wasPlaying) reset();
            wasPlaying = false;
            for (int k = 0; k < kBanor; ++k) { numHits[k] = 0; decayOnly (k, n); }
            return;
        }
        // hopp i tidslinjen: nolla minnet (ROTERA NÄSTA)
        if (wasPlaying && std::abs (ppq - expectPpq) > 0.05) for (int k = 0; k < kBanor; ++k) { extraRot[k] = 0; last[k] = -1; }
        wasPlaying = true;
        expectPpq = ppq + n * ppqPerSample;

        for (int k = 0; k < kBanor; ++k)
        {
            numHits[k] = 0;
            const auto& s = set[k];
            const float dsec = 0.015f + 1.2f * s.decay * s.decay;
            coef[k] = std::exp (-6.9f / (float) std::max (1.0, dsec * sr));
            if (s.target == BOff) { decayOnly (k, n); continue; }

            const double stepLen = banaRateSteps (s.rate) / 4.0; // i kvartsnoter
            long idx = (long) std::floor (ppq / stepLen);
            stepIndexNow[k] = idx;
            // första steget kan börja i det här blocket
            double boundary = (double) idx * stepLen;
            if (boundary < ppq - 1.0e-9) { ++idx; boundary = (double) idx * stepLen; }

            int i = 0;
            float x = e[k];
            while (i < n)
            {
                const int at = (int) std::ceil ((boundary - ppq) / ppqPerSample - 1.0e-9);
                const int stop = std::clamp (at, i, n);
                for (; i < stop; ++i) { env[k][i] = x; x *= coef[k]; }
                if (at >= n) break;
                // steg idx börjar vid sampel 'at'
                if (idx != last[k])
                {
                    last[k] = idx;
                    const int rot = s.rot + extraRot[k];
                    if (euclidHit (s.steps, s.hits, rot, idx))
                    {
                        x = 1.0f;
                        if (numHits[k] < 16) hitOffset[k][numHits[k]++] = stop;
                        if (s.target == BRotate) extraRot[(k + 1) % kBanor] = (extraRot[(k + 1) % kBanor] + 1) % 64;
                    }
                }
                stepIndexNow[k] = idx;
                ++idx;
                boundary = (double) idx * stepLen;
            }
            e[k] = x;
            level[k] = x;
        }
    }

    // Summan av alla banors pulser med ett visst mål på ett spår, vid sampel i (djup inräknat)
    float mod (int target, int lane, int i) const noexcept
    {
        float m = 0.0f;
        for (int k = 0; k < kBanor; ++k)
            if (set[k].target == target && set[k].actsOn (lane)) m += env[k][i] * set[k].depth;
        return m;
    }
    bool any (int target, int lane) const noexcept
    {
        for (int k = 0; k < kBanor; ++k)
            if (set[k].target == target && set[k].actsOn (lane)) return true;
        return false;
    }

private:
    double sr = 44100.0, expectPpq = 0.0;
    bool wasPlaying = false;
    float e[kBanor] {}, coef[kBanor] {};
    int extraRot[kBanor] {};
    long last[kBanor] {};

    void decayOnly (int k, int n) noexcept
    {
        float x = e[k];
        for (int i = 0; i < n; ++i) { env[k][i] = x; x *= 0.999f; }
        e[k] = x < 1.0e-4f ? 0.0f : x;
        level[k] = e[k];
    }
};

} // namespace kolv
