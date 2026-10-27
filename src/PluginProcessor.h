#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "core/Rack.h"
#include <array>
#include <atomic>

// Det GUI:t läser. Skrivs av audio-tråden, läses av GUI-timern. Bara atomics, inga lås.
struct KolvLiveView
{
    std::array<std::atomic<uint32_t>, kolv::kLanes> mask {};   // vilka steg som är på (32 bitar)
    std::array<std::atomic<int>, kolv::kLanes> length {};
    std::array<std::atomic<bool>, kolv::kLanes> active {};
    std::array<std::atomic<float>, kolv::kLanes> flash {};     // blinkar när spåret slår
    std::atomic<long> globalStep { 0 };
    std::atomic<long> bar { 0 };
    std::atomic<int> phase { 0 };
    std::atomic<float> energy { 0.0f };
    std::atomic<bool> playing { false };
    std::atomic<int> root { 43 };
    std::atomic<int> style { 0 };
    std::atomic<int> nextStyle { -1 };
    std::atomic<long> arcStart { 0 };
    std::atomic<int> arc { 0 };
    std::atomic<int> density { 0 };
    std::atomic<int> budget { 0 };

    std::array<std::atomic<int>, kolv::kMaxSections> secPhase {};
    std::array<std::atomic<int>, kolv::kMaxSections> secStart {};
    std::atomic<int> numSections { 0 };
    std::atomic<int> arcBars { 1 };
};

class KolvProcessor : public juce::AudioProcessor
{
public:
    KolvProcessor();
    ~KolvProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "KOLV"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    bool isStandalone() const noexcept { return wrapperType == wrapperType_Standalone; }

    juce::AudioProcessorValueTreeState apvts;
    KolvLiveView live;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr int kChunk = 512;

    kolv::Sequencer seq;
    kolv::Rack rack;
    kolv::Event events[kolv::kMaxEvents];
    std::array<float, kChunk> tmpL {}, tmpR {};

    double sr = 44100.0;
    double lastBpm = -1.0;
    double internalPpq = 0.0;
    bool wasPlaying = false;
    kolv::Settings lastSettings;
    bool settingsInit = false;
    int heldRoot = -1;         // tangent från MIDI-in (latchad), -1 = använd ROT-ratten
    int lastRootParam = -1;

    struct PendingOff { int samplesLeft; int channel; int note; };
    std::array<PendingOff, 256> pending {};
    int numPending = 0;

    // parametrar (cachade pekare)
    std::atomic<float>* pSeed {}; std::atomic<float>* pStil {}; std::atomic<float>* pKaos {}; std::atomic<float>* pFras {};
    std::atomic<float>* pLangd {}; std::atomic<float>* pEnergiAuto {}; std::atomic<float>* pEnergi {};
    std::atomic<float>* pSvang {}; std::atomic<float>* pPump {}; std::atomic<float>* pRot {};
    std::atomic<float>* pVolym {}; std::atomic<float>* pTempo {}; std::atomic<float>* pSpela {};
    std::atomic<float>* pMidiUt {}; std::atomic<float>* pKanaler {};
    std::atomic<float>* pEvighet {}; std::atomic<float>* pStilVandring {}; std::atomic<float>* pTonVandring {};
    std::array<std::atomic<float>*, kolv::kLanes> pLevel {}, pLock {};

    void readSettings();
    void emitMidi (juce::MidiBuffer& out, const kolv::Event& e, int sampleOffset);
    void flushPending (juce::MidiBuffer& out, int numSamples, bool allNow);
    void publishLiveView (long globalStep);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvProcessor)
};
