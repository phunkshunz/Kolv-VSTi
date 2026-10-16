#pragma once

#include "Dsp.h"
#include "Sequencer.h"
#include <array>
#include <memory>
#include <vector>

// KOLV: motorn. En monofonisk röst med två oscillatorer + sub, ladder-filter, accent, slide,
// OLJA (analog drift), ROST (distorsion) och STÖK: VECK, SKEV, FM, KROSS och EKO.
//
// Två pass per block:
//  1. Styrpasset (vanlig samplerate) räknar tonhöjd, cutoff, volym och alla moduleringar
//     sample för sample, så att noter och banornas slag hamnar exakt rätt.
//  2. Ljudpasset kör oscillatorer, filter och distorsion i 4x oversampling.
// SÄKERHETSVENTILEN sitter efter motorn, i processorn.
namespace kolv
{
struct EngineParams
{
    float morph = 0.0f;       // vågform 0 = såg, 1 = fyrkant
    int   octave = 0;         // -2..+1
    float osc2Level = 0.0f;
    float osc2Semi = 0.0f;    // -12..+12
    float osc2Fine = 7.0f;    // cent
    float subLevel = 0.35f;
    int   filterMode = Ladder::Acid18;
    float cutoff = 420.0f;    // Hz
    float reso = 0.55f;
    float envMod = 0.55f;
    float fDecayMs = 300.0f;
    float accent = 0.6f;
    float keytrack = 0.4f;
    float fDrive = 0.3f;
    float aDecayMs = 2000.0f; // >= 1999 = håll
    float releaseMs = 40.0f;
    float glideMs = 70.0f;
    float olja = 0.25f;
    float rost = 0.2f;
    float volumeDb = 0.0f;
    // STÖK
    float veck = 0.0f;        // wavefolder
    float skev = 0.0f;        // fasskevning
    float fm = 0.0f;          // osc 2 -> osc 1
    float bits = 0.0f;        // KROSS: bitar
    float decim = 0.0f;       // KROSS: decimering
    // EKO
    float echoSec = 0.35f;
    float echoFb = 0.5f;
    float echoTone = 0.45f;
    float echoWobble = 0.2f;
    float echoSend = 0.0f;
    float echoLevel = 0.6f;
};

class Engine
{
public:
    static constexpr int kLanes = kEuclid;

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        os = std::make_unique<juce::dsp::Oversampling<float>> (1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxBlock);
        for (auto* v : { &aF1, &aF2, &aCut, &aAmp, &aK, &aMorph, &aOsc2, &aSub, &aDrv, &aRost, &aVeck, &aSkev, &aFm, &aDecim, &aSend, &mono })
            v->assign ((size_t) maxBlock, 0.0f);
        aReset.assign ((size_t) maxBlock, 0);

        const double fs4 = sr * 4.0;
        for (auto* d : { &drift1, &drift2, &driftC }) d->prepare (sr, juce::Random::getSystemRandom().nextInt64());
        dcBlock.setCutoff (8.0f, sr);
        rostTone.setCutoff (16000.0f, fs4);
        rostLow.setCutoff (110.0f, fs4);
        filter.reset();
        crusher.reset();
        echo.prepare (sr);

        auto setSmooth = [this] (auto& s, float v, double t) { s.reset (sr, t); s.setCurrentAndTargetValue (v); };
        setSmooth (sCut, p.cutoff, 0.02);
        setSmooth (sReso, p.reso, 0.02);
        setSmooth (sEnv, p.envMod, 0.02);
        setSmooth (sMorph, p.morph, 0.02);
        setSmooth (sOsc2, p.osc2Level, 0.02);
        setSmooth (sSub, p.subLevel, 0.02);
        setSmooth (sDrv, p.fDrive, 0.02);
        setSmooth (sRost, p.rost, 0.03);
        setSmooth (sVol, juce::Decibels::decibelsToGain (p.volumeDb), 0.03);
        setSmooth (sKey, p.keytrack, 0.02);
        setSmooth (sVeck, p.veck, 0.02);
        setSmooth (sSkev, p.skev, 0.02);
        setSmooth (sFm, p.fm, 0.02);
        setSmooth (sBits, p.bits, 0.02);
        setSmooth (sDecim, p.decim, 0.02);
        setSmooth (sSend, p.echoSend, 0.02);
        prevCut = p.cutoff; prevAmp = 0.0f;
        ampStage = Idle; ampValue = 0.0f; fEnv = 0.0f; accTrig = accSm = 0.0f;
        numHeld = 0; gate = false;
        laneEnv.fill (0.0f);
    }

