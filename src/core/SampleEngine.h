#pragma once
// KOLV — SAMPELMOTOR
// Spelar ljud från BETONG-biblioteket på ett spår. Följer samma IEngine-gränssnitt som syntmotorerna,
// så dirigentens makron fungerar likadant:
//   M0 öppenhet: hur länge ljudet får ringa (följer energin)
//   M1 klang:    lågpass från mörkt till öppet
//   M2 tonhöjd:  ±2 halvtoner på trummor (inte på bas och stab, de följer tonarten)
//   M3 drive:    mjuk mättning
//
// Ljudet byts från message-tråden med setSample(). Pekaren läses atomärt i audio-tråden.
// Samplen ägs av biblioteket och frigörs aldrig medan pluginet lever, så ingen låsning behövs.

#include "Engines.h"
#include <atomic>
#include <vector>

namespace kolv
{

struct SampleData
{
    std::vector<float> L, R;    // R tom = mono
    double sampleRate = 48000.0;
    int pitchClass = -1;        // 0..11 om ljudet är stämt (namnet slutar på _F, _Ab, _C ...), annars -1
    int length() const noexcept { return (int) L.size(); }
};

enum class SampleRole { Kick, Hat, Click, Perc, Bass, Stab };

class SampleEngine final : public IEngine
{
public:
    explicit SampleEngine (SampleRole r) : role (r) {}

    const char* name() const noexcept override { return "SAMPEL"; }

    void setSample (const SampleData* a, const SampleData* alt = nullptr) noexcept
    {
        main.store (a, std::memory_order_release);
        accentAlt.store (alt, std::memory_order_release);
    }
    bool hasSample() const noexcept { return main.load (std::memory_order_acquire) != nullptr; }

    void prepare (double s, int) override
    {
        sr = (float) s;
        if (role == SampleRole::Stab)
        {
            const size_t len = (size_t) (sr * 2.5f) + 4;
            bufL.assign (len, 0.0f);
            bufR.assign (len, 0.0f);
        }
        reset();
    }

    void reset() noexcept override
    {
        for (auto& v : voices) v.active = false;
        f1L.reset(); f1R.reset();
        fbHp.reset(); fbLp.reset(); fbHp2.reset(); fbLp2.reset();
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        w = 0;
    }

    void setMacro (int i, float v) noexcept override { if (i >= 0 && i < 4) m[i] = v; }
    void setTempo (double bpm) noexcept override { beatSec = 60.0f / (float) std::clamp (bpm, 40.0, 300.0); }
    void setPitchOffset (float st) noexcept override { pitchOffset = st; }
    void setNextDecay (float mul) noexcept override { nextDecay = mul; }

    void trigger (int note, float vel, bool accent, int gateSamples) noexcept override
    {
        const SampleData* s = main.load (std::memory_order_acquire);
        if (role == SampleRole::Hat && note == 46) // öppen hat
        {
            if (auto* o = accentAlt.load (std::memory_order_acquire)) s = o;
        }
        else if (role == SampleRole::Perc && accent)
        {
            if (auto* o = accentAlt.load (std::memory_order_acquire)) s = o;
        }
        if (s == nullptr || s->length() < 2) return;

        // Kick, hat och bas är enstämmiga: den gamla rösten tonas ut på 3 ms (choke)
        const bool mono = role == SampleRole::Kick || role == SampleRole::Hat || role == SampleRole::Bass;
        if (mono)
            for (auto& v : voices)
                if (v.active) v.fadeOut = true;

        Voice* slot = nullptr;
        for (auto& v : voices) if (! v.active) { slot = &v; break; }
        if (slot == nullptr)
        {
            slot = &voices[0];
            for (auto& v : voices) if (v.age > slot->age) slot = &v;
        }
        for (auto& v : voices) ++v.age;

        Voice& v = *slot;
        v = Voice {};
        v.active = true;
        v.data = s;
        v.pos = 0.0;
        v.inc = s->sampleRate / std::max (1.0f, sr) * std::pow (2.0, (semitones (note, *s) + pitchOffset) / 12.0);
        v.amp = (0.35f + 0.65f * vel) * (accent && role != SampleRole::Hat ? 1.1f : 1.0f);
        v.env = 1.0f;
        v.gate = (role == SampleRole::Bass || role == SampleRole::Stab) ? std::max (1, gateSamples) : -1;
        // M0 öppenhet: kort (0.07 s) till hela ljudet
        const float o = m[0];
        const float decaySec = role == SampleRole::Kick ? lerp (0.18f, 1.6f, o)
                             : role == SampleRole::Bass ? lerp (0.12f, 1.2f, o)
                                                        : lerp (0.07f, 2.5f, o * o);
        v.decay = decayCoef (decaySec * std::clamp (nextDecay, 0.1f, 4.0f), sr);
        nextDecay = 1.0f;
        v.release = decayCoef (role == SampleRole::Bass ? 0.04f : 0.12f, sr);
        v.fade = decayCoef (0.003f, sr);
    }

