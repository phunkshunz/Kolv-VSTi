#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "Sequencer.h"
#include "Presets.h"
#include <deque>

// KOLV: techno-maskin från MASKINHALLEN.
// Steg 1: motorn. Steg 2: sekvensern och euklidiska banor.
// Steg 3 (STÖK): egen takt och riktning per rad, chans, ratchet, glapp, åtta banor med egen takt,
// VECK, SKEV, FM, KROSS, EKO och SLAG.
class KolvProcessor : public juce::AudioProcessor
{
public:
    KolvProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "KOLV"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    // 100 presets, syns också i Bitwigs preset-lista
    int getNumPrograms() override { return (int) kolv::factoryPresets().size(); }
    int getCurrentProgram() override { return juce::jmax (0, currentPreset.load()); }
    void setCurrentProgram (int index) override { loadPreset (index); }
    const juce::String getProgramName (int index) override
    {
        const auto& list = kolv::factoryPresets();
        return juce::isPositiveAndBelow (index, (int) list.size()) ? list[(size_t) index].group + " - " + list[(size_t) index].name : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Mönstret. GUI:t ändrar via editPattern; ljudtråden kopierar en gång per block.
    kolv::SeqPattern getPattern() const { const juce::SpinLock::ScopedLockType sl (patternLock); return pattern; }
    template <typename Fn> void editPattern (Fn&& fn)
    {
        { const juce::SpinLock::ScopedLockType sl (patternLock); fn (pattern); }
        patternVersion.fetch_add (1);
    }
    std::atomic<int> patternVersion { 0 };

    kolv::Sequencer sequencer;
    bool isRunning() const { return running.load(); }

    // Följer Bitwigs play/stopp. I den fristående appen går den på egen klocka.
    bool followsHost() const { return wrapperType != wrapperType_Standalone; }
    bool isArmed() const { return pLoop->load() > 0.5f; }

    void loadPreset (int index);
    std::atomic<int> currentPreset { -1 };

    // TÄRNINGAR: slumpar inom presetgruppernas recept, så det alltid blir techno.
    enum Dice { DiceAll, DiceVoice, DiceFilter, DiceKolv, DiceMachine, DiceFold, DiceCrush, DiceEcho, DiceSlag,
                DicePattern, DiceRow, DiceLane };
    void dice (int what, int index = 0);
    bool undo();
    bool canUndo() const { return ! undoStack.empty(); }
    std::atomic<int> diceCount { 0 };   // ökar vid varje slag, så att GUI:t vet att något hänt

    static juce::String laneId (int lane, const char* name) { return "e" + juce::String (lane + 1) + "_" + name; }

    // för GUI:t
    std::atomic<float> valveReduction { 0.0f }; // hur hårt SÄKERHETSVENTILEN tar i just nu
    std::atomic<float> level { 0.0f };

    static constexpr int kScope = 2048;
    std::array<float, kScope> scope {};
    std::atomic<int> scopePos { 0 };

private:
    kolv::EngineParams readParams (double bpm) const;
    void applyEvent (const kolv::SeqEvent& e);

    kolv::Engine engine;
    kolv::SafetyValve valve;
    mutable juce::SpinLock patternLock;
    kolv::SeqPattern pattern = kolv::SeqPattern::acidDefault(), audioPattern = pattern;
    std::array<kolv::SeqEvent, kolv::Sequencer::kMaxEvents> events {};
    std::atomic<bool> running { false };
    std::array<int, 16> heldKeys {};
    int numHeldKeys = 0;
    int transpose = 0;
    double sr = 44100.0;
    bool wasLooping = false;
    float pumpEnv = 0.0f;
    double lastBeat = -1.0;
    std::deque<juce::MemoryBlock> undoStack;
    juce::Random diceRng;
    void pushUndo();
    void applyParams (const std::vector<std::pair<juce::String, float>>& params, const juce::StringArray& only);

    std::atomic<float>* pMorph = nullptr; std::atomic<float>* pOct = nullptr;
    std::atomic<float>* pOsc2 = nullptr; std::atomic<float>* pOsc2Semi = nullptr; std::atomic<float>* pOsc2Fine = nullptr;
    std::atomic<float>* pSub = nullptr; std::atomic<float>* pFilter = nullptr;
    std::atomic<float>* pCut = nullptr; std::atomic<float>* pReso = nullptr; std::atomic<float>* pEnv = nullptr;
    std::atomic<float>* pFDec = nullptr; std::atomic<float>* pAcc = nullptr; std::atomic<float>* pKey = nullptr;
    std::atomic<float>* pFDrv = nullptr; std::atomic<float>* pADec = nullptr; std::atomic<float>* pRel = nullptr;
    std::atomic<float>* pGlide = nullptr; std::atomic<float>* pOlja = nullptr; std::atomic<float>* pRost = nullptr;
    std::atomic<float>* pVol = nullptr; std::atomic<float>* pLoop = nullptr; std::atomic<float>* pBpm = nullptr;
    std::atomic<float>* pRoot = nullptr; std::atomic<float>* pGate = nullptr; std::atomic<float>* pSwing = nullptr;
    std::atomic<float>* pGlapp = nullptr;
    std::atomic<float>* pVeck = nullptr; std::atomic<float>* pSkev = nullptr; std::atomic<float>* pFm = nullptr;
    std::atomic<float>* pBits = nullptr; std::atomic<float>* pDecim = nullptr;
    std::atomic<float>* pEkoTid = nullptr; std::atomic<float>* pEkoFb = nullptr; std::atomic<float>* pEkoTon = nullptr;
    std::atomic<float>* pEkoWob = nullptr; std::atomic<float>* pEkoSend = nullptr; std::atomic<float>* pEkoLvl = nullptr;
    std::atomic<float>* pSlag = nullptr; std::atomic<float>* pSlagRel = nullptr;
    struct LaneParams { std::atomic<float>* target; std::atomic<float>* steps; std::atomic<float>* hits;
                        std::atomic<float>* rot; std::atomic<float>* depth; std::atomic<float>* decay; std::atomic<float>* rate; };
    std::array<LaneParams, kolv::kEuclid> lanePs {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvProcessor)
};
