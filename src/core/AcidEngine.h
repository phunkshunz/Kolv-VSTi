#pragma once
// KOLV — GAMLA KOLV-SYNTEN som ljud på ett spår (BAS eller STAB)
// Monofon röst från första KOLV: två oscillatorer (såg → fyrkant, SKEV), sub, ZDF-ladder-filter
// (24 / acid 18 / mjuk 12), filter-envelope, accent, slide som på en 303, ROST och VECK.
// Ljudet väljs med ett av de tio gamla recepten (HYPNOS, ACID, MÖRKER ...) plus en variant-siffra.
// Dirigentens makron: M1 öppnar filtret, M2 resonans, M3 envelope, M4 ROST/VECK.

#include "Engines.h"
#include <atomic>

namespace kolv
{

struct AcidRecipe
{
    const char* name;
    float cutLo, cutHi, resoLo, resoHi, envLo, envHi, fdecLo, fdecHi;
    int filter;            // 0 ladder 24, 1 acid 18, 2 mjuk 12
    float subLo, subHi, osc2Lo, osc2Hi, rostLo, rostHi;
    float veckHi, skevHi;
};

inline const AcidRecipe* acidRecipes()
{
    static const AcidRecipe r[] = {
        { "HYPNOS",       260,  700, 0.35f, 0.65f, 0.25f, 0.50f, 250, 700, 0, 0.30f, 0.60f, 0.00f, 0.40f, 0.05f, 0.25f, 0.10f, 0.10f },
        { "MINUS-KYLA",   700, 2200, 0.20f, 0.45f, 0.20f, 0.45f,  60, 180, 2, 0.10f, 0.35f, 0.00f, 0.30f, 0.00f, 0.20f, 0.15f, 0.20f },
        { "SVENSK LOOP",  350, 1100, 0.30f, 0.60f, 0.35f, 0.65f, 120, 350, 0, 0.30f, 0.55f, 0.25f, 0.60f, 0.20f, 0.45f, 0.15f, 0.15f },
        { "MÖRKER",       110,  380, 0.20f, 0.50f, 0.20f, 0.50f, 150, 500, 0, 0.60f, 0.90f, 0.00f, 0.50f, 0.30f, 0.60f, 0.25f, 0.20f },
        { "ACID",         220,  550, 0.70f, 0.92f, 0.55f, 0.90f, 180, 450, 1, 0.15f, 0.40f, 0.00f, 0.25f, 0.20f, 0.55f, 0.10f, 0.10f },
        { "SKEV",         300, 1200, 0.30f, 0.70f, 0.30f, 0.70f, 100, 400, 1, 0.20f, 0.50f, 0.00f, 0.50f, 0.15f, 0.45f, 0.30f, 0.35f },
        { "KROSS & GRUS", 250,  900, 0.30f, 0.60f, 0.30f, 0.60f, 100, 350, 0, 0.30f, 0.60f, 0.00f, 0.50f, 0.50f, 0.85f, 0.45f, 0.20f },
        { "DUB & EKO",    280,  850, 0.30f, 0.55f, 0.20f, 0.50f, 200, 700, 2, 0.20f, 0.50f, 0.20f, 0.60f, 0.05f, 0.30f, 0.10f, 0.10f },
        { "HARDGROOVE",   450, 1600, 0.25f, 0.55f, 0.35f, 0.70f,  70, 200, 0, 0.25f, 0.50f, 0.00f, 0.40f, 0.35f, 0.65f, 0.20f, 0.15f },
        { "KNAS",         350, 2000, 0.40f, 0.85f, 0.30f, 0.80f,  80, 400, 1, 0.10f, 0.40f, 0.20f, 0.70f, 0.20f, 0.60f, 0.60f, 0.70f },
    };
    return r;
}
constexpr int kNumAcidRecipes = 10;

class AcidEngine final : public IEngine
{
public:
    const char* name() const noexcept override { return "KOLV"; }