    void render (float* L, float* R, int n) noexcept override
    {
        const bool delay = role == SampleRole::Stab && ! bufL.empty();
        bool any = false;
        for (auto& v : voices) any |= v.active;
        if (! any && ! delay) return;

        const float cut = expo (700.0f, 20000.0f, 0.3f + 0.7f * m[1]);
        f1L.set (cut, 0.707f, sr); f1R.set (cut, 0.707f, sr);
        const float drive = lerp (1.0f, 3.5f, m[3]);
        const float norm = 1.0f / std::tanh (drive);

        const int len = delay ? (int) bufL.size() : 0;
        const int dTime = delay ? std::clamp ((int) (beatSec * 0.75f * sr), 1, len - 2) : 0;
        const float fb = lerp (0.25f, 0.7f, m[2]);
        const float wet = lerp (0.12f, 0.5f, m[2]);
        if (delay)
        {
            fbHp.set (280.0f, 0.7f, sr); fbHp2.set (280.0f, 0.7f, sr);
            fbLp.set (2800.0f, 0.7f, sr); fbLp2.set (2800.0f, 0.7f, sr);
        }

        for (int i = 0; i < n; ++i)
        {
            float xl = 0.0f, xr = 0.0f;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                const auto& d = *v.data;
                const int ip = (int) v.pos;
                const int ln = d.length();
                if (ip >= ln - 1) { v.active = false; continue; }
                const float fr = (float) (v.pos - ip);
                const float sl = d.L[(size_t) ip] + (d.L[(size_t) ip + 1] - d.L[(size_t) ip]) * fr;
                const float srr = d.R.empty() ? sl : d.R[(size_t) ip] + (d.R[(size_t) ip + 1] - d.R[(size_t) ip]) * fr;
                const float g = v.amp * v.env;
                xl += sl * g; xr += srr * g;

                v.pos += v.inc;
                if (v.fadeOut) v.env *= v.fade;
                else if (v.gate > 0) { --v.gate; v.env *= v.decay; }
                else if (v.gate == 0) v.env *= v.release;
                else v.env *= v.decay;
                if (v.env < 1.0e-4f) v.active = false;
            }

            xl = std::tanh (f1L.lp (xl) * drive) * norm * 0.85f;
            xr = std::tanh (f1R.lp (xr) * drive) * norm * 0.85f;

            if (delay)
            {
                int r = w - dTime; if (r < 0) r += len;
                const float dl = bufL[(size_t) r], dr = bufR[(size_t) r];
                const float inL = (xl + xr) * 0.5f + fbLp.lp (fbHp.hp (dr)) * fb;
                const float inR = fbLp2.lp (fbHp2.hp (dl)) * fb;
                bufL[(size_t) w] = std::tanh (inL);
                bufR[(size_t) w] = std::tanh (inR);
                if (++w >= len) w = 0;
                xl += dl * wet; xr += dr * wet;
            }

            L[i] += xl; R[i] += xr;
        }
    }

private:
    struct Voice
    {
        const SampleData* data = nullptr;
        double pos = 0.0, inc = 1.0;
        float amp = 0.0f, env = 0.0f, decay = 1.0f, release = 0.99f, fade = 0.9f;
        int gate = -1;
        unsigned age = 0;
        bool active = false, fadeOut = false;
    };

    // Halvtoner att stämma om ljudet. Bas och stab följer tonarten, trummor rör sig lite med M2.
    double semitones (int note, const SampleData& s) const noexcept
    {
        const double nudge = lerp (-2.0f, 2.0f, m[2]);
        switch (role)
        {
            case SampleRole::Bass:
            {
                if (s.pitchClass < 0) return 0.0;
                const int ref = 36 + s.pitchClass;  // F -> 41 (F2), det oktavläge basljuden är inspelade i
                return (double) std::clamp (note - ref, -12, 19);
            }
            case SampleRole::Stab:
            {
                if (s.pitchClass < 0) return 0.0;
                int d = (note - (48 + s.pitchClass)) % 12; // bara tonklassen: ackordet stannar i sitt läge
                if (d < 0) d += 12;
                if (d > 5) d -= 12;
                return (double) d;
            }
            case SampleRole::Perc:
            {
                const int d = std::clamp (note - 75, -7, 7); // perc-melodin
                return s.pitchClass >= 0 ? (double) d : d / 3.0 + nudge * 0.5;
            }
            case SampleRole::Kick:  return nudge * 0.5;
            case SampleRole::Hat:
            case SampleRole::Click: return nudge;
        }
        return 0.0;
    }

    SampleRole role;
    std::atomic<const SampleData*> main { nullptr }, accentAlt { nullptr };
    Voice voices[6];
    float sr = 44100.0f, m[4] = { 0.5f, 0.5f, 0.5f, 0.3f }, beatSec = 60.0f / 126.0f, pitchOffset = 0.0f, nextDecay = 1.0f;
    Svf f1L, f1R, fbHp, fbLp, fbHp2, fbLp2;
    std::vector<float> bufL, bufR;
    int w = 0;
};

} // namespace kolv
