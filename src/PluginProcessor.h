#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "core/Rack.h"
#include "core/Learner.h"
#include "HostRack.h"
#include "SampleLib.h"
#include "core/Kits.h"
#include "Nav.h"
#include <vector>
#include <array>
#include <atomic>

// DEMO: byggs med -DKOLV_DEMO=ON. Samma kod, men bara några rattar öppna.
#ifndef KOLV_DEMO
 #define KOLV_DEMO 0
#endif

// Det GUI:t läser. Skrivs av audio-tråden, läses av GUI-timern. Bara atomics, inga lås.
struct KolvLiveView
{
    std::array<std::atomic<uint32_t>, kolv::kLanes> mask {}, condMask {}, rollMask {}, lockMask {}, accMask {};
        std::atomic<int> fill { 0 };   // 1 = fill, 2 = före dropp   // vilka steg som är på (32 bitar)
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
    std::atomic<int> styleSeed { -1 };   // seed + stil-parameter som live.style räknades fram med
    std::atomic<int> nextStyle { -1 };
    std::atomic<long> arcStart { 0 };
    std::atomic<int> arc { 0 };
    std::atomic<int> density { 0 };
    std::atomic<int> budget { 0 };
    std::atomic<float> cpu { 0.0f };
    std::atomic<int> numPins { 0 };
    std::atomic<double> bpm { 126.0 };

    std::array<std::atomic<int>, kolv::kMaxSections> secPhase {};
    std::array<std::atomic<int>, kolv::kMaxSections> secStart {};
    std::atomic<int> numSections { 0 };
    std::array<std::atomic<float>, kolv::kBanor> banaLevel {};
    std::array<std::atomic<long>, kolv::kBanor> banaStep {};
    std::array<std::atomic<int>, kolv::kBanor> banaRot {};
    std::atomic<int> arcBars { 1 };
};

class KolvProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    KolvProcessor();
    ~KolvProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    static constexpr bool isDemo = KOLV_DEMO != 0;
    static constexpr int kDemoSongs = 5;
    const juce::String getName() const override { return isDemo ? "KOLV DEMO" : "KOLV"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return std::numeric_limits<double>::infinity(); } // aldrig sövas av DAW:en (Bitwig)

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    bool isStandalone() const noexcept { return wrapperType == wrapperType_Standalone; }

    // ---- message-tråden ----
    juce::String learnFromFiles (const juce::Array<juce::File>& files); // LÄR: returnerar rapport
    juce::String learnedName() const;
    void requestGilla() noexcept { gillaRequest = true; }
    void requestAngra() noexcept { angraRequest = true; }
    juce::String exportMidi (const juce::File& file, int bars);       // tom sträng = OK

    // ---- LJUD: BETONGS kit och bibliotek ----
    // Källa per spår: "" = från kitet, "synt" = KOLVs syntmotor, annars namnet på ett ljud i biblioteket
    void setLaneSource (int lane, const juce::String& src);
    // EGEN: dina 16 steg per spår (bit 0–15 på, bit 16–31 accent). Message-tråden skriver, ljudtråden läser.
    void setUserSteps (int lane, uint32_t m);
    uint32_t getUserSteps (int lane) const { return userSteps[(size_t) juce::jlimit (0, kolv::kLanes - 1, lane)].load(); }
    std::array<std::atomic<uint32_t>, kolv::kLanes> userSteps {};
    juce::String laneSource (int lane) const { return lane >= 0 && lane < kolv::kLanes ? source[(size_t) lane] : juce::String(); }
    juce::String laneSoundName (int lane) const;   // det som spelas nu, för knappen
    void shuffleLaneSound (int lane);              // nytt ljud av samma sort
    bool similarLaneSound (int lane);              // LIKNANDE: närmaste ljud i klang (inbyggt + ditt bibliotek)
    int currentKit() const noexcept { return kitNow; }
    juce::String currentKitName() const;
    void refreshSounds();                          // läs om kit + källor (message-tråden)

    // ---- IDÉER ----
    struct Idea
    {
        int seed = 126, stil = 0, kit = 0, rot = 7;
        float svang = 0.15f;
        std::array<juce::String, kolv::kLanes> src;
        std::vector<std::pair<juce::String, float>> extra; // banor, STÖK och eko-sändningar
    };
    void randomizeBana (int k);    // tärningen på en bana
    juce::String randomizeBanor(); // nya banor: 3–5 igång, resten av
    juce::String newIdea();        // ny seed, stil AUTO, nytt kit och grundton, nya banor
    juce::String gnista();         // en oväntad förändring live (ljud, bana, eko, kit, kaos ...)
    juce::String similarIdea();    // ny seed, samma stil och kit
    juce::String stepIdea (int dir);

    // PROVA: A = det som spelar, B = en variant. Växla, morfa, behåll eller gå tillbaka.
    juce::String startTrial();
    juce::String flipTrial();
    juce::String keepTrial();
    juce::String revertTrial();
    void setMorph (float x);                 // 0 = A, 1 = B
    bool trialActive() const noexcept { return trial; }
    float morphPos() const noexcept { return morph; }
    int ideaPosition() const noexcept { return ideaPos; }
    int ideaCount() const noexcept { return (int) ideas.size(); }

    juce::AudioProcessorValueTreeState apvts;
    KolvLiveView live;
    HostRack rack;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr int kChunk = 512;

    kolv::Sequencer seq;
    kolv::Rack engines;
    kolv::Event events[kolv::kMaxEvents];
    std::array<float, kChunk> tmpL {}, tmpR {};
    std::array<std::array<float, kChunk>, kolv::kLanes> extL {}, extR {};

    double sr = 44100.0;
    double lastBpm = -1.0;
    double internalPpq = 0.0;
    bool wasPlaying = false;
    kolv::Settings lastSettings;
    bool settingsInit = false;
    int heldRoot = -1;         // tangent från MIDI-in (latchad), -1 = använd ROT-ratten
    int lastRootParam = -1;
    juce::AudioProcessLoadMeasurer load;

    // LÄR: dubbelbuffrad lärd stil
    kolv::LearnedStyle learned[2];
    std::atomic<int> learnedIdx { -1 };
    std::atomic<uint32_t> learnedVersion { 0 };

    // GILLA: fästen (ändras bara av audio-tråden på begäran; exporten kopierar under lås)
    std::array<kolv::Pin, kolv::kMaxPins> pins {};
    std::array<int, kolv::kMaxPins> pinOrder {}; // i vilken ordning de lades till (för ÅNGRA)
    int numPins = 0, pinCounter = 0;
    std::atomic<uint32_t> pinsVersion { 0 };
    std::atomic<bool> gillaRequest { false }, angraRequest { false };
    juce::SpinLock pinsLock;
    std::shared_ptr<int> alive = std::make_shared<int> (0); // för callAsync efter att pluginet stängts

    struct PendingOff { int samplesLeft; int channel; int note; };
    std::array<PendingOff, 256> pending {};
    int numPending = 0;

    // parametrar (cachade pekare)
    std::atomic<float>* pSeed {}; std::atomic<float>* pStil {}; std::atomic<float>* pSvaj {}; std::atomic<float>* pKaos {}; std::atomic<float>* pFras {};
    std::atomic<float>* pLangd {}; std::atomic<float>* pEnergiAuto {}; std::atomic<float>* pEnergi {};
    void readGroove (kolv::Sequencer::Groove& g);
    std::array<std::atomic<float>*, kolv::kLanes> pDrag {}; std::atomic<float> *pLuft = nullptr, *pOtakt = nullptr, *pTroghet = nullptr, *pGrBana = nullptr;
