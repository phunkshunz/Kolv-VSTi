#pragma once

#include "Engine.h"

// KOLV: sekvensern.
// Fyra rader med EGEN längd (polymeter): toner, accent, slide och filter-lås.
// När raderna har olika längd glider de mot varandra och mönstret upprepar sig nästan aldrig.
// Plus fyra euklidiska banor som modulerar ljudet i sin egen rytm.
namespace kolv
{
constexpr int kMaxSteps = 32;
constexpr int kRows = 4;      // toner, accent, slide, filter-lås
constexpr int kEuclid = 4;

enum Row { RowNote, RowAccent, RowSlide, RowLock };

struct SeqPattern
{
    std::array<int, kRows> len { 16, 16, 16, 16 };
    std::array<bool, kMaxSteps> on {};
    std::array<int, kMaxSteps> semi {};      // -12..+24 från grundtonen
    std::array<bool, kMaxSteps> accent {};
    std::array<bool, kMaxSteps> slide {};
    std::array<float, kMaxSteps> lock {};    // filter-lås, -1..1 (= -3..+3 oktaver)

    static SeqPattern acidDefault()
    {
        SeqPattern p;
        const int semis[16]  = { 0, 0, 12, 0, 0, 3, 0, 7, 0, 0, 10, 12, 0, 0, 5, 3 };
        const bool ons[16]   = { 1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1 };
        const bool accs[13]  = { 1, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1, 0 };
        const bool slides[7] = { 0, 0, 1, 0, 0, 0, 1 };
        for (int i = 0; i < 16; ++i) { p.semi[(size_t) i] = semis[i]; p.on[(size_t) i] = ons[i]; }
        for (int i = 0; i < 13; ++i) p.accent[(size_t) i] = accs[i];
        for (int i = 0; i < 7; ++i) p.slide[(size_t) i] = slides[i];
        p.len = { 16, 13, 7, 16 };
        return p;
    }

    juce::String toString() const
    {
        juce::String s;
        for (auto l : len) s << l << ",";
        s << "|";
        for (int i = 0; i < kMaxSteps; ++i)
        {
            const auto k = (size_t) i;
            s << (on[k] ? 1 : 0) << ":" << semi[k] << ":" << (accent[k] ? 1 : 0) << ":" << (slide[k] ? 1 : 0)
              << ":" << juce::String (lock[k], 3) << ";";
        }
        return s;
    }

    static SeqPattern fromString (const juce::String& str)
    {
        SeqPattern p;
        const auto halves = juce::StringArray::fromTokens (str, "|", {});
        if (halves.size() != 2) return acidDefault();
        const auto lens = juce::StringArray::fromTokens (halves[0], ",", {});
        for (int r = 0; r < kRows && r < lens.size(); ++r)
            p.len[(size_t) r] = juce::jlimit (1, kMaxSteps, lens[r].getIntValue());
        const auto steps = juce::StringArray::fromTokens (halves[1], ";", {});
        for (int i = 0; i < kMaxSteps && i < steps.size(); ++i)
        {
            const auto f = juce::StringArray::fromTokens (steps[i], ":", {});
            if (f.size() < 5) continue;
            const auto k = (size_t) i;
            p.on[k] = f[0].getIntValue() != 0;
            p.semi[k] = juce::jlimit (-12, 24, f[1].getIntValue());
            p.accent[k] = f[2].getIntValue() != 0;
            p.slide[k] = f[3].getIntValue() != 0;
            p.lock[k] = juce::jlimit (-1.0f, 1.0f, f[4].getFloatValue());
        }
        return p;
    }
};

// Euklidisk rytm: "slag" utspridda så jämnt som möjligt över "steg".
inline bool euclidHit (int steps, int hits, int rotation, long index) noexcept
{
    if (steps <= 0 || hits <= 0) return false;
    hits = juce::jmin (hits, steps);
    const long i = (((index - rotation) % steps) + steps) % steps;
    return (i * hits) % steps < hits;
}

struct EuclidSettings { int target = 0, steps = 16, hits = 4, rotation = 0; };

class Sequencer
{
public:
    void reset() { pos = 0.0; }

    // aktuell position per rad, för GUI:t
    std::array<std::atomic<int>, kRows> rowStep {};
    std::array<std::atomic<int>, kEuclid> euclidStep {};

    // Kör ett block. emit(offset, fn) anropas i tidsordning; fn gör något med motorn.
    template <typename Emit>
    void process (int numSamples, double sampleRate, double bpm, double hostPpq,
                  const SeqPattern& p, const std::array<EuclidSettings, kEuclid>& eu,
                  int rootNote, int transpose, float gate, float swing, Emit&& emit)
    {
        const double sps = sampleRate * 60.0 / bpm / 4.0; // samples per 16-del
        if (hostPpq >= 0.0) pos = hostPpq * 4.0;
        const double pos0 = pos, pos1 = pos0 + numSamples / sps;
        const double sw = 0.33 * swing; // udda 16-delar skjuts bakåt

        auto startOf = [sw] (long s) { return (double) s + ((s & 1) ? sw : 0.0); };
        auto offsetOf = [&] (double t) { return juce::jlimit (0, numSamples - 1, (int) ((t - pos0) * sps)); };
        auto inBlock = [&] (double t) { return t >= pos0 && t < pos1; };
        auto at = [&p] (Row r, long s) { return (size_t) (((s % p.len[(size_t) r]) + p.len[(size_t) r]) % p.len[(size_t) r]); };

        for (long s = (long) std::floor (pos0) - 2; (double) s < pos1 + 1.0; ++s)
        {
            const double t = startOf (s);
            const auto ni = at (RowNote, s), pi = at (RowNote, s - 1);
            const bool on = p.on[ni];
            const bool prevOn = p.on[pi];
            const bool prevSlide = p.slide[at (RowSlide, s - 1)];
            const bool slide = p.slide[at (RowSlide, s)];

            if (inBlock (t))
            {
                const int off = offsetOf (t);
                for (size_t r = 0; r < (size_t) kRows; ++r) rowStep[r].store ((int) at ((Row) r, s));

                // euklidiska banor slår på sina egna steg
                for (int l = 0; l < kEuclid; ++l)
                {
                    const auto& e = eu[(size_t) l];
                    euclidStep[(size_t) l].store ((int) (((s % e.steps) + e.steps) % e.steps));
                    if (e.target != 0 && euclidHit (e.steps, e.hits, e.rotation, s))
                        emit (off, [l] (Engine& en) { en.laneHit (l); });
                }

                const bool tie = prevOn && prevSlide;
                if (on)
                {
                    const int note = juce::jlimit (0, 127, rootNote + transpose + p.semi[ni]);
                    const bool acc = p.accent[at (RowAccent, s)];
                    const float lk = p.lock[at (RowLock, s)];
                    emit (off, [note, acc, tie, lk] (Engine& en) { en.trigger (note, acc, tie, acc ? 1.0f : 0.8f, lk); });
                }
                else if (tie)
                    emit (off, [] (Engine& en) { en.release(); });
            }

            // tonen släpps efter gate-tiden, om den inte glider in i nästa steg
            // (aldrig senare än strax före nästa steg, så att släppet inte klipper nästa ton)
            const double offT = juce::jmin (t + juce::jlimit (0.05, 0.98, (double) gate), startOf (s + 1) - 0.02);
            if (on && ! slide && inBlock (offT))
                emit (offsetOf (offT), [] (Engine& en) { en.release(); });
        }
        pos = pos1;
    }

private:
    double pos = 0.0;
};
} // namespace kolv
