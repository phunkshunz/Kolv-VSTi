#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <algorithm>
#include <cmath>

// KOLV: sekvensern.
// Sex rader, och VARJE rad har egen längd, egen takt och egen riktning:
//   TON, ACCENT, SLIDE, FILTER-LÅS, CHANS och RATCHET.
// Raderna glider mot varandra och mönstret upprepar sig nästan aldrig.
// Plus åtta euklidiska banor med egen takt som modulerar ljudet.
namespace kolv
{
constexpr int kMaxSteps = 32;
constexpr int kRows = 6;
constexpr int kEuclid = 8;

enum Row { RowNote, RowAccent, RowSlide, RowLock, RowChance, RowRatchet };

// Takter: hur många 16-delar ett steg är.  1/32, 1/16, 1/8, 1/4, 1/16T, 1/8T, 3/16, 5/16, 5-del
constexpr int kNumRates = 9;
inline const char* rateName (int r)
{
    static const char* n[kNumRates] = { "1/32", "1/16", "1/8", "1/4", "1/16T", "1/8T", "3/16", "5/16", "5-del" };
    return n[juce::jlimit (0, kNumRates - 1, r)];
}
inline double rateSteps (int r) // längd i 16-delar
{
    static const double v[kNumRates] = { 0.5, 1.0, 2.0, 4.0, 2.0 / 3.0, 4.0 / 3.0, 3.0, 5.0, 0.8 };
    return v[juce::jlimit (0, kNumRates - 1, r)];
}

// Riktningar
constexpr int kNumDirs = 4;
inline const char* dirName (int d)
{
    static const char* n[kNumDirs] = { "\xe2\x86\x92", "\xe2\x86\x90", "\xe2\x86\x94", "?" }; // → ← ↔ ?
    return n[juce::jlimit (0, kNumDirs - 1, d)];
}

inline juce::uint32 hash32 (juce::uint32 x) noexcept
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}

// Vilket steg i raden som spelas vid räknare i (fram, bak, pendel eller slump).
inline int rowIndex (long i, int len, int dir, int salt) noexcept
{
    if (len <= 1) return 0;
    switch (dir)
    {
        case 1: return len - 1 - (int) (((i % len) + len) % len);
        case 2:
        {
            const long period = 2L * len - 2;
            const int k = (int) (((i % period) + period) % period);
            return k < len ? k : (int) period - k;
        }
        case 3: return (int) (hash32 ((juce::uint32) i * 2654435761U + (juce::uint32) salt * 40503U) % (juce::uint32) len);
        default: return (int) (((i % len) + len) % len);
    }
}

struct SeqPattern
{
    std::array<int, kRows> len  { 16, 16, 16, 16, 16, 16 };
    std::array<int, kRows> rate { 1, 1, 1, 1, 1, 1 };
    std::array<int, kRows> dir  { 0, 0, 0, 0, 0, 0 };
    std::array<bool, kMaxSteps> on {};
    std::array<int, kMaxSteps> semi {};      // -12..+24 från grundtonen
    std::array<bool, kMaxSteps> accent {};
    std::array<bool, kMaxSteps> slide {};
    std::array<float, kMaxSteps> lock {};    // filter-lås, -1..1 (= -3..+3 oktaver)
    std::array<float, kMaxSteps> chance {};  // 0..1
    std::array<int, kMaxSteps> ratchet {};   // 1..4

