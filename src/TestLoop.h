#pragma once

#include "Engine.h"

// PROVKÖR: en fast acid-loop på 16 steg, så att motorn går att höra direkt utan MIDI.
// Den riktiga sekvensern (polymeter, steg-lås och allt annat) kommer i steg 2.
namespace kolv
{
class TestLoop
{
public:
    struct Step { int semi; bool on, accent, slide; };

    static constexpr int kRoot = 45;     // A2, 110 Hz
    static constexpr double kGate = 0.55; // hur länge varje ton ligger, i steg

    void reset() { pos = 0.0; prevOn = prevSlide = false; }

    // Kör loopen över ett block. Anropar emit(sampleOffset, fn) i tidsordning,
    // där fn gör själva noten på motorn. Om hostPpq >= 0 följer loopen DAW:ens position.
    template <typename Emit>
    void process (int numSamples, double sampleRate, double bpm, double hostPpq, Emit&& emit)
    {
        const double sps = sampleRate * 60.0 / bpm / 4.0; // samples per 16-del
        if (hostPpq >= 0.0) pos = hostPpq * 4.0;
        const double pos0 = pos, pos1 = pos0 + numSamples / sps;

        for (long s = (long) std::floor (pos0) - 1; (double) s < pos1; ++s)
        {
            const auto& st = step (s);
            const auto& prev = step (s - 1);

            // stegets start
            if ((double) s >= pos0 && (double) s < pos1)
            {
                const int off = juce::jlimit (0, numSamples - 1, (int) (((double) s - pos0) * sps));
                const bool tie = prev.on && prev.slide;
                if (st.on)
                    emit (off, [st, tie] (Engine& e) { e.trigger (kRoot + st.semi, st.accent, tie); });
                else if (tie)
                    emit (off, [] (Engine& e) { e.release(); });
            }
            // stegets slut (inte om det glider in i nästa)
            const double offT = (double) s + kGate;
            if (st.on && ! st.slide && offT >= pos0 && offT < pos1)
            {
                const int off = juce::jlimit (0, numSamples - 1, (int) ((offT - pos0) * sps));
                emit (off, [] (Engine& e) { e.release(); });
            }
        }
        pos = pos1;
    }

private:
    static const Step& step (long s)
    {
        static const Step pattern[16] = {
            { 0, true, true, false },  { 0, true, false, false }, { 12, true, false, true }, { 0, true, false, false },
            { 0, false, false, false }, { 3, true, true, false }, { 0, true, false, false }, { 7, true, false, true },
            { 0, true, true, false },  { 0, true, false, false }, { 10, true, false, false }, { 12, true, true, true },
            { 0, true, false, false }, { 0, false, false, false }, { 5, true, false, false }, { 3, true, false, true },
        };
        return pattern[((s % 16) + 16) % 16];
    }

    double pos = 0.0;
    bool prevOn = false, prevSlide = false;
};
} // namespace kolv