    // Message-tråden: välj recept och variant. Läses atomärt vid nästa ton.
    void setRecipe (int recipe, unsigned variant) noexcept
    {
        pendingRecipe.store (std::clamp (recipe, 0, kNumAcidRecipes - 1));
        pendingVariant.store (variant);
        dirty.store (true);
    }

    void prepare (double s, int) override { sr = (float) s; reset(); }
    void reset() noexcept override
    {
        for (auto& x : lad) x = 0.0f;
        amp = 0.0f; fenv = 0.0f; gate = 0; ph1 = ph2 = phs = 0.0f; accChain = 0.0f;
    }
    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }
    void setPitchOffset (float st) noexcept override { pitchOffset = st; }

    void trigger (int note, float vel, bool accent, int gateSamples) noexcept override
    {
        if (dirty.exchange (false)) build (pendingRecipe.load(), pendingVariant.load());
        const float f = mtof ((float) note + pitchOffset);
        // SLIDE: kommer tonen medan den förra ligger kvar glider den dit utan ny envelope (303)
        const bool slide = gate > 0 && amp > 0.05f;
        targetHz = f;
        if (! slide) { hz = f; fenv = 1.0f; amp = std::max (amp, 0.0f); }
        glideCoef = std::exp (-1.0f / (0.06f * sr));
        level = 0.35f + 0.65f * vel;
        accChain = accent ? std::min (1.6f, accChain * 0.6f + 1.0f) : accChain * 0.5f; // accenter i rad laddar upp
        accNow = accent ? accChain : 0.0f;
        if (accent) fenv = 1.0f;
        gate = std::max (1, gateSamples);
        atk = 1.0f - std::exp (-1.0f / (0.002f * sr));
        rel = std::exp (-1.0f / (0.035f * sr));
        fcoef = std::exp (-1.0f / (std::max (20.0f, fdecMs * (accent ? 0.6f : 1.0f)) * 0.001f * sr));
    }

