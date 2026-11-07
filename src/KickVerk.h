#pragma once
// KOLV — KICKVERKSTAD
// Bygg en egen kick av sex rattar: TOPP (där tonen börjar), BOTTEN (där den landar), SVEP (hur fort den faller),
// LÄNGD, KLICK (anslaget) och SMUTS (mättning). Kicken räknas fram som ett sampel och spelas av sampelmotorn,
// så TON, SVAJ, STEGLÅS och allt annat fungerar som vanligt. Källan sparas som text: "verk:topp,botten,svep,längd,klick,smuts".

#include "core/SampleEngine.h"
#include <juce_core/juce_core.h>
#include <map>
#include <memory>

namespace kolv
{

struct KickRecipe
{
    float top = 0.45f, bottom = 0.35f, sweep = 0.35f, length = 0.45f, click = 0.4f, dirt = 0.25f;   // alla 0..1

    float& operator[] (int i) noexcept { return (&top)[i]; }
    float operator[] (int i) const noexcept { return (&top)[i]; }
    static constexpr int kNum = 6;
    static const char* nameOf (int i)
    {
        static const char* n[kNum] = { "TOPP", "BOTTEN", "SVEP", "LÄNGD", "KLICK", "SMUTS" };
        return n[i];
    }

    juce::String toSource() const
    {
        juce::String s = "verk:";
        for (int i = 0; i < kNum; ++i) s << juce::String ((*this)[i], 2) << (i < kNum - 1 ? "," : "");
        return s;
    }
    static bool fromSource (const juce::String& src, KickRecipe& out)
    {
        if (! src.startsWith ("verk:")) return false;
        auto t = juce::StringArray::fromTokens (src.substring (5), ",", "");
        if (t.size() != kNum) return false;
        for (int i = 0; i < kNum; ++i) out[i] = juce::jlimit (0.0f, 1.0f, t[i].getFloatValue());
        return true;
    }

    // verkliga värden
    float topHz() const noexcept    { return 90.0f * std::pow (5.0f, top); }          // 90..450 Hz
    float bottomHz() const noexcept { return 32.0f * std::pow (2.6f, bottom); }       // 32..83 Hz
    float sweepSec() const noexcept { return 0.004f * std::pow (35.0f, sweep); }      // 4..140 ms
    float lengthSec() const noexcept { return 0.08f * std::pow (22.0f, length); }     // 80 ms..1.8 s
};

class KickWorkshop
{
public:
    static KickWorkshop& get() { static KickWorkshop k; return k; }

    // Bara från message-tråden. Varje recept räknas fram en gång och ligger kvar (sampelmotorn kan spela det
    // gamla ljudet en stund efter bytet, så inget tas bort). Recepten avrundas till hundradelar.
    const SampleData* load (const juce::String& src)
    {
        KickRecipe r;
        if (! KickRecipe::fromSource (src, r)) return nullptr;
        if (auto it = cache.find (src); it != cache.end()) return it->second.get();
        auto s = std::make_unique<SampleData>();
        render (r, *s);
        auto* raw = s.get();
        cache[src] = std::move (s);
        return raw;
    }

    static void render (const KickRecipe& r, SampleData& out, double sr = 48000.0)
    {
        const float top = r.topHz(), bot = r.bottomHz(), sw = r.sweepSec(), len = r.lengthSec();
        const int n = (int) (sr * (len * 1.6f + 0.02f));
        out.sampleRate = sr;
        out.L.assign ((size_t) n + 1, 0.0f);
        out.R.clear();
        juce::Random rng (1234);
        double ph = 0.0;
        float lp = 0.0f, hp = 0.0f, prev = 0.0f;
        const float drive = 1.0f + 9.0f * r.dirt * r.dirt, norm = 1.0f / std::tanh (drive);
        const float clickHz = 1800.0f + 2500.0f * r.click;
        double clickPh = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i / sr);
            const float f = bot + (top - bot) * std::exp (-t / sw);
            ph += f / sr;
            // kroppen: sinus med lite andra överton när den smutsas, kort insvängning mot knäpp
            float body = (float) std::sin (juce::MathConstants<double>::twoPi * ph);
            const float att = juce::jmin (1.0f, t / 0.0015f);
            const float env = std::exp (-t / (len * 0.42f)) * (t < len * 0.12f ? 1.0f : std::exp (-(t - len * 0.12f) / (len * 0.25f)) * 0.35f + 0.65f * std::exp (-t / (len * 0.42f)));
            float x = body * att * env;

            // klicket: brus genom ett bandpass + en kort ton, några millisekunder
            if (t < 0.012f)
            {
                const float nz = rng.nextFloat() * 2.0f - 1.0f;
                lp += (nz - lp) * 0.55f;
                hp = lp - prev; prev = lp;
                clickPh += clickHz / sr;
                const float ce = std::exp (-t / 0.0022f);
                x += r.click * ce * (0.55f * hp * 2.0f + 0.45f * (float) std::sin (juce::MathConstants<double>::twoPi * clickPh));
            }
            // smuts: mjuk klippning, mer i början
            if (r.dirt > 0.001f) x = std::tanh (x * drive) * norm;
            out.L[(size_t) i] = x;
        }
        // mjuk utfasning de sista 5 ms och normalisering till -1 dBFS
        const int fade = juce::jmin (n, (int) (sr * 0.005));
        for (int i = 0; i < fade; ++i) out.L[(size_t) (n - 1 - i)] *= (float) i / (float) fade;
        float pk = 1.0e-6f;
        for (float v : out.L) pk = juce::jmax (pk, std::abs (v));
        for (float& v : out.L) v *= 0.89f / pk;
        out.pitchClass = -1;
    }

    static KickRecipe random (juce::Random& rnd)
    {
        // mörk techno: ofta låg botten, varierad topp, inte för långa
        KickRecipe r;
        r.top = 0.2f + 0.7f * rnd.nextFloat();
        r.bottom = 0.1f + 0.6f * rnd.nextFloat();
        r.sweep = 0.15f + 0.6f * rnd.nextFloat();
        r.length = 0.2f + 0.6f * rnd.nextFloat();
        r.click = rnd.nextFloat() * 0.8f;
        r.dirt = rnd.nextFloat() < 0.4f ? 0.0f : rnd.nextFloat() * 0.8f;
        return r;
    }

private:
    std::map<juce::String, std::unique_ptr<SampleData>> cache;
};

} // namespace kolv
