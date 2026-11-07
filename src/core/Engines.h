#pragma once
// KOLV — LJUDMOTORER
// Alla motorer följer samma gränssnitt (IEngine). Vill du byta basen mot ARMERING eller stabben
// mot VALV: skriv en klass som ärver IEngine och byt ut den i Rack::Rack(). Klart.
//
// Regler: inga allokeringar efter prepare(), inga lås, allt adderas in i L/R.

#include "Rng.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

namespace kolv
{

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float mtof (float n) noexcept { return 440.0f * std::pow (2.0f, (n - 69.0f) / 12.0f); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline float expo (float lo, float hi, float t) noexcept { return lo * std::pow (hi / lo, std::clamp (t, 0.0f, 1.0f)); }
// koefficient så att en exponentiell avklingning når -60 dB på 'sec' sekunder
inline float decayCoef (float sec, float sr) noexcept { return std::exp (-6.9f / std::max (1.0f, sec * sr)); }

inline float polyBlep (float t, float dt) noexcept
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// Zero-delay state-variable filter (Simper/TPT)
struct Svf
{
    float ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;

    void set (float fc, float q, float sr) noexcept
    {
        fc = std::clamp (fc, 15.0f, sr * 0.45f);
        const float g = std::tan (kPi * fc / sr);
        k = 1.0f / std::max (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void tick (float v0, float& lp, float& bp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }

    float lp (float x) noexcept { float l, b, h; tick (x, l, b, h); return l; }
    float bp (float x) noexcept { float l, b, h; tick (x, l, b, h); return b; }
    float hp (float x) noexcept { float l, b, h; tick (x, l, b, h); return h; }
    void reset() noexcept { ic1 = ic2 = 0.0f; }
};

// ================= GRÄNSSNITTET =================
class IEngine
{
public:
    virtual ~IEngine() = default;
    virtual const char* name() const noexcept = 0;
    virtual void prepare (double sampleRate, int maxBlock) = 0;
    virtual void reset() noexcept = 0;
    virtual void trigger (int note, float vel, bool accent, int gateSamples) noexcept = 0;
    virtual void setMacro (int index, float value01) noexcept = 0; // 0 = öppenhet, 1..3 motorspecifika
    virtual void setTempo (double /*bpm*/) noexcept {}
    virtual void setPitchOffset (float /*semitones*/) noexcept {} // BANOR: Ton (sampelmotorn)
    virtual void setNextDecay (float /*mul*/) noexcept {}          // STEGLÅS: längd för nästa slag
    virtual void render (float* L, float* R, int n) noexcept = 0;  // ADDERAR in
};

// ================= KICK =================
class KickEngine final : public IEngine
{
public:
    const char* name() const noexcept override { return "KICK"; }
    void prepare (double s, int) override { sr = (float) s; reset(); }
    void reset() noexcept override { amp = pEnv = clk = 0.0f; ph = 0.0f; }
    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }

    void trigger (int, float vel, bool, int) noexcept override
    {
        amp = 0.35f + 0.65f * vel;
        pEnv = 1.0f;
        clk = 1.0f;
        ph = 0.0f;
        const float decay = lerp (0.22f, 0.55f, m[0]);
        aCoef = decayCoef (decay, sr);
        pCoef = decayCoef (lerp (0.09f, 0.035f, m[1]), sr);
        cCoef = decayCoef (0.004f, sr);
        base = lerp (42.0f, 54.0f, m[2]);
        drive = lerp (1.2f, 3.2f, m[3]);
    }

    void render (float* L, float* R, int n) noexcept override
    {
        if (amp < 1.0e-5f) return;
        for (int i = 0; i < n; ++i)
        {
            const float f = base + 190.0f * pEnv * pEnv;
            ph += f / sr;
            if (ph >= 1.0f) ph -= 1.0f;
            float s = std::sin (kTwoPi * ph) * amp + noise() * clk * 0.25f;
            s = std::tanh (s * drive) * 0.9f;
            L[i] += s; R[i] += s;
            amp *= aCoef; pEnv *= pCoef; clk *= cCoef;
        }
    }

private:
    float sr = 44100, m[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    float amp = 0, pEnv = 0, clk = 0, ph = 0, aCoef = 0, pCoef = 0, cCoef = 0, base = 48, drive = 2;
    Noise noise;
};

// ================= HAT (808-metall: sex fyrkanter + brus) =================
class HatEngine final : public IEngine
{
public:
    const char* name() const noexcept override { return "HAT"; }
    void prepare (double s, int) override { sr = (float) s; reset(); }
    void reset() noexcept override { amp = 0; bp.reset(); hp.reset(); for (auto& p : ph) p = 0; }
    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }

    void trigger (int, float vel, bool accent, int) noexcept override
    {
        amp = vel; // stängd hat choker öppen — samma röst
        const float dec = accent ? lerp (0.18f, 0.42f, m[0]) : lerp (0.022f, 0.075f, m[0]);
        coef = decayCoef (dec, sr);
        const float tone = lerp (0.85f, 1.5f, m[1]);
        for (int k = 0; k < 6; ++k) inc[k] = kRatios[k] * tone / sr;
        bp.set (lerp (8000.0f, 11500.0f, m[1]), 1.2f, sr);
        hp.set (lerp (6000.0f, 8500.0f, m[2]), 0.7f, sr);
        noiseMix = lerp (0.15f, 0.6f, m[3]);
    }

    void render (float* L, float* R, int n) noexcept override
    {
        if (amp < 1.0e-5f) return;
        for (int i = 0; i < n; ++i)
        {
            float sq = 0.0f;
            for (int k = 0; k < 6; ++k)
            {
                ph[k] += inc[k];
                if (ph[k] >= 1.0f) ph[k] -= 1.0f;
                sq += ph[k] < 0.5f ? 1.0f : -1.0f;
            }
            float x = sq * (1.0f / 6.0f) * (1.0f - noiseMix) + noise() * noiseMix;
            x = hp.hp (bp.bp (x) * 2.0f) * amp * 0.55f;
            L[i] += x * 0.8f; R[i] += x;
            amp *= coef;
        }
    }

private:
    static constexpr float kRatios[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
    float sr = 44100, m[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    float amp = 0, coef = 0, noiseMix = 0.3f, ph[6] = {}, inc[6] = {};
    Svf bp, hp;
    Noise noise;
};

// ================= CLICK (mekaniska tick) =================
class ClickEngine final : public IEngine
{
public:
    const char* name() const noexcept override { return "CLICK"; }
    void prepare (double s, int) override { sr = (float) s; reset(); }
    void reset() noexcept override { amp = 0; ph = 0; bp.reset(); }
    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }

    void trigger (int, float vel, bool, int) noexcept override
    {
        amp = vel;
        ph = 0;
        freq = expo (1400.0f, 5200.0f, m[1]);
        coef = decayCoef (lerp (0.004f, 0.016f, m[0]), sr);
        bp.set (freq * 1.3f, lerp (2.0f, 9.0f, m[2]), sr);
        grit = lerp (0.1f, 0.7f, m[3]);
    }

    void render (float* L, float* R, int n) noexcept override
    {
        if (amp < 1.0e-5f) return;
        for (int i = 0; i < n; ++i)
        {
            ph += freq / sr;
            if (ph >= 1.0f) ph -= 1.0f;
            float x = std::sin (kTwoPi * ph) * (1.0f - grit) + bp.bp (noise()) * grit * 3.0f;
            x *= amp * 0.5f;
            L[i] += x; R[i] += x * 0.7f;
            amp *= coef;
        }
    }

private:
    float sr = 44100, m[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    float amp = 0, ph = 0, freq = 2500, coef = 0, grit = 0.3f;
    Svf bp;
    Noise noise;
};

// ================= PERC (2-operator FM, metall) =================
class PercEngine final : public IEngine
{
public:
    const char* name() const noexcept override { return "PERC"; }
    void prepare (double s, int) override { sr = (float) s; reset(); }
    void reset() noexcept override { amp = 0; pc = pm = 0; }
    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }

    void trigger (int note, float vel, bool, int) noexcept override
    {
        amp = vel;
        idx = 1.0f;
        pc = pm = 0;
        freq = expo (260.0f, 950.0f, m[1]) * std::pow (2.0f, (float) (note - 75) / 12.0f);
        ratio = lerp (1.0f, 3.73f, m[2]);
        coef = decayCoef (lerp (0.05f, 0.22f, m[0]), sr);
        iCoef = decayCoef (0.03f, sr);
        depth = lerp (1.5f, 6.0f, m[3]);
        pan = -pan; // varannan vänster/höger
    }

    void render (float* L, float* R, int n) noexcept override
    {
        if (amp < 1.0e-5f) return;
        const float gl = 0.5f - 0.3f * pan, gr = 0.5f + 0.3f * pan;
        for (int i = 0; i < n; ++i)
        {
            pm += freq * ratio / sr; if (pm >= 1.0f) pm -= 1.0f;
            pc += freq / sr;         if (pc >= 1.0f) pc -= 1.0f;
            const float mod = std::sin (kTwoPi * pm) * depth * idx;
            const float x = std::sin (kTwoPi * pc + mod) * amp * 0.45f;
            L[i] += x * gl * 2.0f; R[i] += x * gr * 2.0f;
            amp *= coef; idx *= iCoef;
        }
    }

private:
    float sr = 44100, m[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    float amp = 0, idx = 0, pc = 0, pm = 0, freq = 500, ratio = 1.41f, coef = 0, iCoef = 0, depth = 3, pan = 1;
};

// ================= BAS (mono: saw + sub, 24 dB LP, drive) =================
class BassEngine final : public IEngine
{
public:
    const char* name() const noexcept override { return "BAS"; }
    void prepare (double s, int) override { sr = (float) s; reset(); }
    void reset() noexcept override { amp = target = 0; f1.reset(); f2.reset(); gate = 0; }
    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }

    void trigger (int note, float vel, bool accent, int gateSamples) noexcept override
    {
        freq = mtof ((float) note);
        target = 0.3f + 0.7f * vel;
        gate = std::max (1, gateSamples);
        fenv = accent ? 1.4f : 1.0f;
        fCoef = decayCoef (lerp (0.08f, 0.35f, m[3]), sr);
        rel = decayCoef (0.03f, sr);
        atk = 1.0f - std::exp (-1.0f / (0.0015f * sr));
    }

    void render (float* L, float* R, int n) noexcept override
    {
        if (amp < 1.0e-5f && gate <= 0) return;
        const float baseCut = expo (90.0f, 1600.0f, m[0]);
        const float q = lerp (0.7f, 5.5f, m[1]);
        const float drive = lerp (1.0f, 6.0f, m[2]);
        const float dt = freq / sr;
        for (int i = 0; i < n; ++i)
        {
            if (gate > 0) { amp += (target - amp) * atk; --gate; }
            else amp *= rel;

            ph += dt; if (ph >= 1.0f) ph -= 1.0f;
            sub += dt * 0.5f; if (sub >= 1.0f) sub -= 1.0f;
            const float saw = 2.0f * ph - 1.0f - polyBlep (ph, dt);
            float x = saw * 0.7f + std::sin (kTwoPi * sub) * 0.55f;

            if ((i & 15) == 0) // filtermodulation var 16:e sampel: billigt och mjukt nog
            {
                const float fc = baseCut * (1.0f + 6.0f * fenv * fenv);
                f1.set (fc, q, sr);
                f2.set (fc, 0.707f, sr);
            }
            x = f2.lp (f1.lp (x));
            x = std::tanh (x * drive) / std::sqrt (drive) * amp * 0.8f;
            L[i] += x; R[i] += x;
            fenv *= fCoef;
        }
    }

private:
    float sr = 44100, m[4] = { 0.4f, 0.4f, 0.4f, 0.4f };
    float freq = 98, amp = 0, target = 0, ph = 0, sub = 0, fenv = 0, fCoef = 0, rel = 0, atk = 0.1f;
    int gate = 0;
    Svf f1, f2;
};

// ================= DUB-STAB (m7-ackord) + PING-PONG-DELAY =================
class StabEngine final : public IEngine
{
public:
    const char* name() const noexcept override { return "STAB"; }

    void prepare (double s, int) override
    {
        sr = (float) s;
        const size_t len = (size_t) (sr * 2.5f) + 4;
        bufL.assign (len, 0.0f);
        bufR.assign (len, 0.0f);
        reset();
    }

    void reset() noexcept override
    {
        amp = 0; fenv = 0; f.reset(); fbHp.reset(); fbLp.reset(); fbHp2.reset(); fbLp2.reset();
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        w = 0;
    }

    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }
    void setTempo (double bpm) noexcept override { beatSec = 60.0f / (float) std::clamp (bpm, 40.0, 300.0); }

    void trigger (int note, float vel, bool, int gateSamples) noexcept override
    {
        static const int iv[4] = { 0, 3, 7, 10 }; // m7
        for (int v = 0; v < 4; ++v)
        {
            const float fr = mtof ((float) (note + iv[v]));
            inc[v][0] = fr * 1.004f / sr;
            inc[v][1] = fr * 0.996f / sr;
        }
        amp = vel;
        fenv = 1.0f;
        gate = std::max (1, gateSamples);
        aCoef = decayCoef (lerp (0.12f, 0.45f, m[3]), sr);
        fCoef = decayCoef (0.12f, sr);
    }

    void render (float* L, float* R, int n) noexcept override
    {
        if (bufL.empty()) return;
        const int len = (int) bufL.size();
        const int dTime = std::clamp ((int) (beatSec * 0.75f * sr), 1, len - 2); // punkterad åttondel
        const float fb = lerp (0.3f, 0.86f, m[1]);
        const float wet = lerp (0.15f, 0.65f, m[2]);
        const float cut = expo (350.0f, 4500.0f, m[0]);
        fbHp.set (280.0f, 0.7f, sr); fbHp2.set (280.0f, 0.7f, sr);
        fbLp.set (2800.0f, 0.7f, sr); fbLp2.set (2800.0f, 0.7f, sr);

        for (int i = 0; i < n; ++i)
        {
            float x = 0.0f;
            if (amp > 1.0e-5f)
            {
                for (int v = 0; v < 4; ++v)
                    for (int d = 0; d < 2; ++d)
                    {
                        float& p = ph[v][d];
                        p += inc[v][d]; if (p >= 1.0f) p -= 1.0f;
                        x += 2.0f * p - 1.0f - polyBlep (p, inc[v][d]);
                    }
                if ((i & 15) == 0) f.set (cut * (1.0f + 3.0f * fenv), 1.4f, sr);
                x = f.lp (x * 0.2f) * amp;
                if (gate > 0) --gate; else amp *= aCoef;
                fenv *= fCoef;
            }

            int r = w - dTime; if (r < 0) r += len;
            const float dl = bufL[(size_t) r], dr = bufR[(size_t) r];
            // ping-pong: stabben går in vänster, studsar höger
            const float inL = x + fbLp.lp (fbHp.hp (dr)) * fb;
            const float inR = fbLp2.lp (fbHp2.hp (dl)) * fb;
            bufL[(size_t) w] = std::tanh (inL);
            bufR[(size_t) w] = std::tanh (inR);
            if (++w >= len) w = 0;

            L[i] += x * 0.8f + dl * wet;
            R[i] += x * 0.8f + dr * wet;
        }
    }

private:
    float sr = 44100, m[4] = { 0.5f, 0.5f, 0.4f, 0.4f };
    float amp = 0, fenv = 0, aCoef = 0, fCoef = 0, beatSec = 60.0f / 126.0f;
    float ph[4][2] = {}, inc[4][2] = {};
    int gate = 0, w = 0;
    Svf f, fbHp, fbLp, fbHp2, fbLp2;
    std::vector<float> bufL, bufR;
};

} // namespace kolv
