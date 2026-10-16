#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine.h"
#include "TestLoop.h"

// KOLV: techno-maskin från MASKINHALLEN. Steg 1: motorn (ljudet).
// Sekvenser, idémotor, live-funktioner och den riktiga layouten byggs i nästa steg.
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
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // för GUI:t
    std::atomic<float> valveReduction { 0.0f }; // hur hårt SÄKERHETSVENTILEN tar i just nu
    std::atomic<float> level { 0.0f };

    static constexpr int kScope = 2048;
    std::array<float, kScope> scope {};
    std::atomic<int> scopePos { 0 };

private:
    kolv::EngineParams readParams() const;

    kolv::Engine engine;
    kolv::TestLoop loop;
    double sr = 44100.0;
    double internalBpm = 128.0;
    bool wasLooping = false;
    std::vector<float> mono;

    std::atomic<float>* pMorph = nullptr; std::atomic<float>* pOct = nullptr;
    std::atomic<float>* pOsc2 = nullptr; std::atomic<float>* pOsc2Semi = nullptr; std::atomic<float>* pOsc2Fine = nullptr;
    std::atomic<float>* pSub = nullptr; std::atomic<float>* pFilter = nullptr;
    std::atomic<float>* pCut = nullptr; std::atomic<float>* pReso = nullptr; std::atomic<float>* pEnv = nullptr;
    std::atomic<float>* pFDec = nullptr; std::atomic<float>* pAcc = nullptr; std::atomic<float>* pKey = nullptr;
    std::atomic<float>* pFDrv = nullptr; std::atomic<float>* pADec = nullptr; std::atomic<float>* pRel = nullptr;
    std::atomic<float>* pGlide = nullptr; std::atomic<float>* pOlja = nullptr; std::atomic<float>* pRost = nullptr;
    std::atomic<float>* pVol = nullptr; std::atomic<float>* pLoop = nullptr; std::atomic<float>* pBpm = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvProcessor)
};
