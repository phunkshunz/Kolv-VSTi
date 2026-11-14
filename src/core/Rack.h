#pragma once
// KOLV — RACKET
// Sex spår. Varje spår spelar ett BETONG-ljud (sampelmotorn), KOLVs synt eller en inladdad plugg.
// Sedan, per spår: BANOR-insatser (filter, kross, hacka) och sändning till dub-ekot.
// Mastern: STÖK (KROSS och SKEV på allt utom kicken), ekot, kickens pump och mjuk mättning.
// Byt motor: rack.setEngine (kolv::Bass, std::make_unique<DinArmeringBas>()) — anropas INTE från audio-tråden.

#include "Engines.h"
#include "SampleEngine.h"
#include "AcidEngine.h"
#include "Sequencer.h"
#include "Banor.h"
#include <array>
#include <atomic>

namespace kolv
{

// Tempo-synkat ping-pong-eko med mörk, bandig återkoppling (som i gamla KOLV)
struct DubEcho
{
    std::vector<float> bufL, bufR;
    int w = 0;
    float sr = 44100.0f;
    Svf hpL, hpR, lpL, lpR;
    float wobPh = 0.0f;

    void prepare (double s)
    {
        sr = (float) s;
        const size_t len = (size_t) (sr * 3.2f) + 8;
        bufL.assign (len, 0.0f); bufR.assign (len, 0.0f);
        reset();
    }
    void reset() noexcept
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f);
        w = 0; hpL.reset(); hpR.reset(); lpL.reset(); lpR.reset();
    }

    // in: mono-sändning. Adderar ekot (bara det våta) till L/R.
    void process (const float* in, float* L, float* R, int n, float delaySec, float fb, float tone, float level) noexcept
    {
        if (bufL.empty()) return;
        const int len = (int) bufL.size();
        const float base = std::clamp (delaySec * sr, 8.0f, (float) len - 8.0f);
        hpL.set (220.0f, 0.7f, sr); hpR.set (220.0f, 0.7f, sr);
        const float cut = expo (900.0f, 9000.0f, tone);
        lpL.set (cut, 0.8f, sr); lpR.set (cut, 0.8f, sr);
        const float wInc = 0.45f / sr;
        for (int i = 0; i < n; ++i)
        {
            wobPh += wInc; if (wobPh >= 1.0f) wobPh -= 1.0f;
            const float d = base * (1.0f + 0.003f * std::sin (kTwoPi * wobPh)); // lite band-vobbel
            float rp = (float) w - d; while (rp < 0.0f) rp += (float) len;
            const int r0 = (int) rp; const int r1 = (r0 + 1) % len; const float fr = rp - (float) r0;
            const float dl = bufL[(size_t) r0] + (bufL[(size_t) r1] - bufL[(size_t) r0]) * fr;
            const float dr = bufR[(size_t) r0] + (bufR[(size_t) r1] - bufR[(size_t) r0]) * fr;
            // ping-pong: in vänster, studsar höger
            bufL[(size_t) w] = std::tanh (in[i] + lpL.lp (hpL.hp (dr)) * fb);
            bufR[(size_t) w] = std::tanh (lpR.lp (hpR.hp (dl)) * fb);
            if (++w >= len) w = 0;
            L[i] += dl * level; R[i] += dr * level;
        }
    }
};

class Rack
{
public:
    Rack()
    {
        engines[Kick]  = std::make_unique<KickEngine>();
        engines[Hat]   = std::make_unique<HatEngine>();
        engines[Click] = std::make_unique<ClickEngine>();
        engines[Perc]  = std::make_unique<PercEngine>();
        engines[Bass]  = std::make_unique<BassEngine>();
        engines[Stab]  = std::make_unique<StabEngine>();
        const SampleRole roles[kLanes] = { SampleRole::Kick, SampleRole::Hat, SampleRole::Click,
                                           SampleRole::Perc, SampleRole::Bass, SampleRole::Stab };
        for (int l = 0; l < kLanes; ++l) samplers[(size_t) l] = std::make_unique<SampleEngine> (roles[l]);
        for (auto& a : acids) a = std::make_unique<AcidEngine>();
        for (auto& u : mode) u.store (0);
        level.fill (1.0f);
        ekoSend.fill (0.0f);
    }