public:
    struct Gung { const char* name; const char* info; float drag[kolv::kLanes]; float luft, otakt, troghet, bana; };
    static const std::vector<Gung>& gungMallar();
    void applyGung (int index);
private:
    std::atomic<float>* pSvang {}; std::atomic<float>* pPump {}; std::atomic<float>* pRot {};
    std::atomic<float>* pVolym {}; std::atomic<float>* pTempo {}; std::atomic<float>* pSpela {};
    std::atomic<float>* pKit {};
    std::atomic<float>* pEgetBib {};
    int bibKeyNow = -1;
    int wantedBibKey() const;
    juce::Random similarRng;
    std::atomic<float>* pMidiUt {}; std::atomic<float>* pKanaler {};
    std::atomic<float>* pEvighet {}; std::atomic<float>* pTajt {}; std::atomic<float>* pStilVandring {}; std::atomic<float>* pTonVandring {};
    std::atomic<float>* pByggsatt {}; std::atomic<float>* pVariation {};
    std::array<std::atomic<float>*, kolv::kLanes> pLevel {}, pLock {}, pEko {}, pTon {}, pLen {}, pTat {}, pEgen {};
    std::atomic<float>* pBaraMidi {};
    std::atomic<float>* pMuller {}; std::atomic<float>* pTryck {}; std::atomic<float>* pMorker {};
    std::atomic<float>* pKross {}; std::atomic<float>* pSkev {}; std::atomic<float>* pEkoTid {};
    std::atomic<float>* pEkoFb {}; std::atomic<float>* pEkoTon {}; std::atomic<float>* pEkoNiv {};
    std::array<std::array<std::atomic<float>*, 8>, kolv::kBanor> pBana {};

    // Slump: vanligtvis systemets, men demon bygger sina låtar med en fast seed
    juce::Random* rngOverride = nullptr;
    juce::Random& rng() { return rngOverride != nullptr ? *rngOverride : juce::Random::getSystemRandom(); }
   #if KOLV_DEMO
    std::vector<std::pair<juce::String, float>> demoLocked; // låsta parametrar och deras värden i demo-låten
    void setupDemo();
    void captureDemoLocks();
    void enforceDemo();
   #endif

    kolv::Banor banor;
    std::array<kolv::Event, kolv::kLanes> lastEv {};
    std::array<kolv::Event, 128> stutter {};
    int numStutter = 0;
    int applyBanor (int count, int n, double bpm);
    int applyFeel (int count, const kolv::Transport& tp, bool playing);
    std::atomic<float>* pBetoning {};
    std::atomic<float>* pNav {};
    mh::Nav nav;
    std::atomic<bool> navReady { false };
    bool navTried = false;
public:
    std::atomic<int> navStatus { 0 };   // NAV: 0 av, 1 väntar på BETONG, 2 hör BETONG
private:
    std::array<long, kolv::kLanes> lastHitStep { -999, -999, -999, -999, -999, -999 };

    // ljud
    std::array<juce::String, kolv::kLanes> source;
    int kitNow = -1, kitStyleSeen = -2;
    juce::String applied[kolv::kLanes];
    std::atomic<bool> clearPinsRequest { false };
    std::vector<Idea> ideas;
    int ideaPos = -1;
    void timerCallback() override;
    int wantedKit();
    Idea captureIdea() const;
    Idea trialA, trialB;
    bool trial = false;
    float morph = 1.0f;
    void applyIdea (const Idea& idea);
    juce::String describeIdea() const;
    void pushIdea (const Idea& idea);
    void setParam (const char* id, float plainValue);

    kolv::Settings buildSettings();
    void readSettings();
    void handlePinRequests();
    void emitMidi (juce::MidiBuffer& out, const kolv::Event& e, int sampleOffset);
    void flushPending (juce::MidiBuffer& out, int numSamples, bool allNow);
    void publishLiveView (long globalStep);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvProcessor)
};