    // Fördröjning från oversamplingen, rapporteras till DAW:en (ventilen lägger till sin egen).
    int getLatency() const { return (int) std::round (os->getLatencyInSamples()); }

    void setParams (const EngineParams& np)
    {
        p = np;
        sCut.setTargetValue (juce::jlimit (30.0f, 16000.0f, p.cutoff));
        sReso.setTargetValue (p.reso);
        sEnv.setTargetValue (p.envMod);
        sMorph.setTargetValue (p.morph);
        sOsc2.setTargetValue (p.osc2Level);
        sSub.setTargetValue (p.subLevel);
        sDrv.setTargetValue (p.fDrive);
        sRost.setTargetValue (p.rost);
        sVol.setTargetValue (juce::Decibels::decibelsToGain (p.volumeDb));
        sKey.setTargetValue (p.keytrack);
        sVeck.setTargetValue (p.veck);
        sSkev.setTargetValue (p.skev);
        sFm.setTargetValue (p.fm);
        sBits.setTargetValue (p.bits);
        sDecim.setTargetValue (p.decim);
        sSend.setTargetValue (p.echoSend);
    }

    //==============================================================================
    // MIDI: senast tryckta tangent vinner. Överlappande noter = slide (som på en 303).
    void midiNoteOn (int note, float velocity01)
    {
        removeHeld (note);
        if (numHeld < (int) held.size()) held[(size_t) numHeld++] = note;
        trigger (note, velocity01 >= 0.78f, gate, velocity01);
    }

    void midiNoteOff (int note)
    {
        const bool wasTop = numHeld > 0 && held[(size_t) numHeld - 1] == note;
        removeHeld (note);
        if (! wasTop) return;
        if (numHeld > 0) trigger (held[(size_t) numHeld - 1], lastAccent, true, lastVel); // glid tillbaka
        else release();
    }

    void allNotesOff() { numHeld = 0; release(); }

    // lock01: filter-lås från sekvensern, -1..1 (= -3..+3 oktaver)
    void trigger (int note, bool accent, bool legato, float velocity01 = 0.85f, float lock01 = 0.0f)
    {
        lockTarget = lock01 * 3.0f;
        targetPitch = (float) note;
        lastAccent = accent;
        lastVel = velocity01;
        const bool slide = legato && gate;
        gate = true;
        if (slide)
        {
            sliding = true;  // ingen ny envelope, bara glid till nya tonen
            return;
        }
        sliding = false;
        curPitch = targetPitch;
        noteAccent = accent;
        velGain = 0.7f + 0.3f * velocity01;
        if (ampValue < 0.05f) pendingReset = true; // nollställ fasen bara när det är tyst: ger samma tjoff varje gång
        ampStage = Attack;
        fEnv = 1.0f;
        if (accent) accTrig = 1.0f;
    }

    void release() { gate = false; sliding = false; if (ampStage != Idle) ampStage = Release; }

    //==============================================================================
    // Euklidiska banor: varje slag ger en puls som klingar av och styr ett mål.
    struct Lane { int target = LaneOff; float depth = 0.5f; float decayMs = 200.0f; };

    void setLanes (const std::array<Lane, kLanes>& l) { lanes = l; }

    void laneHit (int l)
    {
        const auto& ln = lanes[(size_t) l];
        if (ln.target == LaneAccent)
            accTrig = juce::jlimit (0.0f, 1.5f, accTrig + ln.depth); // pulsen laddar accenten
        else
            laneEnv[(size_t) l] = 1.0f;
    }