    void setEngine (int lane, std::unique_ptr<IEngine> e)
    {
        if (lane < 0 || lane >= kLanes || ! e) return;
        if (sr > 0) e->prepare (sr, maxBlock);
        engines[(size_t) lane] = std::move (e);
    }

    IEngine* engine (int lane) noexcept { return (lane >= 0 && lane < kLanes) ? engines[(size_t) lane].get() : nullptr; }

    // ---- BETONG-ljud per spår (message-tråden) ----
    // a = huvudljudet, alt = öppen hat / perc på accent. nullptr = spåret spelar syntmotorn.
    void setSample (int lane, const SampleData* a, const SampleData* alt = nullptr) noexcept
    {
        if (lane < 0 || lane >= kLanes) return;
        samplers[(size_t) lane]->setSample (a, alt);
        mode[(size_t) lane].store (a != nullptr ? 1 : 0, std::memory_order_release);
    }
    bool usesSample (int lane) const noexcept { return lane >= 0 && lane < kLanes && mode[(size_t) lane].load() == 1; }

    // Gamla KOLV-synten på spåret (message-tråden)
    void setAcid (int lane, int recipe, unsigned variant) noexcept
    {
        if (lane < 0 || lane >= kLanes) return;
        acids[(size_t) lane]->setRecipe (recipe, variant);
        mode[(size_t) lane].store (2, std::memory_order_release);
    }

    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        maxBlock = std::max (1, maxBlockSize);
        for (auto& e : engines) e->prepare (sr, maxBlock);
        for (auto& e : samplers) e->prepare (sr, maxBlock);
        for (auto& e : acids) e->prepare (sr, maxBlock);
        for (auto& b : laneL) b.assign ((size_t) maxBlock, 0.0f);
        for (auto& b : laneR) b.assign ((size_t) maxBlock, 0.0f);
        kickL.assign ((size_t) maxBlock, 0.0f); kickR.assign ((size_t) maxBlock, 0.0f);
        busL.assign ((size_t) maxBlock, 0.0f);  busR.assign ((size_t) maxBlock, 0.0f);
        ekoIn.assign ((size_t) maxBlock, 0.0f);
        pumpShape.assign ((size_t) maxBlock, 0.0f);
        skevL.assign ((size_t) (sr * 0.05) + 8, 0.0f); skevR.assign (skevL.size(), 0.0f);
        {   // MULLER: fyra fördröjningar som matar varandra (ett mörkt betongrum, ~40-90 ms)
            static const double ms[4] = { 41.3, 53.9, 67.1, 89.7 };
            for (int k = 0; k < 4; ++k) { rumble[(size_t) k].assign ((size_t) (sr * ms[k] * 0.001) + 2, 0.0f); rumblePos[(size_t) k] = 0; }
        }
        echo.prepare (sr);
        reset();
    }

    void reset() noexcept
    {
        for (auto& e : engines) e->reset();
        for (auto& e : samplers) e->reset();
        for (auto& e : acids) e->reset();
        for (auto& f : insL) f.reset();
        for (auto& f : insR) f.reset();
        for (auto& c : crushHold) c = {};
        echo.reset();
        std::fill (skevL.begin(), skevL.end(), 0.0f); std::fill (skevR.begin(), skevR.end(), 0.0f);
        skevW = 0; pumpEnv = 0.0f;
    }

    void setTempo (double bpm) noexcept
    {
        for (auto& e : engines) e->setTempo (bpm);
        for (auto& e : samplers) e->setTempo (bpm);
        beatSec = (float) (60.0 / std::clamp (bpm, 40.0, 300.0));
        // pumpen återhämtar sig på ungefär en halv slag
        pumpCoef = decayCoef ((float) (30.0 / std::clamp (bpm, 40.0, 300.0)), (float) sr);
    }

    void applyMacros (const BarState& st, const float (*offset)[kMacros] = nullptr) noexcept
    {
        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
            {
                const float v = std::clamp (st.macro[l][m] + (offset ? offset[l][m] : 0.0f), 0.0f, 1.0f);
                engines[(size_t) l]->setMacro (m, v);
                samplers[(size_t) l]->setMacro (m, v);
                acids[(size_t) l]->setMacro (m, v);
            }
    }

    void setPitchOffset (int lane, float semis) noexcept
    {
        basePitch[(size_t) lane] = semis;
        engines[(size_t) lane]->setPitchOffset (semis);
        samplers[(size_t) lane]->setPitchOffset (semis);
        acids[(size_t) lane]->setPitchOffset (semis);
    }

    std::array<float, kLanes> level {};
    std::array<float, kLanes> basePitch {};
    std::array<bool, kLanes> detuned {};
    std::array<float, kLanes> ekoSend {};  // 0..1 konstant sändning till ekot
    // Spår som spelas av en extern plugg (racket): inbyggd motor tystas, externt ljud läggs in i stället
    std::array<bool, kLanes> external {};
    std::array<bool, kLanes> direct {};   // EGNA UTGÅNGAR: spåret går ut på en egen buss i stället för mixen
    const float* laneOutL (int l) const noexcept { return laneL[(size_t) l].data(); }
    const float* laneOutR (int l) const noexcept { return laneR[(size_t) l].data(); }
    float pump = 0.5f;     // 0..1 sidechain-djup
    float master = 0.8f;
    // STÖK
    float kross = 0.0f, skev = 0.0f;
    // MÖRKERSTEGET: MULLER (kickrummet under allt), TRYCK (klipp, parallellkomp, mättning), MÖRKER (ingen gnistrande diskant)
    float muller = 0.0f, tryck = 0.0f, morker = 0.0f;
    float ekoBeats = 0.75f, ekoFb = 0.55f, ekoTone = 0.45f, ekoLevel = 0.7f;
    const Banor* banor = nullptr;  // insatser per spår (filter, kross, hacka, eko-kast)
    // Effektplats per spår (en plugg i KOLVs rack). Anropas i audio-tråden, på plats.
    void (*fxHook) (void* ctx, int lane, float* L, float* R, int n) = nullptr;
    void* fxCtx = nullptr;

    // Renderar n sampel (n <= maxBlock) och skriver (inte adderar) till outL/outR.
    void render (const Event* ev, int numEvents, float* outL, float* outR, int n,
                 const float* const* extL = nullptr, const float* const* extR = nullptr,
                 const int* ghost = nullptr, int ghostN = 0) noexcept
    {
        int gi = 0;   // NAV: BETONGs kickar trycker också pumpen
        if (kickL.empty()) return;
        n = std::min (n, maxBlock);
        for (int l = 0; l < kLanes; ++l)
        {
            std::fill_n (laneL[(size_t) l].data(), n, 0.0f);
            std::fill_n (laneR[(size_t) l].data(), n, 0.0f);
        }

        // 1. motorerna, sampelexakt mellan händelserna
        int pos = 0, e = 0;
        while (pos < n)
        {
            while (e < numEvents && ev[e].offset <= pos)
            {
                const auto& x = ev[e++];
                if (! external[(size_t) x.lane])
                {
                    if (x.detune != 0.0f || detuned[(size_t) x.lane])
                    {
                        active (x.lane)->setPitchOffset (basePitch[(size_t) x.lane] + x.detune);
                        detuned[(size_t) x.lane] = x.detune != 0.0f;
                    }
                    if (x.decayMul != 1.0f) active (x.lane)->setNextDecay (x.decayMul);
                    active (x.lane)->trigger (x.note, x.vel, x.accent, x.gate);
                }
                if (x.lane == Kick) pumpTrigger = true;
            }
            const int next = e < numEvents ? std::min (n, std::max (pos + 1, ev[e].offset)) : n;
            const int len = next - pos;
            for (int i = 0; i < len; ++i)
            {
                while (gi < ghostN && ghost[gi] <= pos + i) { pumpTrigger = true; ++gi; }
                if (pumpTrigger) { pumpEnv = 1.0f; pumpTrigger = false; }
                pumpShape[(size_t) (pos + i)] = pumpEnv;
                pumpEnv *= pumpCoef;
            }
            for (int l = 0; l < kLanes; ++l)
                if (! external[(size_t) l])
                    renderLane (l, laneL[(size_t) l].data() + pos, laneR[(size_t) l].data() + pos, len);
            pos = next;
        }

        // 2. pluggar i racket
        if (extL != nullptr && extR != nullptr)
            for (int l = 0; l < kLanes; ++l)
            {
                if (! external[(size_t) l] || extL[l] == nullptr || extR[l] == nullptr) continue;
                float* L = laneL[(size_t) l].data();
                float* R = laneR[(size_t) l].data();
                for (int i = 0; i < n; ++i) { L[i] += extL[l][i]; R[i] += extR[l][i]; }
            }

        // 3. BANOR-insatser per spår
        if (banor != nullptr)
            for (int l = 0; l < kLanes; ++l) inserts (l, n);
        if (fxHook != nullptr)
            for (int l = 0; l < kLanes; ++l) fxHook (fxCtx, l, laneL[(size_t) l].data(), laneR[(size_t) l].data(), n);

        // 4. mixa: kick för sig (pumpar), resten på bussen, sändningar till ekot
        std::fill_n (kickL.data(), n, 0.0f); std::fill_n (kickR.data(), n, 0.0f);
        std::fill_n (busL.data(), n, 0.0f);  std::fill_n (busR.data(), n, 0.0f);
        std::fill_n (ekoIn.data(), n, 0.0f);
        for (int l = 0; l < kLanes; ++l)
        {
            const float g = level[(size_t) l];
            if (direct[(size_t) l])
            {
                float* dl = laneL[(size_t) l].data();
                float* dr = laneR[(size_t) l].data();
                for (int i = 0; i < n; ++i) { dl[i] *= g; dr[i] *= g; }
                continue;
            }
            float* L = l == Kick ? kickL.data() : busL.data();
            float* R = l == Kick ? kickR.data() : busR.data();
            const float* a = laneL[(size_t) l].data();
            const float* b = laneR[(size_t) l].data();
            for (int i = 0; i < n; ++i) { L[i] += a[i] * g; R[i] += b[i] * g; }

            const bool throws = banor != nullptr && banor->any (BEko, l);
            if (ekoSend[(size_t) l] <= 0.0001f && ! throws) continue;
            for (int i = 0; i < n; ++i)
            {
                float s = ekoSend[(size_t) l];
                if (throws) s += std::fabs (banor->mod (BEko, l, i));
                ekoIn[(size_t) i] += (a[i] + b[i]) * 0.5f * g * std::min (s, 1.5f);
            }
        }

        // 5. STÖK på bussen (inte kicken: den är lagen)
        if (kross > 0.001f) crushBus (n);
        if (skev > 0.001f) skevBus (n);
        echo.process (ekoIn.data(), busL.data(), busR.data(), n, beatSec * ekoBeats, ekoFb, ekoTone, ekoLevel);

        // 6. MÖRKERSTEGET, pump, mättning
        const float fsr = (float) sr;
        const float mkLp = 1.0f - std::exp (-6.2831853f * expo (20000.0f, 2200.0f, morker) / fsr);   // MÖRKER: bussens diskant
        const float rbLp = 1.0f - std::exp (-6.2831853f * 900.0f / fsr), rbOut = 1.0f - std::exp (-6.2831853f * 150.0f / fsr);
        const float rbHp = 1.0f - std::exp (-6.2831853f * 32.0f / fsr);
        const float compAtk = 1.0f - std::exp (-1.0f / (0.0008f * fsr)), compRel = 1.0f - std::exp (-1.0f / (0.07f * fsr));
        const float kickDrive = 1.0f + 3.0f * tryck, kickNorm = 1.0f / std::tanh (kickDrive);
        for (int i = 0; i < n; ++i)
        {
            const float duck = 1.0f - pump * 0.85f * pumpShape[(size_t) i];
            float kl = kickL[(size_t) i], kr = kickR[(size_t) i];
            float bl = busL[(size_t) i], br = busR[(size_t) i];

            // MÖRKER: allt utom kicken tappar sin gnistrande topp (två poler, mjukt)
            if (morker > 0.001f)
            {
                mk1L += (bl - mk1L) * mkLp; mk2L += (mk1L - mk2L) * mkLp;
                mk1R += (br - mk1R) * mkLp; mk2R += (mk1R - mk2R) * mkLp;
                bl = mk2L * (1.0f + 0.25f * morker); br = mk2R * (1.0f + 0.25f * morker);
            }

            // TRYCK: kicken klipps hårt och blir platt och tung; bussen parallellkomprimeras och mättas
            if (tryck > 0.001f)
            {
                kl = std::tanh (kl * kickDrive) * kickNorm; kr = std::tanh (kr * kickDrive) * kickNorm;
                const float lev = std::max (std::fabs (bl), std::fabs (br));
                compEnv += (lev - compEnv) * (lev > compEnv ? compAtk : compRel);
                const float th = 0.12f;
                const float gr = compEnv > th ? th / compEnv : 1.0f;           // hård kompression (oändlig ratio över tröskeln)
                const float par = tryck * 0.9f;
                const float mk = 2.2f;                                          // makeup för den hårt komprimerade kopian
                bl += (std::tanh (bl * gr * mk * 1.4f) * 0.8f - bl) * par * 0.6f + bl * gr * mk * par * 0.25f;
                br += (std::tanh (br * gr * mk * 1.4f) * 0.8f - br) * par * 0.6f + br * gr * mk * par * 0.25f;
                // osymmetrisk mättning: jämna övertoner, fläsk
                const float a = 0.6f * tryck;
                bl = bl + a * 0.15f * bl * bl - a * 0.15f * mkDc; br = br + a * 0.15f * br * br - a * 0.15f * mkDc;
                mkDc += ((bl * bl + br * br) * 0.5f - mkDc) * 0.0005f;
            }

            float l = kl + bl * duck;
            float r = kr + br * duck;

            // MULLER: kicken genom det mörka rummet, bara basen kvar, duckad av kicken själv
            if (muller > 0.001f)
            {
                const float in = (kickL[(size_t) i] + kickR[(size_t) i]) * 0.5f;
                std::array<float, 4> o {};
                for (int k = 0; k < 4; ++k) o[(size_t) k] = rumble[(size_t) k][(size_t) rumblePos[(size_t) k]];
                const float h1 = o[0] + o[1], h2 = o[0] - o[1], h3 = o[2] + o[3], h4 = o[2] - o[3];
                const std::array<float, 4> mx { (h1 + h3) * 0.5f, (h2 + h4) * 0.5f, (h1 - h3) * 0.5f, (h2 - h4) * 0.5f };
                const float fb = 0.80f + 0.12f * muller;
                for (int k = 0; k < 4; ++k)
                {
                    rbLpS[(size_t) k] += (mx[(size_t) k] - rbLpS[(size_t) k]) * rbLp;
                    rumble[(size_t) k][(size_t) rumblePos[(size_t) k]] = std::tanh (in * 0.6f + rbLpS[(size_t) k] * fb);
                    if (++rumblePos[(size_t) k] >= (int) rumble[(size_t) k].size()) rumblePos[(size_t) k] = 0;
                }
                float wet = (o[0] + o[1] + o[2] + o[3]) * 0.25f;
                rb1 += (wet - rb1) * rbOut; rb2 += (rb1 - rb2) * rbOut;      // bara basen
                rbHpS += (rb2 - rbHpS) * rbHp;                                 // och ingen DC-mull
                const float sub = (rb2 - rbHpS) * (1.0f - 0.95f * pumpShape[(size_t) i]) * muller * 2.6f;
                l += sub; r += sub;
            }

            const float drive = master * 1.2f * (1.0f + 0.6f * tryck);
            l = std::tanh (l * drive) * 0.9f;
            r = std::tanh (r * drive) * 0.9f;
            if (! std::isfinite (l)) l = 0.0f;
            if (! std::isfinite (r)) r = 0.0f;
            outL[i] = l; outR[i] = r;
        }
    }