    void render (float* L, float* R, int n) noexcept override
    {
        if (amp < 1.0e-5f && gate <= 0) return;
        const float cutBase = cutoff * expo (0.4f, 2.6f, m[0]);
        const float k = std::clamp ((reso + (m[1] - 0.5f) * 0.4f) * 4.1f, 0.0f, 4.15f);
        const float env = std::clamp (envMod + (m[2] - 0.5f) * 0.5f, 0.0f, 1.0f);
        const float rostNow = std::clamp (rost + (m[3] - 0.5f) * 0.5f, 0.0f, 1.0f);
        const float drive = 1.0f + rostNow * 6.0f;
        const float fold = veck * (0.5f + m[3]);
        for (int i = 0; i < n; ++i)
        {
            if (gate > 0) { amp += (level - amp) * atk; --gate; }
            else amp *= rel;
            hz = targetHz + (hz - targetHz) * glideCoef;

            const float dt = hz / sr;
            const float dt2 = hz * osc2Ratio / sr;
            const float o1 = osc (ph1, dt, morph, skev);
            const float o2 = osc (ph2, dt2, morph, 0.0f);
            phs += dt * 0.5f; if (phs >= 1.0f) phs -= 1.0f;
            float x = o1 * 0.6f + o2 * osc2Level * 0.5f + (phs < 0.5f ? 1.0f : -1.0f) * subLevel * 0.45f;
            if (fold > 0.01f) x = std::sin (x * (1.0f + fold * 4.0f)); // VECK

            const float acc = 1.0f + accNow * accentAmt;
            const float fc = cutBase * std::pow (2.0f, (env * 6.0f * acc) * fenv) * (1.0f + 0.3f * accNow);
            x = ladder (x, fc, k);
            fenv *= fcoef;

            // ROST: mättning som behåller botten
            x = std::tanh (x * drive) / std::sqrt (drive);
            const float y = x * amp * acc * 0.8f;
            L[i] += y; R[i] += y;
        }
    }

private:
    float sr = 44100.0f, m[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    std::atomic<int> pendingRecipe { 4 };
    std::atomic<unsigned> pendingVariant { 1 };
    std::atomic<bool> dirty { true };

    // ljudet (sätts av build)
    float cutoff = 400.0f, reso = 0.6f, envMod = 0.5f, fdecMs = 300.0f, morph = 0.0f, skev = 0.0f;
    float osc2Level = 0.2f, osc2Ratio = 1.004f, subLevel = 0.3f, rost = 0.3f, veck = 0.0f, accentAmt = 0.6f;
    int mode = 0;
    // röst
    float hz = 110.0f, targetHz = 110.0f, glideCoef = 0.99f, amp = 0.0f, level = 0.0f, atk = 0.1f, rel = 0.99f;
    float fenv = 0.0f, fcoef = 0.99f, accChain = 0.0f, accNow = 0.0f, pitchOffset = 0.0f;
    float ph1 = 0.0f, ph2 = 0.0f, phs = 0.0f;
    int gate = 0;
    float lad[4] {};

    void build (int recipe, unsigned variant) noexcept
    {
        const auto& r = acidRecipes()[recipe];
        Rng rng ((uint64_t) recipe * 1009u + variant * 7919u + 4242u);
        auto u = [&] (float lo, float hi) { return lo + (hi - lo) * rng.uni(); };
        cutoff = r.cutLo * std::pow (r.cutHi / r.cutLo, rng.uni());
        reso = u (r.resoLo, r.resoHi);
        envMod = u (r.envLo, r.envHi);
        fdecMs = u (r.fdecLo, r.fdecHi);
        mode = r.filter;
        subLevel = u (r.subLo, r.subHi);
        osc2Level = u (r.osc2Lo, r.osc2Hi);
        static const float semis[] = { 0, 7, 12, -12, 5, -5, 3 };
        const float semi = semis[(int) (rng.uni() * 6.99f)];
        osc2Ratio = std::pow (2.0f, (semi + u (3.0f, 18.0f) / 100.0f) / 12.0f);
        rost = u (r.rostLo, r.rostHi);
        veck = rng.uni() * r.veckHi;
        skev = rng.uni() * r.skevHi;
        morph = rng.uni() < 0.6f ? u (0.0f, 0.25f) : u (0.75f, 1.0f);
        accentAmt = u (0.4f, 0.9f);
    }

    static float osc (float& ph, float dt, float morphV, float skew) noexcept
    {
        const float t = ph;
        const float w = 0.5f - 0.45f * skew;
        const float tw = t < w ? 0.5f * t / w : 0.5f + 0.5f * (t - w) / (1.0f - w);
        const float saw = 2.0f * tw - 1.0f - polyBlep (t, dt);
        float t2 = t - w; if (t2 < 0.0f) t2 += 1.0f;
        const float sq = (t < w ? 1.0f : -1.0f) + polyBlep (t, dt) - polyBlep (t2, dt);
        ph += dt; if (ph >= 1.0f) ph -= 1.0f;
        return saw + morphV * (sq - saw);
    }

    // Zero-delay-feedback ladder (Zavalishin), som i gamla KOLV
    float ladder (float x, float fc, float k) noexcept
    {
        fc = std::clamp (fc, 20.0f, std::min (20000.0f, sr * 0.42f));
        const float g = std::tan (kPi * fc / sr);
        const float G = g / (1.0f + g), b = 1.0f / (1.0f + g);
        const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const float S = G3 * b * lad[0] + G2 * b * lad[1] + G * b * lad[2] + b * lad[3];
        float u = (x * (1.0f + 0.35f * k) - k * S) / (1.0f + k * G4);
        u = std::tanh (u * 1.3f) / 1.3f;
        float y[4], v = u;
        for (int i = 0; i < 4; ++i) { const float vv = (v - lad[i]) * G; y[i] = vv + lad[i]; lad[i] = y[i] + vv; v = y[i]; }
        switch (mode)
        {
            case 1:  return 0.65f * y[2] + 0.35f * y[3];
            case 2:  return y[1];
            default: return y[3];
        }
    }
};

} // namespace kolv