    //==============================================================================
    // Pass 1: styrsignaler för samples [start, end)
    void control (int start, int end)
    {
        const float srF = (float) sr;
        const float attackInc = 1.0f / (0.0015f * srF);
        const bool hold = p.aDecayMs >= 1999.0f;
        const float decCoef = std::exp (std::log (0.001f) / (juce::jmax (0.02f, p.aDecayMs * 0.001f) * srF));
        const float relCoef = std::exp (std::log (0.001f) / (juce::jmax (0.004f, p.releaseMs * 0.001f) * srF));
        const float fDecMs = noteAccent ? juce::jmin (p.fDecayMs, 200.0f) : p.fDecayMs;
        const float fCoef = std::exp (std::log (0.01f) / (juce::jmax (0.02f, fDecMs * 0.001f) * srF));
        const float accCoef = std::exp (-1.0f / (0.2f * srF));
        const float accSmCoef = std::exp (-1.0f / (0.045f * srF));
        const float glideCoef = std::exp (-3.0f / (juce::jmax (0.005f, p.glideMs * 0.001f) * srF));
        const float accAmt = p.accent;
        const float olja = p.olja;
        const float octShift = (float) p.octave * 12.0f;

        std::array<float, kLanes> laneCoef {};
        for (size_t l = 0; l < (size_t) kLanes; ++l)
            laneCoef[l] = std::exp (std::log (0.01f) / (juce::jmax (0.01f, lanes[l].decayMs * 0.001f) * srF));
        const float modSm = std::exp (-1.0f / (0.003f * srF));   // 3 ms utjämning, inga klick
        const float chopSm = std::exp (-1.0f / (0.0015f * srF));
        const float lockSm = std::exp (-1.0f / (0.006f * srF));
        auto smooth = [] (float& state, float target, float c) { state = target + c * (state - target); return state; };

        for (int i = start; i < end; ++i)
        {
            // amp-envelope
            switch (ampStage)
            {
                case Attack:  ampValue += attackInc; if (ampValue >= 1.0f) { ampValue = 1.0f; ampStage = Decay; } break;
                case Decay:   if (! hold) { ampValue *= decCoef; if (ampValue < 0.0001f) { ampValue = 0.0f; ampStage = Idle; } } break;
                case Release: ampValue *= relCoef; if (ampValue < 0.0001f) { ampValue = 0.0f; ampStage = Idle; } break;
                case Idle:    break;
            }

            // euklidiska banor -> mål
            float m[kNumLaneTargets] {};
            for (size_t l = 0; l < (size_t) kLanes; ++l)
            {
                laneEnv[l] *= laneCoef[l];
                const int t = lanes[l].target;
                if (t > LaneOff && t < kNumLaneTargets) m[t] += laneEnv[l] * lanes[l].depth;
            }
            const float modCut  = smooth (mod[LaneCutoff], m[LaneCutoff] * 3.0f, modSm);
            const float modReso = smooth (mod[LaneReso], m[LaneReso] * 0.6f, modSm);
            const float modRost = smooth (mod[LaneRost], m[LaneRost], modSm);
            const float modDec  = smooth (mod[LaneDecay], m[LaneDecay] * 2.0f, modSm);
            const float modPit  = smooth (mod[LanePitch], m[LanePitch] * 12.0f, modSm);
            const float modEcho = smooth (mod[LaneEcho], m[LaneEcho], modSm);
            const float modCr   = smooth (mod[LaneCrush], m[LaneCrush], modSm);
            const float modFold = smooth (mod[LaneFold], m[LaneFold], modSm);
            const float modChop = smooth (mod[LaneChop], juce::jlimit (-1.0f, 1.0f, m[LaneChop]), chopSm);
            lockOct = lockTarget + lockSm * (lockOct - lockTarget);

            fEnv *= std::abs (modDec) > 0.001f
                        ? std::exp (std::log (0.01f) / (juce::jmax (0.02f, fDecMs * std::exp2 (modDec) * 0.001f) * srF))
                        : fCoef;
            accTrig *= accCoef;
            accSm = accTrig + accSmCoef * (accSm - accTrig); // accenten "laddar upp" när flera kommer i rad

            if (sliding) curPitch = targetPitch + glideCoef * (curPitch - targetPitch);

            const float d1 = drift1.next(), d2 = drift2.next(), dc = driftC.next();
            const float pitch = curPitch + octShift + d1 * olja * 0.09f + modPit;   // OLJA: max ±9 cent
            const float f1 = 440.0f * std::exp2 ((pitch - 69.0f) / 12.0f);
            const float f2 = f1 * std::exp2 ((p.osc2Semi + p.osc2Fine * 0.01f + d2 * olja * 0.12f) / 12.0f);

            const float envDepth = sEnv.getNextValue() * (noteAccent ? 1.0f + 0.6f * accAmt : 1.0f);
            const float oct = envDepth * 5.5f * fEnv
                            + accSm * accAmt * 2.2f
                            + sKey.getNextValue() * (curPitch - 57.0f) / 12.0f
                            + dc * olja * 0.18f
                            + modCut + lockOct;
            const float cut = sCut.getNextValue() * std::exp2 (oct);

            const float accGain = noteAccent ? 1.0f + 0.45f * accAmt * juce::jmin (1.0f, accTrig * 2.0f + 0.4f) : 1.0f;
            const float chop = 1.0f - std::abs (modChop); // HACKA: tystar på slaget

            const auto idx = (size_t) i;
            aF1[idx] = f1;
            aF2[idx] = f2;
            aCut[idx] = cut;
            aAmp[idx] = ampValue * accGain * velGain * juce::jlimit (0.0f, 1.0f, chop);
            aK[idx] = 4.15f * std::pow (juce::jlimit (0.0f, 1.0f, sReso.getNextValue() + modReso), 0.9f);
            aMorph[idx] = sMorph.getNextValue();
            aOsc2[idx] = sOsc2.getNextValue();
            aSub[idx] = sSub.getNextValue();
            aDrv[idx] = 0.6f + 3.4f * sDrv.getNextValue();
            aRost[idx] = juce::jlimit (0.0f, 1.0f, sRost.getNextValue() + modRost);
            aVeck[idx] = juce::jlimit (0.0f, 1.0f, sVeck.getNextValue() + modFold);
            aSkev[idx] = sSkev.getNextValue();
            aFm[idx] = sFm.getNextValue();
            aDecim[idx] = juce::jlimit (0.0f, 1.0f, sDecim.getNextValue() + modCr);
            aSend[idx] = juce::jlimit (0.0f, 1.0f, sSend.getNextValue() + modEcho);
            aReset[idx] = pendingReset ? 1 : 0;
            pendingReset = false;
        }
    }