    SeqPattern() { chance.fill (1.0f); ratchet.fill (1); }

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
        // lite chans och ratchet från start, så att det lever
        const float ch[11] = { 1, 1, 1, 1, 1, 1, 0.6f, 1, 1, 1, 0.75f };
        for (int i = 0; i < 11; ++i) p.chance[(size_t) i] = ch[i];
        p.ratchet[(size_t) 8] = 2;
        p.len = { 16, 13, 7, 16, 11, 9 };
        return p;
    }

    juce::String toString() const
    {
        juce::String s ("v2|");
        for (int r = 0; r < kRows; ++r) s << len[(size_t) r] << "," << rate[(size_t) r] << "," << dir[(size_t) r] << ";";
        s << "|";
        for (int i = 0; i < kMaxSteps; ++i)
        {
            const auto k = (size_t) i;
            s << (on[k] ? 1 : 0) << ":" << semi[k] << ":" << (accent[k] ? 1 : 0) << ":" << (slide[k] ? 1 : 0)
              << ":" << juce::String (lock[k], 3) << ":" << juce::String (chance[k], 3) << ":" << ratchet[k] << ";";
        }
        return s;
    }

    static SeqPattern fromString (const juce::String& str)
    {
        SeqPattern p;
        const auto parts = juce::StringArray::fromTokens (str, "|", {});
        const bool v2 = parts.size() == 3 && parts[0] == "v2";
        if (! v2 && parts.size() != 2) return acidDefault();

        if (v2)
        {
            const auto rows = juce::StringArray::fromTokens (parts[1], ";", {});
            for (int r = 0; r < kRows && r < rows.size(); ++r)
            {
                const auto f = juce::StringArray::fromTokens (rows[r], ",", {});
                if (f.size() < 3) continue;
                p.len[(size_t) r] = juce::jlimit (1, kMaxSteps, f[0].getIntValue());
                p.rate[(size_t) r] = juce::jlimit (0, kNumRates - 1, f[1].getIntValue());
                p.dir[(size_t) r] = juce::jlimit (0, kNumDirs - 1, f[2].getIntValue());
            }
        }
        else
        {
            const auto lens = juce::StringArray::fromTokens (parts[0], ",", {});
            for (int r = 0; r < 4 && r < lens.size(); ++r)
                p.len[(size_t) r] = juce::jlimit (1, kMaxSteps, lens[r].getIntValue());
        }

        const auto steps = juce::StringArray::fromTokens (parts[v2 ? 2 : 1], ";", {});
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
            if (f.size() >= 7)
            {
                p.chance[k] = juce::jlimit (0.0f, 1.0f, f[5].getFloatValue());
                p.ratchet[k] = juce::jlimit (1, 4, f[6].getIntValue());
            }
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

// Banornas mål. De flesta styr ljudet; ROTERA NÄSTA styr nästa bana.
enum LaneTarget { LaneOff, LaneCutoff, LaneReso, LaneRost, LaneDecay, LaneAccent, LanePitch,
                  LaneEcho, LaneCrush, LaneFold, LaneChop, LaneRotateNext, kNumLaneTargets };

inline juce::StringArray laneTargetNames()
{
    return { "Av", "Cutoff", "Resonans", "ROST", "Decay", "Accent", "Ton", "Eko", "Kross", "Veck", "Hacka",
             juce::String::fromUTF8 ("Rotera nästa") };
}

struct EuclidSettings { int target = 0, steps = 16, hits = 4, rotation = 0, rate = 1; };

// En händelse som sekvensern vill att motorn gör, vid en viss sample.
struct SeqEvent
{
    enum Kind { NoteOn, NoteOff, LaneHit };
    int offset = 0;
    Kind kind = NoteOn;
    int note = 0;
    bool accent = false, tie = false;
    float lock = 0.0f;
    int lane = 0;
    double t = 0.0;
};

class Sequencer
{
public:
    static constexpr int kMaxEvents = 512;

    void reset() { pos = 0.0; for (auto& r : extraRot) r.store (0); }
    double position() const noexcept { return pos; } // i 16-delar

    // för GUI:t
    std::array<std::atomic<int>, kRows> rowStep {};
    std::array<std::atomic<int>, kEuclid> euclidStep {};
    std::array<std::atomic<int>, kEuclid> extraRot {};   // från ROTERA NÄSTA

    // Kör ett block och fyll 'out' med händelser i tidsordning. Returnerar antalet.
    int process (int numSamples, double sampleRate, double bpm, double hostPpq,
                 const SeqPattern& p, const std::array<EuclidSettings, kEuclid>& eu,
                 int rootNote, int transpose, float gate, float swing, float glapp,
                 std::array<SeqEvent, kMaxEvents>& out)
    {
        const double sps = sampleRate * 60.0 / bpm / 4.0; // samples per 16-del
        if (hostPpq >= 0.0) pos = hostPpq * 4.0;
        const double pos0 = pos, pos1 = pos0 + numSamples / sps;
        count = 0;
        events = &out;

        const auto noteLen = rateSteps (p.rate[RowNote]);
        const double sw = p.rate[RowNote] == 1 ? 0.33 * swing : 0.0; // swing på udda 16-delar (bara i 1/16-takt)

        // radens räknare vid tid t (i 16-delar)
        auto rowAt = [&p] (Row r, double t)
        {
            const long i = (long) std::floor (t / rateSteps (p.rate[(size_t) r]) + 1e-7);
            return (size_t) rowIndex (i, p.len[(size_t) r], p.dir[(size_t) r], (int) r);
        };

        // tonradens tick u startar vid tid:
        auto tickStart = [&] (long u)
        {
            double t = (double) u * noteLen;
            if (sw > 0.0 && (u & 1)) t += sw;
            if (glapp > 0.0f) // mekaniskt glapp: alltid lite efter, aldrig före
                t += glapp * 0.3 * noteLen * (double) (hash32 ((juce::uint32) u * 747796405U) & 1023) / 1023.0;
            return t;
        };

        const long u0 = (long) std::floor (pos0 / noteLen) - 2, u1 = (long) std::ceil (pos1 / noteLen) + 1;
        for (long u = u0; u <= u1; ++u)
        {
            const double t = tickStart (u);
            const double tNext = tickStart (u + 1);
            const double t0 = (double) u * noteLen; // rak tid, utan swing/glapp: bestämmer vilka steg raderna står på

            const auto ni = (size_t) rowIndex (u, p.len[RowNote], p.dir[RowNote], RowNote);
            const auto pni = (size_t) rowIndex (u - 1, p.len[RowNote], p.dir[RowNote], RowNote);
            const bool slide = p.slide[rowAt (RowSlide, t0)];
            const bool prevSlide = p.slide[rowAt (RowSlide, t0 - noteLen)];
            const int rat = p.ratchet[rowAt (RowRatchet, t0)];
            const bool on = p.on[ni] && passes (p.chance[rowAt (RowChance, t0)], u, 1);
            const bool prevOn = p.on[pni] && passes (p.chance[rowAt (RowChance, t0 - noteLen)], u - 1, 1);

            if (t >= pos0 && t < pos1)
            {
                rowStep[RowNote].store ((int) ni);
                for (int r = 1; r < kRows; ++r) rowStep[(size_t) r].store ((int) rowAt ((Row) r, t0));

                const bool tie = prevOn && prevSlide && p.ratchet[rowAt (RowRatchet, t0 - noteLen)] <= 1;
                if (on)
                {
                    SeqEvent e;
                    e.kind = SeqEvent::NoteOn;
                    e.note = juce::jlimit (0, 127, rootNote + transpose + p.semi[ni]);
                    e.accent = p.accent[rowAt (RowAccent, t0)];
                    e.lock = p.lock[rowAt (RowLock, t0)];
                    e.tie = tie;
                    add (e, t, pos0, sps, numSamples);
                }
                else if (tie)
                    addKind (SeqEvent::NoteOff, t, pos0, sps, numSamples);
            }

            if (! on) continue;

            // ratchet: tonen slås om 2–4 gånger inom steget
            const double span = juce::jmax (0.05, tNext - t);
            const double sub = span / juce::jmax (1, rat);
            for (int j = 0; j < rat; ++j)
            {
                const double ts = t + sub * j;
                if (j > 0 && ts >= pos0 && ts < pos1)
                {
                    SeqEvent e;
                    e.kind = SeqEvent::NoteOn;
                    e.note = juce::jlimit (0, 127, rootNote + transpose + p.semi[ni]);
                    e.accent = p.accent[rowAt (RowAccent, t0)];
                    e.lock = p.lock[rowAt (RowLock, t0)];
                    add (e, ts, pos0, sps, numSamples);
                }
                const bool last = j == rat - 1;
                if (last && slide && rat <= 1) continue; // glider in i nästa steg
                double offT = ts + sub * juce::jlimit (0.05, 0.98, (double) gate);
                offT = juce::jmin (offT, (last ? tNext : ts + sub) - 0.02);
                if (offT >= pos0 && offT < pos1)
                    addKind (SeqEvent::NoteOff, offT, pos0, sps, numSamples);
            }
        }

        // euklidiska banor, var och en med egen takt
        for (int l = 0; l < kEuclid; ++l)
        {
            const auto& e = eu[(size_t) l];
            if (e.target == LaneOff) continue;
            const double len = rateSteps (e.rate);
            const long a = (long) std::floor (pos0 / len), b = (long) std::ceil (pos1 / len);
            for (long u = a; u <= b; ++u)
            {
                const double t = (double) u * len;
                if (t < pos0 || t >= pos1) continue;
                const int rot = e.rotation + extraRot[(size_t) l].load();
                euclidStep[(size_t) l].store ((int) (((u % e.steps) + e.steps) % e.steps));
                if (! euclidHit (e.steps, e.hits, rot, u)) continue;

                if (e.target == LaneRotateNext)
                {
                    const auto next = (size_t) ((l + 1) % kEuclid);
                    extraRot[next].store ((extraRot[next].load() + 1) % 64);
                    continue;
                }
                SeqEvent ev;
                ev.kind = SeqEvent::LaneHit;
                ev.lane = l;
                add (ev, t, pos0, sps, numSamples);
            }
        }

        std::stable_sort (out.begin(), out.begin() + count, [] (const SeqEvent& x, const SeqEvent& y) { return x.t < y.t; });
        pos = pos1;
        return count;
    }

private:
    // chans: deterministisk per tick, så att samma tick alltid får samma utfall i ett block
    bool passes (float chance, long u, int salt) const noexcept
    {
        if (chance >= 0.999f) return true;
        if (chance <= 0.001f) return false;
        const auto h = hash32 ((juce::uint32) u * 2246822519U + (juce::uint32) salt + seed);
        return (float) (h & 0xffff) / 65535.0f < chance;
    }

    void add (SeqEvent e, double t, double pos0, double sps, int n)
    {
        if (count >= kMaxEvents) return;
        e.t = t;
        e.offset = juce::jlimit (0, n - 1, (int) ((t - pos0) * sps));
        (*events)[(size_t) count++] = e;
    }
    void addKind (SeqEvent::Kind k, double t, double pos0, double sps, int n) { SeqEvent e; e.kind = k; add (e, t, pos0, sps, n); }

    double pos = 0.0;
    int count = 0;
    std::array<SeqEvent, kMaxEvents>* events = nullptr;
    juce::uint32 seed = 0x9e3779b9U;
};
} // namespace kolv
