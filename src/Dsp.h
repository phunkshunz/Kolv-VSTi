#pragma once

#include <juce_dsp/juce_dsp.h>
#include <cmath>

// KOLV: DSP-byggstenar. Allt här körs i ljudtråden: inga allokeringar.
namespace kolv
{
inline float fastTanh (float x) noexcept
{
    // Padé-approximation, mjuk och billig, klipps vid ±3
    x = juce::jlimit (-3.0f, 3.0f, x);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

//==============================================================================
// PolyBLEP: rundar av hoppen i vågformen så att det inte viker ner fula övertoner (aliasing).
// Oscillatorerna körs dessutom i 4x oversampling, så resultatet blir mycket rent.
inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt)        { t /= dt;                 return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt;     return t * t + t + t + 1.0f; }
    return 0.0f;
}

struct Osc
{
    float phase = 0.0f;

    void reset (float p = 0.0f) noexcept { phase = p - std::floor (p); }

    // morph 0 = såg, 1 = fyrkant (mjuk övergång emellan)
    float next (float dt, float morph) noexcept
    {
        const float t = phase;
        float saw = 2.0f * t - 1.0f - polyBlep (t, dt);
        float t2 = t + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f;
        float sq = (t < 0.5f ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (t2, dt);
        phase += dt;
        if (phase >= 1.0f) phase -= 1.0f;
        return saw + morph * (sq - saw);
    }
};

//==============================================================================
// Zero-delay-feedback ladder-filter (Zavalishin). Stabilt vid snabb modulering,
// självsvänger snyggt och tanh i återkopplingen gör att det mättas analogt i stället för att skena.
struct Ladder
{
    enum Mode { Ladder24, Acid18, Soft12 };

    void reset() noexcept { s[0] = s[1] = s[2] = s[3] = 0.0f; }

    // k: 0..4.2 (över ca 4 självsvänger det)
    float process (float x, float cutoffHz, float k, float drive, Mode mode, float fs) noexcept
    {
        cutoffHz = juce::jlimit (20.0f, juce::jmin (20000.0f, fs * 0.42f), cutoffHz);
        const float g = std::tan (juce::MathConstants<float>::pi * cutoffHz / fs);
        const float G = g / (1.0f + g);
        const float b = 1.0f / (1.0f + g);
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;

        const float S = G3 * b * s[0] + G2 * b * s[1] + G * b * s[2] + b * s[3];
        // lite bas-kompensation, så att resonansen inte äter upp hela botten
        const float in = x * (1.0f + 0.35f * k);
        float u = (in - k * S) / (1.0f + k * G4);
        u = fastTanh (u * drive) / drive;

        float y[4];
        float v = u;
        for (int i = 0; i < 4; ++i)
        {
            const float vv = (v - s[i]) * G;
            y[i] = vv + s[i];
            s[i] = y[i] + vv;
            v = y[i];
        }
        switch (mode)
        {
            case Ladder24: return y[3];
            case Acid18:   return 0.65f * y[2] + 0.35f * y[3];
            case Soft12:   return y[1];
        }
        return y[3];
    }

    float s[4] {};
};

struct OnePole
{
    float z = 0.0f, a = 0.0f;
    void setCutoff (float hz, double sr) noexcept { a = std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sr); }
    float lp (float x) noexcept { z = x + a * (z - x); return z; }
    float hp (float x) noexcept { return x - lp (x); }
};

//==============================================================================
// OLJA: långsam, slumpmässig drift, som en analog maskin som blivit varm.
// Ger ett värde mellan -1 och 1 som vandrar mjukt.
struct Drift
{
    void prepare (double sr, juce::int64 seed) { rate = sr; rng.setSeed (seed); counter = 0; target = value = 0.0f; smooth.setCutoff (0.6f, sr); }

    float next() noexcept
    {
        if (--counter <= 0)
        {
            target = rng.nextFloat() * 2.0f - 1.0f;
            counter = (int) (rate * (0.35 + 0.9 * rng.nextDouble()));
        }
        // två steg utjämning så att det aldrig hackar
        value = smooth.lp (target);
        return value;
    }

    double rate = 44100.0;
    juce::Random rng;
    int counter = 0;
    float target = 0.0f, value = 0.0f;
    OnePole smooth;
};

//==============================================================================
// SÄKERHETSVENTIL: limiter med kort förhandslyssning (lookahead) och ett mjukt tak.
// Hur hårt man än kör KOLV kan den inte skena eller skära sönder öronen.
class SafetyValve
{
public:
    static constexpr float threshold = 0.71f; // ca -3 dB

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        lookahead = juce::jmax (1, (int) std::round (sr * 0.0015));
        buf.assign ((size_t) lookahead + 1, 0.0f);
        pos = 0;
        env = 0.0f;
        gain = 1.0f;
        attCoef = std::exp (-1.0f / (float) (sr * 0.0012));
        relCoef = std::exp (-1.0f / (float) (sr * 0.160));
    }

    int getLatency() const noexcept { return lookahead; }

    // mono in/ut, returnerar största dämpningen i blocket (0..1, 0 = ingen)
    float process (float* x, int n) noexcept
    {
        float maxReduction = 0.0f;
        const int size = (int) buf.size();
        for (int i = 0; i < n; ++i)
        {
            const float in = x[i];
            const float a = std::abs (in);
            env = a > env ? a : env * relCoef + a * (1.0f - relCoef);
            const float want = env > threshold ? threshold / env : 1.0f;
            gain = want < gain ? want + (gain - want) * attCoef : want + (gain - want) * relCoef;

            buf[(size_t) pos] = in;
            int rp = pos - lookahead; if (rp < 0) rp += size;
            const float delayed = buf[(size_t) rp];
            if (++pos >= size) pos = 0;

            x[i] = softCeiling (delayed * gain);
            maxReduction = juce::jmax (maxReduction, 1.0f - gain);
        }
        return maxReduction;
    }

    // rakt igenom upp till 0.8, sedan böjs det av mot 0.98. Sista skyddet.
    static float softCeiling (float x) noexcept
    {
        const float a = std::abs (x);
        if (a <= 0.8f) return x;
        return std::copysign (0.8f + 0.18f * std::tanh ((a - 0.8f) / 0.18f), x);
    }

private:
    double sr = 44100.0;
    std::vector<float> buf;
    int pos = 0, lookahead = 1;
    float env = 0.0f, gain = 1.0f, attCoef = 0.0f, relCoef = 0.0f;
};
} // namespace kolv