private:
    std::array<std::unique_ptr<IEngine>, kLanes> engines;
    std::array<std::unique_ptr<SampleEngine>, kLanes> samplers;
    std::array<std::unique_ptr<AcidEngine>, kLanes> acids;
    std::array<std::atomic<int>, kLanes> mode; // 0 synt, 1 sampel, 2 gamla KOLV
    std::array<std::vector<float>, kLanes> laneL, laneR;
    std::vector<float> kickL, kickR, busL, busR, ekoIn;
    std::vector<float> pumpShape;
    // MÖRKERSTEGET
    std::array<std::vector<float>, 4> rumble;
    std::array<int, 4> rumblePos {};
    std::array<float, 4> rbLpS {};
    float rb1 = 0, rb2 = 0, rbHpS = 0, mk1L = 0, mk2L = 0, mk1R = 0, mk2R = 0, compEnv = 0, mkDc = 0;
    std::array<Svf, kLanes> insL, insR;
    struct Crush { float hl = 0, hr = 0, cnt = 0; };
    std::array<Crush, kLanes> crushHold {};
    Crush busCrush {};
    DubEcho echo;
    std::vector<float> skevL, skevR;
    int skevW = 0;
    float skevPh1 = 0.0f, skevPh2 = 0.0f;
    double sr = 0.0;
    int maxBlock = 512;
    float pumpEnv = 0.0f, pumpCoef = 0.999f, beatSec = 0.476f;
    bool pumpTrigger = false;

    IEngine* active (int l) noexcept
    {
        switch (mode[(size_t) l].load (std::memory_order_acquire))
        {
            case 1:  return samplers[(size_t) l].get();
            case 2:  return acids[(size_t) l].get();
            default: return engines[(size_t) l].get();
        }
    }

    // Båda motorerna renderas, så att svansen från den gamla ringar ut när man byter ljud
    void renderLane (int l, float* L, float* R, int n) noexcept
    {
        engines[(size_t) l]->render (L, R, n);
        samplers[(size_t) l]->render (L, R, n);
        acids[(size_t) l]->render (L, R, n);
    }

    static float crushSample (float x, float bits) noexcept
    {
        const float q = std::pow (2.0f, bits);
        return std::round (x * q) / q;
    }

    void inserts (int l, int n) noexcept
    {
        float* L = laneL[(size_t) l].data();
        float* R = laneR[(size_t) l].data();
        const float fsr = (float) sr;

        // FILTER: plus = lågpass som stängs på slaget, minus = högpass som öppnas
        if (banor->any (BFilter, l))
            for (int i = 0; i < n; ++i)
            {
                const float m = std::clamp (banor->mod (BFilter, l, i), -1.0f, 1.0f);
                if ((i & 15) == 0)
                {
                    if (m >= 0.0f) { insL[(size_t) l].set (expo (19000.0f, 350.0f, m), 1.8f, fsr); insR[(size_t) l].set (expo (19000.0f, 350.0f, m), 1.8f, fsr); }
                    else { insL[(size_t) l].set (expo (20.0f, 2500.0f, -m), 1.2f, fsr); insR[(size_t) l].set (expo (20.0f, 2500.0f, -m), 1.2f, fsr); }
                }
                if (m >= 0.0f) { L[i] = insL[(size_t) l].lp (L[i]); R[i] = insR[(size_t) l].lp (R[i]); }
                else { L[i] = insL[(size_t) l].hp (L[i]); R[i] = insR[(size_t) l].hp (R[i]); }
            }

        // KROSS: färre bitar och lägre samplerate på slaget
        if (banor->any (BKross, l))
        {
            auto& c = crushHold[(size_t) l];
            for (int i = 0; i < n; ++i)
            {
                const float m = std::clamp (std::fabs (banor->mod (BKross, l, i)), 0.0f, 1.0f);
                if (m < 0.01f) continue;
                const float hold = 1.0f + m * 24.0f;
                if ((c.cnt += 1.0f) >= hold) { c.cnt = 0.0f; c.hl = L[i]; c.hr = R[i]; }
                const float bits = 12.0f - 9.0f * m;
                const float wl = crushSample (c.hl, bits), wr = crushSample (c.hr, bits);
                L[i] += (wl - L[i]) * std::min (1.0f, m * 2.0f);
                R[i] += (wr - R[i]) * std::min (1.0f, m * 2.0f);
            }
        }

        // HACKA: volymen hackas ner på slaget
        if (banor->any (BHacka, l))
            for (int i = 0; i < n; ++i)
            {
                const float g = 1.0f - std::clamp (std::fabs (banor->mod (BHacka, l, i)), 0.0f, 1.0f);
                L[i] *= g; R[i] *= g;
            }
    }

    void crushBus (int n) noexcept
    {
        const float hold = 1.0f + kross * kross * 16.0f;
        const float bits = 14.0f - 10.0f * kross;
        for (int i = 0; i < n; ++i)
        {
            if ((busCrush.cnt += 1.0f) >= hold) { busCrush.cnt = 0.0f; busCrush.hl = busL[(size_t) i]; busCrush.hr = busR[(size_t) i]; }
            const float mix = std::min (1.0f, kross * 1.6f);
            busL[(size_t) i] += (crushSample (busCrush.hl, bits) - busL[(size_t) i]) * mix;
            busR[(size_t) i] += (crushSample (busCrush.hr, bits) - busR[(size_t) i]) * mix;
        }
    }

    // SKEV: bandvobbel (wow + flutter) på bussen
    void skevBus (int n) noexcept
    {
        const int len = (int) skevL.size();
        if (len < 16) return;
        const float fsr = (float) sr;
        const float i1 = 0.55f / fsr, i2 = 5.3f / fsr;
        const float depth = skev * 0.0045f * fsr; // upp till 4.5 ms
        const float base = depth + 0.0015f * fsr;
        for (int i = 0; i < n; ++i)
        {
            skevPh1 += i1; if (skevPh1 >= 1.0f) skevPh1 -= 1.0f;
            skevPh2 += i2; if (skevPh2 >= 1.0f) skevPh2 -= 1.0f;
            skevL[(size_t) skevW] = busL[(size_t) i];
            skevR[(size_t) skevW] = busR[(size_t) i];
            const float d = base + depth * (0.8f * std::sin (kTwoPi * skevPh1) + 0.2f * std::sin (kTwoPi * skevPh2));
            float rp = (float) skevW - d; while (rp < 0.0f) rp += (float) len;
            const int r0 = (int) rp; const int r1 = (r0 + 1) % len; const float fr = rp - (float) r0;
            busL[(size_t) i] = skevL[(size_t) r0] + (skevL[(size_t) r1] - skevL[(size_t) r0]) * fr;
            busR[(size_t) i] = skevR[(size_t) r0] + (skevR[(size_t) r1] - skevR[(size_t) r0]) * fr;
            if (++skevW >= len) skevW = 0;
        }
    }
};

} // namespace kolv