    // Pass 2: ljud för hela blocket, stereo (före ventilen).
    void audio (float* outL, float* outR, int n)
    {
        float* out = mono.data();
        juce::FloatVectorOperations::clear (out, n);
        float* chans[] = { out };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = os->processSamplesUp (block);
        float* x4 = up.getChannelPointer (0);

        const float fs4 = (float) (sr * 4.0);
        const auto mode = (Ladder::Mode) p.filterMode;
        const float olja = p.olja;
        auto& rng = juce::Random::getSystemRandom();

        for (int i = 0; i < n; ++i)
        {
            const auto idx = (size_t) i;
            if (aReset[idx])
            {
                const float r = olja * 0.2f;
                osc1.reset (r * rng.nextFloat());
                osc2.reset (r * rng.nextFloat());
                sub.reset (0.0f);
                filter.reset();
            }
            const float dt1 = aF1[idx] / fs4, dt2 = aF2[idx] / fs4;
            const float morph = aMorph[idx], o2 = aOsc2[idx], sl = aSub[idx], drv = aDrv[idx];
            const float k = aK[idx];
            const float skew = aSkev[idx], fmAmt = aFm[idx], veck = aVeck[idx];
            const float norm = 0.62f / (1.0f + 0.6f * o2 + 0.4f * sl);
            const float rost = aRost[idx];
            const float rg = std::exp (rost * 2.64f);           // 1..14 gånger
            const float rBias = 0.15f * rost;
            const float rComp = 1.0f / (1.0f + 0.08f * (rg - 1.0f));
            const float rWet = juce::jmin (1.0f, rost * 4.0f);
            const float rBiasOut = fastTanh (rBias);
            rostTone.setCutoff (16000.0f - 9000.0f * rost, fs4);

            for (int j = 0; j < 4; ++j)
            {
                const float t = (float) (j + 1) * 0.25f;
                const float cut = prevCut + t * (aCut[idx] - prevCut);
                const float amp = prevAmp + t * (aAmp[idx] - prevAmp);

                // osc 2 först, så att den kan FM-modulera osc 1
                const float v2 = osc2.next (dt2, morph, skew);
                const float dtFm = juce::jlimit (0.0f, 0.45f, dt1 * (1.0f + fmAmt * 3.0f * v2));
                float s = osc1.next (fmAmt > 0.001f ? dtFm : dt1, morph, skew);
                s += o2 * v2;
                s += sl * sub.next (dt1 * 0.5f, 1.0f);
                s *= norm;
                s = fold (s * (1.0f + veck), veck);

                float y = filter.process (s, cut, k, drv, mode, fs4) * amp;

                // ROST: asymmetrisk mättnad, mörkare ju mer man vrider, botten hålls kvar
                const float low = rostLow.lp (y);
                float d = (fastTanh (y * rg + rBias) - rBiasOut) * rComp;
                d = rostTone.lp (d) + low * 0.4f * rost;
                y += rWet * (d - y);

                x4[(size_t) i * 4 + (size_t) j] = y;
            }
            prevCut = aCut[idx];
            prevAmp = aAmp[idx];
        }

        os->processSamplesDown (block);

        for (int i = 0; i < n; ++i)
        {
            float v = crusher.process (out[i], sBits.getNextValue(), aDecim[(size_t) i]);
            v = dcBlock.hp (v) * sVol.getNextValue();
            outL[i] = v;
            outR[i] = v;
            aSend[(size_t) i] *= v; // sändningen till EKO
        }

        echo.process (aSend.data(), outL, outR, n, p.echoSec, p.echoFb, p.echoTone, p.echoWobble, p.echoLevel);
    }

