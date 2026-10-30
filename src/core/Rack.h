#pragma once
// KOLV — RACKET
// Sex motorer, en per spår. Kicken pumpar allt annat (inbyggd sidechain), sedan mjuk master-mättnad.
// Byt motor: rack.setEngine (kolv::Bass, std::make_unique<DinArmeringBas>()) — anropas INTE från audio-tråden.

#include "Engines.h"
#include "SampleEngine.h"
#include "Sequencer.h"
#include <array>

namespace kolv
{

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
        for (auto& u : useSample) u.store (false);
        level.fill (1.0f);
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
        useSample[(size_t) lane].store (a != nullptr, std::memory_order_release);
    }
    bool usesSample (int lane) const noexcept { return lane >= 0 && lane < kLanes && useSample[(size_t) lane].load(); }

    void prepare (double sampleRate, int maxBlockSize)
    {
        sr = sampleRate;
        maxBlock = std::max (1, maxBlockSize);
        for (auto& e : engines) e->prepare (sr, maxBlock);
        for (auto& e : samplers) e->prepare (sr, maxBlock);
        kickL.assign ((size_t) maxBlock, 0.0f); kickR.assign ((size_t) maxBlock, 0.0f);
        busL.assign ((size_t) maxBlock, 0.0f);  busR.assign ((size_t) maxBlock, 0.0f);
        pumpShape.assign ((size_t) maxBlock, 0.0f);
        pumpEnv = 0.0f;
    }

    void reset() noexcept { for (auto& e : engines) e->reset(); for (auto& e : samplers) e->reset(); pumpEnv = 0.0f; }

    void setTempo (double bpm) noexcept
    {
        for (auto& e : engines) e->setTempo (bpm);
        for (auto& e : samplers) e->setTempo (bpm);
        // pumpen återhämtar sig på ungefär en halv slag
        pumpCoef = decayCoef ((float) (30.0 / std::clamp (bpm, 40.0, 300.0)), (float) sr);
    }

    void applyMacros (const BarState& st) noexcept
    {
        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
            {
                engines[(size_t) l]->setMacro (m, st.macro[l][m]);
                samplers[(size_t) l]->setMacro (m, st.macro[l][m]);
            }
    }

    std::array<float, kLanes> level {};
    // Spår som spelas av en extern plugg (racket): inbyggd motor tystas, externt ljud läggs in i stället
    std::array<bool, kLanes> external {};
    float pump = 0.5f;     // 0..1 sidechain-djup
    float master = 0.8f;

    // Renderar n sampel (n <= maxBlock) och skriver (inte adderar) till outL/outR.
    void render (const Event* ev, int numEvents, float* outL, float* outR, int n,
                 const float* const* extL = nullptr, const float* const* extR = nullptr) noexcept
    {
        if (kickL.empty()) return;
        n = std::min (n, maxBlock);
        std::fill_n (kickL.data(), n, 0.0f); std::fill_n (kickR.data(), n, 0.0f);
        std::fill_n (busL.data(), n, 0.0f);  std::fill_n (busR.data(), n, 0.0f);

        int pos = 0, e = 0;
        while (pos < n)
        {
            while (e < numEvents && ev[e].offset <= pos)
            {
                const auto& x = ev[e++];
                if (! external[(size_t) x.lane]) active (x.lane)->trigger (x.note, x.vel, x.accent, x.gate);
                if (x.lane == Kick) pumpTrigger = true;
            }
            const int next = e < numEvents ? std::min (n, std::max (pos + 1, ev[e].offset)) : n;
            const int len = next - pos;
            renderSegment (pos, len);
            pos = next;
        }

        if (extL != nullptr && extR != nullptr)
            for (int l = 0; l < kLanes; ++l)
            {
                if (! external[(size_t) l] || extL[l] == nullptr || extR[l] == nullptr) continue;
                float* L = l == Kick ? kickL.data() : busL.data();
                float* R = l == Kick ? kickR.data() : busR.data();
                const float g = level[(size_t) l];
                for (int i = 0; i < n; ++i) { L[i] += extL[l][i] * g; R[i] += extR[l][i] * g; }
            }

        for (int i = 0; i < n; ++i)
        {
            const float duck = 1.0f - pump * 0.85f * pumpShape[(size_t) i];
            float l = kickL[(size_t) i] + busL[(size_t) i] * duck;
            float r = kickR[(size_t) i] + busR[(size_t) i] * duck;
            l = std::tanh (l * master * 1.2f) * 0.9f;
            r = std::tanh (r * master * 1.2f) * 0.9f;
            if (! std::isfinite (l)) l = 0.0f;
            if (! std::isfinite (r)) r = 0.0f;
            outL[i] = l; outR[i] = r;
        }
    }

private:
    std::array<std::unique_ptr<IEngine>, kLanes> engines;
    std::array<std::unique_ptr<SampleEngine>, kLanes> samplers;
    std::array<std::atomic<bool>, kLanes> useSample;

    IEngine* active (int l) noexcept
    {
        return useSample[(size_t) l].load (std::memory_order_acquire) ? (IEngine*) samplers[(size_t) l].get() : engines[(size_t) l].get();
    }

    // Båda motorerna renderas, så att svansen från den gamla ringar ut när man byter ljud
    void renderLane (int l, float* L, float* R, int n) noexcept
    {
        engines[(size_t) l]->render (L, R, n);
        samplers[(size_t) l]->render (L, R, n);
    }
    std::vector<float> kickL, kickR, busL, busR;
    std::vector<float> pumpShape;
    double sr = 0.0;
    int maxBlock = 512;
    float pumpEnv = 0.0f, pumpCoef = 0.999f;
    bool pumpTrigger = false;

    void renderSegment (int pos, int len) noexcept
    {
        // pumpkurvan följer kickens händelser sampelexakt
        for (int i = 0; i < len; ++i)
        {
            if (pumpTrigger) { pumpEnv = 1.0f; pumpTrigger = false; }
            pumpShape[(size_t) (pos + i)] = pumpEnv;
            pumpEnv *= pumpCoef;
        }

        for (int l = 0; l < kLanes; ++l)
        {
            const float g = level[(size_t) l];
            if (external[(size_t) l]) continue; // spelas av en plugg i racket
            if (g <= 0.0001f) { silentRender (l, len); continue; }
            float* L = (l == Kick ? kickL.data() : busL.data()) + pos;
            float* R = (l == Kick ? kickR.data() : busR.data()) + pos;
            if (g == 1.0f) { renderLane (l, L, R, len); continue; }
            // nivå ≠ 1: rendera i temp-område (bus-bufferten används inte efter pos+len än)
            float tmpL[256], tmpR[256];
            for (int done = 0; done < len; done += 256)
            {
                const int c = std::min (256, len - done);
                std::fill_n (tmpL, c, 0.0f); std::fill_n (tmpR, c, 0.0f);
                renderLane (l, tmpL, tmpR, c);
                for (int i = 0; i < c; ++i) { L[done + i] += tmpL[i] * g; R[done + i] += tmpR[i] * g; }
            }
        }
    }

    void silentRender (int l, int len) noexcept
    {
        // motorn måste ticka vidare (delay-svansar, envelopes) även när spåret är nerdraget
        float tmpL[256], tmpR[256];
        for (int done = 0; done < len; done += 256)
        {
            const int c = std::min (256, len - done);
            std::fill_n (tmpL, c, 0.0f); std::fill_n (tmpR, c, 0.0f);
            renderLane (l, tmpL, tmpR, c);
        }
    }
};

} // namespace kolv