    bool isSounding() const noexcept { return ampStage != Idle; }

private:
    void removeHeld (int note)
    {
        int w = 0;
        for (int r = 0; r < numHeld; ++r)
            if (held[(size_t) r] != note) held[(size_t) w++] = held[(size_t) r];
        numHeld = w;
    }

    enum Stage { Idle, Attack, Decay, Release };

    double sr = 44100.0;
    EngineParams p;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;

    // styrsignaler, en per sample
    std::vector<float> aF1, aF2, aCut, aAmp, aK, aMorph, aOsc2, aSub, aDrv, aRost, aVeck, aSkev, aFm, aDecim, aSend, mono;
    std::vector<char> aReset;

    Osc osc1, osc2, sub;
    Ladder filter;
    Drift drift1, drift2, driftC;
    OnePole dcBlock, rostTone, rostLow;
    Crusher crusher;
    DubDelay echo;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> sCut;
    juce::SmoothedValue<float> sReso, sEnv, sMorph, sOsc2, sSub, sDrv, sRost, sVol, sKey, sVeck, sSkev, sFm, sBits, sDecim, sSend;

    std::array<int, 16> held {};
    int numHeld = 0;
    bool gate = false, sliding = false, noteAccent = false, lastAccent = false, pendingReset = false;
    float lastVel = 0.85f, velGain = 1.0f;
    float curPitch = 45.0f, targetPitch = 45.0f;
    Stage ampStage = Idle;
    float ampValue = 0.0f, fEnv = 0.0f, accTrig = 0.0f, accSm = 0.0f;
    float prevCut = 420.0f, prevAmp = 0.0f;

    std::array<Lane, kLanes> lanes {};
    std::array<float, kLanes> laneEnv {};
    float mod[kNumLaneTargets] {};
    float lockTarget = 0.0f, lockOct = 0.0f;
};
} // namespace kolv
