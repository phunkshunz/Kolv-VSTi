#include "PluginProcessor.h"
#include "Licens.h"
#include "PluginEditor.h"
#include "UserLib.h"
#include "KickVerk.h"

using namespace kolv;

namespace
{
const juce::StringArray kFras { "4", "8", "16", "32" };
const int kFrasVal[] = { 4, 8, 16, 32 };
const juce::StringArray kLangd { "64", "128", "192", "256", "512" };
const int kLangdVal[] = { 64, 128, 192, 256, 512 };
const juce::StringArray kRot { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

juce::String laneId (const char* prefix, int lane) { return juce::String (prefix) + juce::String (lane); }

// GM-läge: trummor på 10, bas 1, stab 2. Spårläge: ett spår per kanal (KICK 1 ... STAB 6).
int midiChannelFor (int lane, bool perLane) { return perLane ? lane + 1 : (lane == Bass ? 1 : (lane == Stab ? 2 : 10)); }

// ---- serialisering av fästen ----
juce::String encodeGenome (const LaneGenome& g)
{
    juce::String s (g.length);
    for (int i = 0; i < g.length; ++i)
    {
        const auto& x = g.steps[i];
        if (! x.on) continue;
        s << ";" << i << "," << (int) x.vel << "," << (x.accent ? 1 : 0) << "," << juce::roundToInt (x.prob * 100.0f)
          << "," << juce::roundToInt (x.micro * 1000.0f) << "," << (int) x.note;
    }
    return s;
}

LaneGenome decodeGenome (const juce::String& s)
{
    LaneGenome g;
    auto parts = juce::StringArray::fromTokens (s, ";", "");
    if (parts.isEmpty()) return g;
    g.length = juce::jlimit (3, kMaxSteps, parts[0].getIntValue());
    for (int k = 1; k < parts.size(); ++k)
    {
        auto f = juce::StringArray::fromTokens (parts[k], ",", "");
        if (f.size() != 6) continue;
        const int i = f[0].getIntValue();
        if (i < 0 || i >= g.length) continue;
        auto& x = g.steps[i];
        x.on = true;
        x.vel = (uint8_t) juce::jlimit (1, 127, f[1].getIntValue());
        x.accent = f[2].getIntValue() != 0;
        x.prob = juce::jlimit (0.0f, 1.0f, (float) f[3].getIntValue() / 100.0f);
        x.micro = juce::jlimit (0.0f, 0.45f, (float) f[4].getIntValue() / 1000.0f);
        x.note = (int8_t) juce::jlimit (-24, 24, f[5].getIntValue());
    }
    return g;
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout KolvProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100)) + "%"; });

    l.add (std::make_unique<AudioParameterInt> (ParameterID { "seed", 1 }, "SEED", 1, 9999, 126));
    StringArray stilar { "AUTO (SEED)" };
    for (int i = 0; i < kNumStyles; ++i) stilar.add (String::fromUTF8 (kStyles[i].name));
    stilar.add (String::fromUTF8 ("LÄRD (MIDI)"));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stil", 1 }, "STIL", stilar, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kaos", 1 }, "KAOS", NormalisableRange<float> (0.0f, 1.0f), 0.35f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "svaj", 1 }, "SVAJ", NormalisableRange<float> (0.0f, 1.0f), 0.3f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fras", 1 }, "FRAS", kFras, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "langd", 1 }, String::fromUTF8 ("LÄNGD"), kLangd, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "energiAuto", 1 }, "ENERGI AUTO", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "energi", 1 }, "ENERGI", NormalisableRange<float> (0.0f, 1.0f), 0.6f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "svang", 1 }, String::fromUTF8 ("SVÄNG"), NormalisableRange<float> (0.0f, 1.0f), 0.15f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pump", 1 }, "PUMP", NormalisableRange<float> (0.0f, 1.0f), 0.55f, pct));
    // GROOVE (GLAPP + TOMRUM). Allt noll = som KOLV 1.4.
    {
        const char* ln[kolv::kLanes] = { "KICK", "HAT", "CLICK", "PERC", "BAS", "STAB" };
        auto ms = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " ms"; });
        for (int i = 0; i < kolv::kLanes; ++i)
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { "drag" + String (i), 1 }, "DRAG " + String (ln[i]), NormalisableRange<float> (-15.0f, 40.0f, 0.1f), 0.0f, ms));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "luft", 1 }, "LUFT", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "otakt", 1 }, "OTAKT", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "troghet", 1 }, String::fromUTF8 ("TRÖGHET"), NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { "bana", 1 }, "BANA", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rot", 1 }, "ROT", kRot, 7));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volym", 1 }, "VOLYM", NormalisableRange<float> (0.0f, 1.0f), 0.75f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tempo", 1 }, "TEMPO", NormalisableRange<float> (80.0f, 160.0f, 0.1f), 126.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " BPM"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "spela", 1 }, "SPELA", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "midiUt", 1 }, "MIDI UT", true));
    // Egna utgångar per spår. AV = allt i huvudutgången, även när DAW:en (t.ex. Bitwig) slår på alla utgångar själv
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "multiUt", 1 }, "MULTI UT", false));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "kanaler", 1 }, "MIDI-KANALER",
                                                   StringArray { String::fromUTF8 ("GM (trummor 10)"), String::fromUTF8 ("ETT PER SPÅR") }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "evighet", 1 }, "EVIGHET", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "tajt", 1 }, "TAJT", true));
    // BARA MIDI: KOLV blir en ren sekvenser, ljudet tystas och noterna går ut som MIDI
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "baraMidi", 1 }, "BARA MIDI", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "stilVandring", 1 }, "STILVANDRING", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "tonVandring", 1 }, "TONVANDRING", true));
    // BYGGSÄTT och VARIATION: hur låtbågen byggs, och hur olika varje båge blir
    {
        StringArray plans;
        for (int i = 0; i < kolv::kNumPlans; ++i) plans.add (String::fromUTF8 ("BYGGSÄTT: ") + String::fromUTF8 (kolv::planName (i)));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "byggsatt", 1 }, String::fromUTF8 ("BYGGSÄTT"), plans, 0));
    }
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "variation", 1 }, "VARIATION", NormalisableRange<float> (0.0f, 1.0f), 0.5f, pct));
    {
        StringArray kits { String::fromUTF8 ("AUTO (följer stilen)") };
        for (int i = 0; i < kNumKits; ++i) kits.add (String::fromUTF8 (kKits[i].name));
        l.add (std::make_unique<AudioParameterChoice> (ParameterID { "kit", 1 }, "KIT", kits, 0));
    }
    // BETONING: vilka sextondelar som trycks fram på hat, click och perc. Udda indelningar ger polyrytmik.
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "betoning", 1 }, "BETONING",
        StringArray { "BETONING: AV", "BETONING: 1/4", "BETONING: OFFBEAT", "BETONING: VAR 3:E", "BETONING: VAR 5:E", "BETONING: 3+3+2", "BETONING: SISTA 16-DEL" }, 0));
    // DITT BIBLIOTEK: tomma spår tar ljud ur användarens egen mapp (om den har ljud för spåret)
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "egetBib", 1 }, "MITT BIBLIOTEK", false));
    // NAV: lyssna på BETONG (swing, släp och var kicken slår)
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "nav", 1 }, "NAV",
        StringArray { "NAV: AV", String::fromUTF8 ("NAV: PÅ"), String::fromUTF8 ("NAV: PÅ + TYST KICK") }, 0));

    // STÖK
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kross", 1 }, "KROSS", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "skev", 1 }, "SKEV", NormalisableRange<float> (0.0f, 1.0f), 0.0f, pct));
    // MÖRKERSTEGET: hård, mörk, fläskig master. Standard: lite tryck och mörker, så KOLV låter som techno från start.
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "muller", 1 }, "MULLER", NormalisableRange<float> (0.0f, 1.0f), 0.3f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tryck", 1 }, "TRYCK", NormalisableRange<float> (0.0f, 1.0f), 0.45f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "morker", 1 }, juce::String::fromUTF8 ("MÖRKER"), NormalisableRange<float> (0.0f, 1.0f), 0.35f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "ekoTid", 1 }, "EKO TID",
                                                   StringArray { "1/16", "1/8", "1/8T", "1/8.", "1/4", "1/4.", "5/16" }, 3));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "ekoFb", 1 }, String::fromUTF8 ("EKO ÅTERKOPPLING"), NormalisableRange<float> (0.0f, 1.0f), 0.55f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "ekoTon", 1 }, "EKO TON", NormalisableRange<float> (0.0f, 1.0f), 0.45f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "ekoNiv", 1 }, String::fromUTF8 ("EKO NIVÅ"), NormalisableRange<float> (0.0f, 1.0f), 0.7f, pct));

    // BANOR: åtta euklidiska banor. Standard: fyra igång så att det lever direkt.
    {
        StringArray targets, lanes, rates;
        for (int t = 0; t < kNumBanaTargets; ++t) targets.add (String::fromUTF8 (banaTargetName (t)));
        for (int i = 0; i < kLanes; ++i) lanes.add (String::fromUTF8 (laneName (i)));
        lanes.add ("ALLA");
        for (int r = 0; r < kNumBanaRates; ++r) rates.add (banaRateName (r));
        //                     mål      spår   steg slag rot takt djup  decay
        const float def[kBanor][8] = { { BEko,     Stab, 8, 3, 2, 1, 0.8f, 0.35f },
                                       { BFilter,  Hat, 16, 5, 0, 1, 0.6f, 0.25f },
                                       { BOff,     Perc, 13, 2, 0, 1, 0.5f, 0.2f },   // var Stutter: gav triolkänsla
                                       { BM1,      Bass, 7, 3, 0, 2, 0.4f, 0.5f },
                                       { BOff,     Click, 16, 4, 0, 1, 0.7f, 0.3f },
                                       { BOff,     Stab, 12, 5, 0, 4, 0.7f, 0.3f },
                                       { BOff,     Perc, 9, 4, 1, 1, 0.7f, 0.3f },
                                       { BOff,     kBanaAllLanes, 16, 3, 0, 7, 0.7f, 0.3f } };
        for (int k = 0; k < kBanor; ++k)
        {
            const String id = "b" + String (k + 1), nm = String::fromUTF8 ("BANA ") + String (k + 1);
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "mal", 1 }, nm + String::fromUTF8 (" MÅL"), targets, (int) def[k][0]));
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "spar", 1 }, nm + String::fromUTF8 (" SPÅR"), lanes, (int) def[k][1]));
            l.add (std::make_unique<AudioParameterInt> (ParameterID { id + "steg", 1 }, nm + " STEG", 1, 32, (int) def[k][2]));
            l.add (std::make_unique<AudioParameterInt> (ParameterID { id + "slag", 1 }, nm + " SLAG", 0, 32, (int) def[k][3]));
            l.add (std::make_unique<AudioParameterInt> (ParameterID { id + "rot", 1 }, nm + " ROTERA", 0, 31, (int) def[k][4]));
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { id + "takt", 1 }, nm + " TAKT", rates, (int) def[k][5]));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "djup", 1 }, nm + " DJUP", NormalisableRange<float> (-1.0f, 1.0f), def[k][6], pct));
            l.add (std::make_unique<AudioParameterFloat> (ParameterID { id + "decay", 1 }, nm + " DECAY", NormalisableRange<float> (0.0f, 1.0f), def[k][7], pct));
        }
    }

    for (int i = 0; i < kLanes; ++i)
    {
        const String nm = String::fromUTF8 (laneName (i));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { laneId ("eko", i), 1 }, nm + " EKO", NormalisableRange<float> (0.0f, 1.0f),
                                                      i == Stab ? 0.15f : (i == Perc || i == Click ? 0.08f : 0.0f), pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { laneId ("lvl", i), 1 }, nm + " NIV", NormalisableRange<float> (0.0f, 1.5f), 1.0f, pct));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { laneId ("ton", i), 1 }, nm + " TON", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
                                                      AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " st"; })));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { laneId ("las", i), 1 }, nm + String::fromUTF8 (" LÅS"), false));
        // EGEN: spåret spelar dina egna 16 steg (knappa in i rutnätet)
        l.add (std::make_unique<AudioParameterBool> (ParameterID { laneId ("egen", i), 1 }, nm + " EGEN", false));
        // TÄTHET: 50 % = som dirigenten vill. Under: färre slag (betonade slag sparas). Över: spökslag i luckorna.
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { laneId ("tat", i), 1 }, nm + String::fromUTF8 (" TÄTHET"), NormalisableRange<float> (0.0f, 1.0f), 0.5f, pct));
        {
            StringArray lens { "AUTO" };
            for (int n = 3; n <= 32; ++n) lens.add (String (n));
            l.add (std::make_unique<AudioParameterChoice> (ParameterID { laneId ("len", i), 1 }, nm + String::fromUTF8 (" LÄNGD"), lens, 0));
        }
    }
    return l;
}

KolvProcessor::KolvProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("KICK", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("HAT", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("CLICK", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("PERC", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("BAS", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("STAB", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "KOLV", createLayout())
{
   #if KOLV_TEST_UNLOCKED
    licens::upplast().store (true);   // bara testverktygen
   #else
    if (! KolvProcessor::isDemo) licens::kontrollera(); // fullversionen: finns en giltig nyckel?
   #endif
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pSeed = get ("seed"); pStil = get ("stil"); pKaos = get ("kaos"); pSvaj = get ("svaj"); pFras = get ("fras"); pLangd = get ("langd");
    pEnergiAuto = get ("energiAuto"); pEnergi = get ("energi"); pSvang = get ("svang"); pPump = get ("pump");
    pRot = get ("rot"); pVolym = get ("volym"); pTempo = get ("tempo"); pSpela = get ("spela"); pMidiUt = get ("midiUt");
    pKanaler = get ("kanaler"); pEvighet = get ("evighet"); pTajt = get ("tajt"); pBaraMidi = get ("baraMidi"); pStilVandring = get ("stilVandring"); pTonVandring = get ("tonVandring"); pByggsatt = get ("byggsatt"); pVariation = get ("variation");
    for (int i = 0; i < kLanes; ++i)
    {
        pLevel[(size_t) i] = apvts.getRawParameterValue (laneId ("lvl", i));
        pTon[(size_t) i] = apvts.getRawParameterValue (laneId ("ton", i));
        pTat[(size_t) i] = apvts.getRawParameterValue (laneId ("tat", i));
        pLen[(size_t) i] = apvts.getRawParameterValue (laneId ("len", i));
        pLock[(size_t) i] = apvts.getRawParameterValue (laneId ("las", i));
        pEgen[(size_t) i] = apvts.getRawParameterValue (laneId ("egen", i));
        pEko[(size_t) i] = apvts.getRawParameterValue (laneId ("eko", i));
    }
    pMuller = get ("muller"); pTryck = get ("tryck"); pMorker = get ("morker");
    pKross = get ("kross"); pSkev = get ("skev"); pEkoTid = get ("ekoTid"); pEkoFb = get ("ekoFb"); pEkoTon = get ("ekoTon"); pEkoNiv = get ("ekoNiv");
    for (int k = 0; k < kBanor; ++k)
    {
        const juce::String id = "b" + juce::String (k + 1);
        const char* suf[8] = { "mal", "spar", "steg", "slag", "rot", "takt", "djup", "decay" };
        for (int j = 0; j < 8; ++j) pBana[(size_t) k][(size_t) j] = apvts.getRawParameterValue (id + suf[j]);
    }
    pKit = get ("kit");
    pEgetBib = get ("egetBib");
    pBetoning = get ("betoning");
    pNav = get ("nav");
    for (auto& ls : learned) ls.bind();
    refreshSounds();
   #if KOLV_DEMO
    setupDemo();
   #endif
    startTimerHz (10);
}

KolvProcessor::~KolvProcessor() { stopTimer(); }

bool KolvProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    // EGNA UTGÅNGAR: varje spårbuss är stereo eller av
    for (int b = 1; b < layouts.outputBuses.size(); ++b)
    {
        const auto& set = layouts.outputBuses.getReference (b);
        if (! set.isDisabled() && set != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void KolvProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate > 0 ? sampleRate : 44100.0;
    engines.prepare (sr, kChunk);
    engines.banor = &banor;
    engines.fxCtx = &rack;
    engines.fxHook = [] (void* ctx, int lane, float* L, float* R, int n) { static_cast<HostRack*> (ctx)->processFx (lane, L, R, n); };
    banor.prepare (sr);
    numStutter = 0;
    for (auto& e : lastEv) e.lane = -1;
    rack.prepare (sr, kChunk);
    load.reset (sr, juce::jmax (1, samplesPerBlock));
    lastBpm = -1.0;
    numPending = 0;
    wasPlaying = false;
    seq.invalidate();
}

Settings KolvProcessor::buildSettings()
{
    Settings s;
    s.seed = (uint32_t) juce::jlimit (1, 9999, (int) pSeed->load());
    s.style = juce::jlimit (0, kNumStyles + 1, (int) pStil->load()) - 1; // 0 = AUTO, sista = LÄRD
    s.kaos = pKaos->load();
    s.svaj = pSvaj->load();
    s.phraseBars = kFrasVal[juce::jlimit (0, 3, (int) pFras->load())];
    s.songBars = kLangdVal[juce::jlimit (0, 4, (int) pLangd->load())];
    s.energyAuto = pEnergiAuto->load() > 0.5f;
    s.energyManual = pEnergi->load();
    s.eternity = pEvighet->load() > 0.5f;
    s.tight = pTajt->load() > 0.5f;
    s.styleWander = pStilVandring->load() > 0.5f;
    s.keyWander = pTonVandring->load() > 0.5f;
    s.plan = juce::jlimit (0, kolv::kNumPlans - 1, (int) pByggsatt->load());
    s.vari = pVariation->load();
    for (int i = 0; i < kLanes; ++i) s.locked[i] = pLock[(size_t) i]->load() > 0.5f;
    for (int i = 0; i < kLanes; ++i)
    {
        s.userOn[i] = pEgen[(size_t) i]->load() > 0.5f;
        s.userSteps[i] = userSteps[(size_t) i].load (std::memory_order_relaxed);
    }
    for (int i = 0; i < kLanes; ++i) { const int c = juce::roundToInt (pLen[(size_t) i]->load()); s.laneLen[i] = c > 0 ? c + 2 : 0; }

    const int li = learnedIdx.load();
    s.custom = li >= 0 ? &learned[li].style : nullptr;
    s.customVersion = learnedVersion.load();
    s.pins = pins.data();
    s.numPins = numPins;
    s.pinsVersion = pinsVersion.load();
    return s;
}

void KolvProcessor::readSettings()
{
    const Settings s = buildSettings();
    if (! settingsInit || ! s.sameStructure (lastSettings))
        seq.invalidate();
    lastSettings = s;
    settingsInit = true;
    seq.settings = s;
    seq.swing = pSvang->load();
    readGroove (seq.groove);

    const int rootParam = juce::jlimit (0, 11, (int) pRot->load());
    if (rootParam != lastRootParam) { heldRoot = -1; lastRootParam = rootParam; }
    seq.rootNote = heldRoot >= 0 ? heldRoot : 36 + rootParam; // G -> 43 (G1)

    for (int i = 0; i < kLanes; ++i)
    {
        engines.level[(size_t) i] = pLevel[(size_t) i]->load();
        engines.ekoSend[(size_t) i] = pEko[(size_t) i]->load();
    }
    engines.pump = pPump->load();
    // STÖK
    static const float ekoBeats[] = { 0.25f, 0.5f, 1.0f / 3.0f, 0.75f, 1.0f, 1.5f, 1.25f };
    engines.ekoBeats = ekoBeats[juce::jlimit (0, 6, (int) pEkoTid->load())];
    engines.ekoFb = pEkoFb->load() * 0.92f;
    engines.ekoTone = pEkoTon->load();
    engines.ekoLevel = pEkoNiv->load();
    engines.kross = pKross->load();
    engines.muller = pMuller->load(); engines.tryck = pTryck->load(); engines.morker = pMorker->load();
    engines.skev = pSkev->load();
    // BANOR
    for (int k = 0; k < kBanor; ++k)
    {
        auto& b = banor.set[k];
        const auto& p = pBana[(size_t) k];
        b.target = juce::jlimit (0, kNumBanaTargets - 1, (int) p[0]->load());
        b.lane   = juce::jlimit (0, kBanaAllLanes, (int) p[1]->load());
        b.steps  = juce::jlimit (1, 32, (int) p[2]->load());
        b.hits   = juce::jlimit (0, 32, (int) p[3]->load());
        b.rot    = juce::jlimit (0, 31, (int) p[4]->load());
        b.rate   = juce::jlimit (0, kNumBanaRates - 1, (int) p[5]->load());
        b.depth  = p[6]->load();
        b.decay  = p[7]->load();
    }
    engines.master = pVolym->load() * 1.2f;
}

// GILLA / ÅNGRA körs i audio-tråden så att fästet blir exakt det som spelas nu
void KolvProcessor::handlePinRequests()
{
    if (! gillaRequest.load() && ! angraRequest.load() && ! clearPinsRequest.load()) return;
    const juce::SpinLock::ScopedTryLockType tl (pinsLock);
    if (! tl.isLocked()) return; // exporten läser just nu; försök nästa block

    if (clearPinsRequest.exchange (false) && numPins > 0)
    {
        numPins = 0;
        ++pinsVersion;
    }

    if (gillaRequest.exchange (false) && numPins < kMaxPins)
    {
        const auto& now = seq.now();
        Pin p;
        p.bar = juce::jmax (0L, now.bar + 1);
        for (int l = 0; l < kLanes; ++l) p.lanes[l] = now.lanes[l];
        int at = numPins;
        for (int i = 0; i < numPins; ++i)
            if (pins[(size_t) i].bar >= p.bar) { at = i; break; }
        if (at < numPins && pins[(size_t) at].bar == p.bar)
        {
            pins[(size_t) at] = p;
            pinOrder[(size_t) at] = ++pinCounter;
        }
        else
        {
            for (int i = numPins; i > at; --i) { pins[(size_t) i] = pins[(size_t) i - 1]; pinOrder[(size_t) i] = pinOrder[(size_t) i - 1]; }
            pins[(size_t) at] = p;
            pinOrder[(size_t) at] = ++pinCounter;
            ++numPins;
        }
        ++pinsVersion;
    }
    if (angraRequest.exchange (false) && numPins > 0)
    {
        int last = 0;
        for (int i = 1; i < numPins; ++i) if (pinOrder[(size_t) i] > pinOrder[(size_t) last]) last = i;
        for (int i = last; i < numPins - 1; ++i) { pins[(size_t) i] = pins[(size_t) i + 1]; pinOrder[(size_t) i] = pinOrder[(size_t) i + 1]; }
        --numPins;
        ++pinsVersion;
    }
}

void KolvProcessor::emitMidi (juce::MidiBuffer& out, const Event& e, int offset)
{
    const int ch = midiChannelFor (e.lane, pKanaler->load() > 0.5f);
    const auto vel = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (e.vel * 127.0f));
    auto add = [&] (int note)
    {
        note = juce::jlimit (0, 127, note);
        out.addEvent (juce::MidiMessage::noteOn (ch, note, vel), offset);
        if (numPending < (int) pending.size())
            pending[(size_t) numPending++] = { offset + juce::jmax (1, e.gate), ch, note };
    };
    if (e.lane == Stab) { add (e.note); add (e.note + 3); add (e.note + 7); add (e.note + 10); }
    else add (e.note);
}

void KolvProcessor::flushPending (juce::MidiBuffer& out, int numSamples, bool allNow)
{
    int w = 0;
    for (int i = 0; i < numPending; ++i)
    {
        auto p = pending[(size_t) i];
        if (allNow || p.samplesLeft < numSamples)
            out.addEvent (juce::MidiMessage::noteOff (p.channel, p.note), allNow ? 0 : juce::jlimit (0, numSamples - 1, p.samplesLeft));
        else
        {
            p.samplesLeft -= numSamples;
            pending[(size_t) w++] = p;
        }
    }
    numPending = w;
}

void KolvProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Ingen giltig nyckel: tyst tills maskinen låses upp
    if (! KolvProcessor::isDemo && ! licens::upplast().load (std::memory_order_relaxed)) { buffer.clear(); midi.clear(); return; }
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    juce::AudioProcessLoadMeasurer::ScopedTimer timer (load, numSamples);
    buffer.clear();
    if (numSamples <= 0) return;

    // MIDI in: en tangent sätter grundtonen (latchad tills ROT-ratten vrids)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) heldRoot = 36 + (m.getNoteNumber() % 12);
    }
    midi.clear();

    handlePinRequests();
    readSettings();
    rack.setPlayHead (getPlayHead());

    // Transport: host styr. Fristående: egen klocka med SPELA + TEMPO.
    bool playing = false;
    double ppq = 0.0, bpm = pTempo->load();
    if (isStandalone())
    {
        playing = pSpela->load() > 0.5f;
        if (playing && ! wasPlaying) internalPpq = 0.0;
        ppq = internalPpq;
        if (playing) internalPpq += numSamples / sr * bpm / 60.0;
    }
    else if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto p = pos->getPpqPosition()) ppq = *p;
            else playing = false;
        }
    }
    bpm = juce::jlimit (20.0, 400.0, bpm);
    live.bpm.store (bpm, std::memory_order_relaxed);

    const bool baraMidi = ! isDemo && pBaraMidi->load() > 0.5f;
    const bool midiOut = ! isDemo && (pMidiUt->load() > 0.5f || baraMidi);
    if (! playing && wasPlaying)
        flushPending (midi, numSamples, true); // stopp: släpp alla toner (ljudsvansarna får ringa ut)
    wasPlaying = playing;

    if (std::abs (bpm - lastBpm) > 1.0e-3) { engines.setTempo (bpm); lastBpm = bpm; }

    // NAV: BETONGs swing, släp och kick
    {
        kolv::Sequencer::Nav nv;
        int status = 0;
        const int mode = juce::roundToInt (pNav->load());
        if (mode > 0)
        {
            status = 1;
            if (navReady.load() && nav.alive (juce::Time::currentTimeMillis()))
                if (auto* st = nav.state(); st != nullptr && st->playing != 0)
                {
                    status = 2;
                    nv.on = true;
                    nv.muteKick = mode == 2;
                    nv.swing = juce::jlimit (0.0f, 0.75f, st->swing);
                    nv.pocketMs = juce::jlimit (0.0f, 60.0f, st->pocketMs);
                    nv.kickMs = juce::jlimit (0.0f, 60.0f, st->laneOffsetMs[0]);
                    nv.kickMask = st->kickSteps & 0xFFFFu;
                }
        }
        seq.nav = nv;
        navStatus.store (status, std::memory_order_relaxed);
    }

    auto mainBuf = getBusBuffer (buffer, false, 0);
    auto* outL = mainBuf.getWritePointer (0);
    auto* outR = mainBuf.getNumChannels() > 1 ? mainBuf.getWritePointer (1) : nullptr;
    // EGNA UTGÅNGAR: bara när MULTI UT är på. Bitwig slår på alla utgångar själv, och då
    // skulle annars alla spår lämna huvudutgången och KOLV bli tyst.
    float* dirL[kLanes] {};
    float* dirR[kLanes] {};
    const bool multi = apvts.getRawParameterValue ("multiUt")->load() > 0.5f;
    for (int l = 0; l < kLanes; ++l)
    {
        engines.direct[(size_t) l] = false;
        if (! multi) { if (l + 1 < getBusCount (false) && getBus (false, l + 1)->isEnabled()) getBusBuffer (buffer, false, l + 1).clear(); continue; }
        if (l + 1 >= getBusCount (false)) continue;
        auto* bus = getBus (false, l + 1);
        if (bus == nullptr || ! bus->isEnabled() || bus->getNumberOfChannels() < 2) continue;
        auto bb = getBusBuffer (buffer, false, l + 1);
        dirL[l] = bb.getWritePointer (0);
        dirR[l] = bb.getWritePointer (1);
        engines.direct[(size_t) l] = true;
    }
    const float* extLp[kLanes];
    const float* extRp[kLanes];

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        Transport tp;
        tp.playing = playing;
        tp.ppq = ppq + start / sr * bpm / 60.0;
        tp.bpm = bpm;
        tp.sampleRate = sr;
        tp.numSamples = n;

        int count = seq.process (tp, events);
        const auto& now = seq.now();

        // BANOR: räkna fram pulserna för det här blocket och låt dem röra mönstret
        banor.process (playing, tp.ppq, bpm, n);
        count = applyFeel (count, tp, playing);
        count = applyBanor (count, n, bpm);
        float off[kLanes][kMacros] {};
        float macroAdj[kLanes][kMacros] {};
        for (int l = 0; l < kLanes; ++l)
            for (int m = 0; m < kMacros; ++m)
            {
                off[l][m] = banor.mod (BM1 + m, l, n / 2);
                macroAdj[l][m] = juce::jlimit (0.0f, 1.0f, now.macro[l][m] + off[l][m]);
            }
        engines.applyMacros (now, off);

        for (int i = 0; i < count; ++i)
        {
            live.flash[(size_t) events[i].lane].store (1.0f, std::memory_order_relaxed);
            if (midiOut) emitMidi (midi, events[i], start + events[i].offset);
        }

        // Racket: spår med inladdad plugg spelas av pluggen
        for (int l = 0; l < kLanes; ++l)
        {
            auto& L = extL[(size_t) l];
            auto& R = extR[(size_t) l];
            std::fill_n (L.data(), n, 0.0f);
            std::fill_n (R.data(), n, 0.0f);
            engines.external[(size_t) l] = rack.process (l, events, count, macroAdj[l], L.data(), R.data(), n);
            extLp[l] = L.data();
            extRp[l] = R.data();
        }

        engines.render (events, count, tmpL.data(), tmpR.data(), n, extLp, extRp, seq.ghostAt, seq.ghostCount);
        std::copy_n (tmpL.data(), n, outL + start);
        if (outR) std::copy_n (tmpR.data(), n, outR + start);
        for (int l = 0; l < kLanes; ++l)
            if (dirL[l] != nullptr)
            {
                std::copy_n (engines.laneOutL (l), n, dirL[l] + start);
                std::copy_n (engines.laneOutR (l), n, dirR[l] + start);
            }
    }

    // BARA MIDI: tysta allt ljud (huvudutgången och egna utgångar), noterna går ut ändå
    if (baraMidi)
    {
        mainBuf.clear();
        for (int l = 0; l < kLanes; ++l)
            if (dirL[l] != nullptr) { std::fill_n (dirL[l], numSamples, 0.0f); std::fill_n (dirR[l], numSamples, 0.0f); }
    }

    // not-av som inträffar i detta block (räknas från blockets början)
    if (midiOut) flushPending (midi, numSamples, false);
    else numPending = 0;

    live.playing.store (playing, std::memory_order_relaxed);
    live.root.store (seq.rootNote + seq.now().rootShift, std::memory_order_relaxed);
    live.numPins.store (numPins, std::memory_order_relaxed);
    publishLiveView ((long) std::floor ((ppq + numSamples / sr * bpm / 60.0) * 4.0));
    live.cpu.store ((float) load.getLoadAsProportion(), std::memory_order_relaxed);
}

// TÄTHET och BETONING: tunnar ut, fyller i och trycker fram slag, efter dirigenten men före BANOR.
// Allt avgörs av en hash på takt-steget, så samma ställe i låten låter likadant varje gång.
int KolvProcessor::applyFeel (int count, const Transport& tp, bool playing)
{
    const double spb = tp.sampleRate * 60.0 / tp.bpm / 4.0;       // sampel per sextondel
    const int beton = juce::roundToInt (pBetoning->load());
    const uint64_t seed = seq.settings.seed;
    auto stepAt = [&] (int offset) { return (long) std::floor (tp.ppq * 4.0 + offset / spb + 1.0e-6); };
    auto stressed = [beton] (long st)
    {
        const int s16 = (int) (((st % 16) + 16) % 16);
        switch (beton)
        {
            case 1: return s16 % 4 == 0;
            case 2: return s16 % 4 == 2;
            case 3: return (((st % 48) + 48) % 48) % 3 == 0;
            case 4: return (((st % 80) + 80) % 80) % 5 == 0;
            case 5: return s16 % 8 == 0 || s16 % 8 == 3 || s16 % 8 == 6;
            case 6: return s16 % 4 == 3;
            default: return false;
        }
    };
    auto rnd = [seed] (long st, int lane, int salt) { return (float) (hashOf (seed * 977u + (uint64_t) salt, (uint64_t) st, (uint64_t) lane) % 10000u) / 10000.0f; };

    int out = 0;
    bool hit[kLanes][4] {};   // vilka sextondelar i chunken som redan har slag (en chunk är kortare än 4 steg)
    const long firstStep = stepAt (0);
    for (int i = 0; i < count; ++i)
    {
        auto e = events[i];
        const long st = (long) std::floor (tp.ppq * 4.0 + e.offset / spb + 0.5);   // närmaste steg (sväng skjuter slagen)
        lastHitStep[(size_t) e.lane] = st;
        const float d = pTat[(size_t) e.lane]->load();
        if (st - firstStep >= 0 && st - firstStep < 4) hit[e.lane][st - firstStep] = true;
        if (d < 0.49f)
        {
            const bool anchor = (e.lane == Kick || e.lane == Bass) && ((st % 4) + 4) % 4 == 0;
            const float drop = e.accent ? juce::jmax (0.0f, (0.25f - d) * 2.4f) : (0.5f - d) * 2.0f;
            if (! anchor && rnd (st, e.lane, 1) < drop) continue;
        }
        if (beton > 0 && (e.lane == Hat || e.lane == Click || e.lane == Perc))
        {
            if (stressed (st)) { e.vel = juce::jmin (1.0f, e.vel * 1.3f + 0.08f); e.accent = true; }
            else e.vel *= 0.72f;
        }
        events[out++] = e;
    }
    count = out;

    // över 50 %: spökslag på tomma sextondelar (inte kick och bas: de är golvet)
    if (playing)
        for (int l : { (int) Hat, (int) Click, (int) Perc, (int) Stab })
        {
            const float d = pTat[(size_t) l]->load();
            if (d < 0.51f || ! seq.now().active[l] || lastEv[(size_t) l].lane != l) continue;
            if (firstStep - lastHitStep[(size_t) l] > 16) continue;   // spåret tiger just nu: inga spökslag
            for (long st = firstStep; st <= stepAt (tp.numSamples - 1); ++st)
            {
                const int off = (int) std::ceil ((st / 4.0 - tp.ppq) * 4.0 * spb);
                if (off < 0 || off >= tp.numSamples || st - firstStep >= 4 || hit[l][st - firstStep]) continue;
                if (rnd (st, l, 2) >= (d - 0.5f) * 2.0f * (l == Stab ? 0.25f : 0.7f)) continue;
                if (count >= kMaxEvents) break;
                auto e = lastEv[(size_t) l];
                e.offset = off;
                e.vel = (0.28f + 0.3f * rnd (st, l, 3)) * (beton > 0 && stressed (st) ? 1.6f : 1.0f);
                e.accent = false;
                e.detune = 0.0f; e.decayMul = l == Hat ? 0.7f : 1.0f;
                events[count++] = e;
            }
        }
    std::stable_sort (events, events + count, [] (const Event& a, const Event& b) { return a.offset < b.offset; });
    return count;
}

// BANOR som ändrar händelserna: Ton (transponerar), Stutter (upprepar senaste slaget snabbt)
int KolvProcessor::applyBanor (int count, int n, double bpm)
{
    // Ton: bas, stab och perc får nya toner (även MIDI ut), trummorna stäms om i sampelmotorn
    for (int l = 0; l < kLanes; ++l)
    {
        const float tune = pTon[(size_t) l]->load();   // spårets TON-ratt: allt kan stämmas ner
        if (! banor.any (BTon, l)) { engines.setPitchOffset (l, tune); continue; }
        bool set = false;
        for (int i = 0; i < count; ++i)
        {
            auto& e = events[i];
            if (e.lane != l) continue;
            const float semis = banor.mod (BTon, l, e.offset) * 12.0f;
            if (l == Bass || l == Stab || l == Perc) e.note = juce::jlimit (0, 127, e.note + juce::roundToInt (semis));
            else if (! set) { engines.setPitchOffset (l, tune + semis); set = true; }
        }
        if (! set) engines.setPitchOffset (l, tune);
    }

    for (int i = 0; i < count; ++i) lastEv[(size_t) events[i].lane] = events[i];

    // Stutter: varje slag kastar 2–4 snabba upprepningar (1/32) av spårets senaste ton
    const int spacing = juce::jmax (1, (int) (sr * 60.0 / bpm / 8.0));
    for (int k = 0; k < kBanor; ++k)
    {
        const auto& b = banor.set[k];
        if (b.target != BStutter) continue;
        const int reps = 2 + juce::roundToInt (std::abs (b.depth) * 2.0f);
        for (int h = 0; h < banor.numHits[k]; ++h)
            for (int l = 0; l < kLanes; ++l)
            {
                if (! b.actsOn (l) || lastEv[(size_t) l].lane != l) continue;
                for (int r = 0; r < reps && numStutter < (int) stutter.size(); ++r)
                {
                    auto e = lastEv[(size_t) l];
                    e.offset = banor.hitOffset[k][h] + r * spacing;
                    e.vel = juce::jlimit (0.05f, 1.0f, e.vel * (1.0f - 0.15f * (float) r));
                    e.gate = juce::jmin (e.gate, spacing);
                    e.accent = false;
                    stutter[(size_t) numStutter++] = e;
                }
            }
    }

    // lägg in de upprepningar som hamnar i det här blocket, spara resten
    int keep = 0;
    for (int i = 0; i < numStutter; ++i)
    {
        auto e = stutter[(size_t) i];
        if (e.offset < n)
        {
            if (count < kMaxEvents) events[count++] = e;
        }
        else
        {
            e.offset -= n;
            stutter[(size_t) keep++] = e;
        }
    }
    numStutter = keep;
    std::stable_sort (events, events + count, [] (const Event& a, const Event& b) { return a.offset < b.offset; });
    return count;
}

void KolvProcessor::publishLiveView (long globalStep)
{
    for (int k = 0; k < kBanor; ++k)
    {
        live.banaLevel[(size_t) k].store (banor.level[k], std::memory_order_relaxed);
        live.banaStep[(size_t) k].store (banor.stepIndexNow[k], std::memory_order_relaxed);
        live.banaRot[(size_t) k].store (banor.extraRotation (k), std::memory_order_relaxed);
    }
    const auto& st = seq.now();
    for (int l = 0; l < kLanes; ++l)
    {
        uint32_t mask = 0, cmask = 0, rmask = 0, lmask = 0;
        const auto& g = st.lanes[l];
        for (int i = 0; i < g.length && i < 32; ++i)
        {
            if (g.steps[i].on) mask |= (1u << i);
            if (g.steps[i].on && g.steps[i].cond != 0) cmask |= (1u << i);
            if (g.steps[i].on && g.steps[i].roll > 1) rmask |= (1u << i);
            if (g.steps[i].on && g.steps[i].lock != 0) lmask |= (1u << i);
        }
        int shownLen = g.length;
        if (pEgen[(size_t) l]->load() > 0.5f)
        {
            // EGEN: visa dina steg, alltid 16
            const uint32_t u = userSteps[(size_t) l].load (std::memory_order_relaxed);
            mask = u & 0xFFFFu; cmask = rmask = lmask = 0; shownLen = 16;
            live.accMask[(size_t) l].store (u >> 16, std::memory_order_relaxed);
        }
        else live.accMask[(size_t) l].store (0, std::memory_order_relaxed);
        live.mask[(size_t) l].store (mask, std::memory_order_relaxed);
        live.condMask[(size_t) l].store (cmask, std::memory_order_relaxed);
        live.rollMask[(size_t) l].store (rmask, std::memory_order_relaxed);
        live.lockMask[(size_t) l].store (lmask, std::memory_order_relaxed);
        live.length[(size_t) l].store (shownLen, std::memory_order_relaxed);
        live.active[(size_t) l].store (st.active[l], std::memory_order_relaxed);
    }
    live.globalStep.store (globalStep, std::memory_order_relaxed);
    live.bar.store (st.bar, std::memory_order_relaxed);
    live.phase.store ((int) st.phase, std::memory_order_relaxed);
    live.fill.store (st.preDrop ? 2 : (st.fill ? 1 : 0), std::memory_order_relaxed);
    live.energy.store (st.energy, std::memory_order_relaxed);
    live.style.store (st.style, std::memory_order_relaxed);
    live.styleSeed.store ((int) seq.settings.seed * 64 + seq.settings.style + 1, std::memory_order_relaxed);
    live.nextStyle.store (st.nextStyle, std::memory_order_relaxed);
    live.arcStart.store (st.arcStart, std::memory_order_relaxed);
    live.arc.store (st.arc, std::memory_order_relaxed);
    live.density.store (st.density, std::memory_order_relaxed);
    live.budget.store (st.budget, std::memory_order_relaxed);

    auto& c = seq.conductor();
    const int ns = juce::jmin (c.numSections(), kMaxSections);
    for (int i = 0; i < ns; ++i)
    {
        live.secPhase[(size_t) i].store ((int) c.section (i).phase, std::memory_order_relaxed);
        live.secStart[(size_t) i].store (c.section (i).startBar, std::memory_order_relaxed);
    }
    live.numSections.store (ns, std::memory_order_relaxed);
    live.arcBars.store (juce::jmax (1, c.arcBars()), std::memory_order_relaxed);
}

// ======================= LÄR =======================
juce::String KolvProcessor::learnFromFiles (const juce::Array<juce::File>& files)
{
    if (isDemo) return juce::String::fromUTF8 ("Finns i fullversionen");
    std::vector<LearnNote> notes;
    double offset = 0.0;
    int bpmHint = 0, used = 0;
    for (const auto& f : files)
    {
        juce::FileInputStream in (f);
        if (! in.openedOk()) continue;
        juce::MidiFile mf;
        if (! mf.readFrom (in)) continue;
        const int tpq = mf.getTimeFormat();
        if (tpq <= 0) continue; // SMPTE-tid stöds inte
        double fileEnd = 0.0;
        for (int t = 0; t < mf.getNumTracks(); ++t)
        {
            const auto* seqT = mf.getTrack (t);
            for (int i = 0; i < seqT->getNumEvents(); ++i)
            {
                const auto& m = seqT->getEventPointer (i)->message;
                const double q = m.getTimeStamp() / (double) tpq;
                fileEnd = juce::jmax (fileEnd, q);
                if (m.isTempoMetaEvent() && bpmHint == 0)
                    bpmHint = juce::roundToInt (60.0 / juce::jmax (1.0e-3, m.getTempoSecondsPerQuarterNote()));
                if (m.isNoteOn())
                    notes.push_back ({ offset + q, m.getNoteNumber(), m.getVelocity(), m.getChannel() });
            }
        }
        offset += juce::jmax (4.0, std::ceil (fileEnd / 4.0 - 1.0e-6) * 4.0);
        ++used;
    }
    if (used == 0) return juce::String::fromUTF8 ("Kunde inte läsa någon MIDI-fil.");
    std::sort (notes.begin(), notes.end(), [] (const LearnNote& a, const LearnNote& b) { return a.ppq < b.ppq; });

    const int cur = learnedIdx.load();
    const int next = cur == 0 ? 1 : 0;
    LearnedStyle ls;
    char report[220] = {};
    if (! learnStyle (notes.data(), (int) notes.size(), offset, bpmHint, ls, report, (int) sizeof (report)))
        return juce::String::fromUTF8 (report);

    juce::String name = files.size() == 1 ? files[0].getFileNameWithoutExtension() : juce::String::fromUTF8 ("LÄRD");
    name = name.toUpperCase().substring (0, 30);
    std::snprintf (ls.name, sizeof (ls.name), "%s", name.toRawUTF8());
    learned[next] = ls;
    learned[next].bind();
    learnedIdx = next;
    ++learnedVersion;

    if (auto* p = apvts.getParameter ("stil"))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) (kNumStyles + 1)));
        p->endChangeGesture();
    }
    return juce::String::fromUTF8 (report);
}

juce::String KolvProcessor::learnedName() const
{
    const int li = learnedIdx.load();
    return li >= 0 ? juce::String::fromUTF8 (learned[li].name) : juce::String();
}

// ======================= MIDI-EXPORT =======================
juce::String KolvProcessor::exportMidi (const juce::File& file, int bars)
{
    if (isDemo) return juce::String::fromUTF8 ("Finns i fullversionen");
    Settings s = buildSettings();
    std::array<Pin, kMaxPins> pinCopy {};
    {
        const juce::SpinLock::ScopedLockType sl (pinsLock);
        for (int i = 0; i < numPins; ++i) pinCopy[(size_t) i] = pins[(size_t) i];
        s.numPins = numPins;
    }
    s.pins = pinCopy.data();

    auto offline = std::make_unique<Sequencer>();
    offline->settings = s;
    offline->swing = pSvang->load();
    readGroove (offline->groove);
    offline->rootNote = 36 + juce::jlimit (0, 11, (int) pRot->load());

    const double bpm = live.bpm.load();
    const double osr = 48000.0;
    const int tpq = 960;
    const bool perLane = pKanaler->load() > 0.5f;
    const long total = (long) (bars * 4 * 60.0 / bpm * osr);

    juce::MidiMessageSequence tracks[kLanes];
    std::vector<Event> ev ((size_t) kMaxEvents);
    for (long pos = 0; pos < total; pos += 512)
    {
        const int n = (int) juce::jmin<long> (512, total - pos);
        Transport tp { true, pos / osr * bpm / 60.0, bpm, osr, n };
        const int c = offline->process (tp, ev.data());
        for (int i = 0; i < c; ++i)
        {
            const auto& e = ev[(size_t) i];
            const double onQ = (pos + e.offset) / osr * bpm / 60.0;
            const double offQ = onQ + juce::jmax (1, e.gate) / osr * bpm / 60.0;
            const int ch = midiChannelFor (e.lane, perLane);
            const auto vel = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (e.vel * 127.0f));
            auto add = [&] (int note)
            {
                note = juce::jlimit (0, 127, note);
                tracks[e.lane].addEvent (juce::MidiMessage::noteOn (ch, note, vel), std::round (onQ * tpq));
                tracks[e.lane].addEvent (juce::MidiMessage::noteOff (ch, note), std::round (offQ * tpq));
            };
            if (e.lane == Stab) { add (e.note); add (e.note + 3); add (e.note + 7); add (e.note + 10); }
            else add (e.note);
        }
    }

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    juce::MidiMessageSequence tempoTrack;
    tempoTrack.addEvent (juce::MidiMessage::tempoMetaEvent (juce::roundToInt (60000000.0 / bpm)), 0);
    tempoTrack.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
    mf.addTrack (tempoTrack);
    for (int l = 0; l < kLanes; ++l)
    {
        tracks[l].addEvent (juce::MidiMessage::textMetaEvent (3, juce::String::fromUTF8 (laneName (l))), 0);
        tracks[l].sort();
        tracks[l].updateMatchedPairs();
        mf.addTrack (tracks[l]);
    }

    file.deleteFile();
    juce::FileOutputStream out (file);
    if (! out.openedOk()) return juce::String::fromUTF8 ("Kunde inte skriva filen.");
    if (! mf.writeTo (out)) return juce::String::fromUTF8 ("Kunde inte skriva MIDI.");
    return {};
}

// ======================= SPARA / LADDA =======================
void KolvProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    for (auto id : { "RACK", "LARD", "PINS", "LJUD" })
        if (auto c = state.getChildWithName (id); c.isValid()) state.removeChild (c, nullptr);

    state.appendChild (rack.save(), nullptr);
    {
        juce::ValueTree t ("LJUD");
        for (int l = 0; l < kLanes; ++l) t.setProperty ("l" + juce::String (l), source[(size_t) l], nullptr);
        state.appendChild (t, nullptr);
    }

    const int li = learnedIdx.load();
    if (li >= 0)
    {
        const auto& L = learned[li];
        juce::ValueTree t ("LARD");
        t.setProperty ("name", juce::String::fromUTF8 (L.name), nullptr);
        t.setProperty ("origin", juce::String::fromUTF8 (L.origin), nullptr);
        for (int l = 0; l < 6; ++l)
        {
            t.setProperty ("pat" + juce::String (l), juce::String (L.pat[l]), nullptr);
            t.setProperty ("slot" + juce::String (l), juce::String (L.slot[l]), nullptr);
        }
        const auto& S = L.style;
        t.setProperty ("swing", S.swing, nullptr);
        t.setProperty ("micro", S.microMax, nullptr);
        t.setProperty ("bpm", S.bpmHint, nullptr);
        juce::StringArray w, sc;
        for (float x : S.laneWeight) w.add (juce::String (x));
        for (auto x : S.scale) sc.add (juce::String ((int) x));
        t.setProperty ("weights", w.joinIntoString (","), nullptr);
        t.setProperty ("scale", sc.joinIntoString (","), nullptr);
        state.appendChild (t, nullptr);
    }

    {
        const juce::SpinLock::ScopedLockType sl (pinsLock);
        juce::ValueTree t ("PINS");
        for (int i = 0; i < numPins; ++i)
        {
            juce::ValueTree p ("PIN");
            p.setProperty ("bar", (juce::int64) pins[(size_t) i].bar, nullptr);
            for (int l = 0; l < kLanes; ++l) p.setProperty ("l" + juce::String (l), encodeGenome (pins[(size_t) i].lanes[l]), nullptr);
            t.appendChild (p, nullptr);
        }
        state.appendChild (t, nullptr);
    }

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void KolvProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (isDemo) return; // demon sparar inget: den startar alltid på demo-låt 1
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);

    const auto rackTree = tree.getChildWithName ("RACK").createCopy();
    const auto lard = tree.getChildWithName ("LARD").createCopy();
    const auto pinTree = tree.getChildWithName ("PINS").createCopy();
    const auto ljud = tree.getChildWithName ("LJUD").createCopy();
    for (auto id : { "RACK", "LARD", "PINS", "LJUD" })
        if (auto c = tree.getChildWithName (id); c.isValid()) tree.removeChild (c, nullptr);
    apvts.replaceState (tree);

    if (lard.isValid())
    {
        const int next = learnedIdx.load() == 0 ? 1 : 0;
        LearnedStyle L;
        std::snprintf (L.name, sizeof (L.name), "%s", lard.getProperty ("name").toString().toRawUTF8());
        std::snprintf (L.origin, sizeof (L.origin), "%s", lard.getProperty ("origin").toString().toRawUTF8());
        bool ok = true;
        for (int l = 0; l < 6; ++l)
        {
            const auto p = lard.getProperty ("pat" + juce::String (l)).toString();
            const auto s = lard.getProperty ("slot" + juce::String (l)).toString();
            if (p.length() < 3 || p.length() > 32 || s.length() > 32) { ok = false; break; }
            std::snprintf (L.pat[l], sizeof (L.pat[l]), "%s", p.toRawUTF8());
            std::snprintf (L.slot[l], sizeof (L.slot[l]), "%s", s.toRawUTF8());
        }
        if (ok)
        {
            auto& S = L.style;
            S.swing = (float) (double) lard.getProperty ("swing", 0.0);
            S.microMax = (float) (double) lard.getProperty ("micro", 0.1);
            S.bpmHint = (int) lard.getProperty ("bpm", 128);
            const int lens[3][4] = { { 16, 15, 0, 0 }, { 16, 12, 0, 0 }, { 16, 5, 7, 0 } };
            std::memcpy (S.lens, lens, sizeof (lens));
            auto w = juce::StringArray::fromTokens (lard.getProperty ("weights").toString(), ",", "");
            for (int i = 0; i < 6; ++i) S.laneWeight[i] = i < w.size() ? (float) w[i].getDoubleValue() : 1.0f;
            S.laneWeight[0] = 0.0f;
            const float ops[6] = { 0.6f, 1.5f, 1.0f, 0.6f, 1.2f, 1.0f };
            std::memcpy (S.opWeight, ops, sizeof (ops));
            S.cutChance = 0.1f; S.drive = 0.4f; S.dub = 0.5f; S.bright = 0.5f; S.reso = 0.4f;
            auto sc = juce::StringArray::fromTokens (lard.getProperty ("scale").toString(), ",", "");
            for (int i = 0; i < 8; ++i) S.scale[i] = (int8_t) (i < sc.size() ? juce::jlimit (-12, 12, sc[i].getIntValue()) : 0);
            const int nearDefault[4] = { 0, 1, 3, 5 };
            std::memcpy (S.near, nearDefault, sizeof (S.near));
            learned[next] = L;
            learned[next].bind();
            learnedIdx = next;
            ++learnedVersion;
        }
    }

    if (pinTree.isValid())
    {
        const juce::SpinLock::ScopedLockType sl (pinsLock);
        int n = 0;
        for (const auto& p : pinTree)
        {
            if (n >= kMaxPins) break;
            pins[(size_t) n].bar = (long) (juce::int64) p.getProperty ("bar", 0);
            for (int l = 0; l < kLanes; ++l) pins[(size_t) n].lanes[l] = decodeGenome (p.getProperty ("l" + juce::String (l)).toString());
            pinOrder[(size_t) n] = ++pinCounter;
            ++n;
        }
        numPins = n;
        ++pinsVersion;
    }

    for (int l = 0; l < kLanes; ++l)
        userSteps[(size_t) l].store ((uint32_t) (juce::int64) apvts.state.getProperty ("steg" + juce::String (l), 0), std::memory_order_relaxed);

    for (int l = 0; l < kLanes; ++l)
        source[(size_t) l] = ljud.isValid() ? ljud.getProperty ("l" + juce::String (l)).toString() : juce::String();

    // Pluggar och ljud laddas på message-tråden
    std::weak_ptr<int> token = alive;
    juce::MessageManager::callAsync ([this, token, rackTree]
    {
        if (token.expired()) return;
        rack.restore (rackTree);
        kitNow = -1;
        refreshSounds();
    });
}

// ======================= LJUD =======================
namespace
{
const char* kitSampleFor (const Kit& k, int lane) noexcept
{
    switch (lane)
    {
        case Kick:  return k.kick;
        case Hat:   return k.hat;
        case Click: return k.click;
        case Perc:  return k.perc;
        case Bass:  return k.bass;
        case Stab:  return k.stab;
        default:    return nullptr;
    }
}

// Vilka kategorier ett spår slumpar bland (prefix i filnamnen)
juce::StringArray shufflePool (int lane)
{
    auto& lib = SampleLibrary::get();
    juce::StringArray out;
    auto add = [&] (const char* pre) { out.addArray (lib.namesIn (pre)); };
    switch (lane)
    {
        case Kick:  add ("K"); break;
        case Hat:   for (auto& n : lib.namesIn ("H")) if (! n.containsIgnoreCase ("Open") && ! n.containsIgnoreCase ("Ride")) out.add (n); break;
        case Click: add ("C"); for (auto& n : lib.namesIn ("P")) if (n.containsIgnoreCase ("Rim") || n.containsIgnoreCase ("Clave") || n.containsIgnoreCase ("Wood")) out.add (n); break;
        case Perc:  add ("P"); add ("F"); break;
        case Bass:  add ("B"); break;
        case Stab:  add ("S"); break;
        default: break;
    }
    return out;
}
} // namespace

int KolvProcessor::wantedKit()
{
    const int k = juce::jlimit (0, kNumKits, (int) pKit->load());
    if (k > 0) return k - 1;
    const auto set = buildSettings();
    // Under uppspelning kan stilen ha vandrat: använd den som spelar, men bara om den räknats fram
    // med samma seed och stil som nu (annars har en ny idé just valts och audio-tråden ligger efter)
    const int key = (int) set.seed * 64 + set.style + 1;
    int style = live.playing.load() && live.styleSeed.load() == key ? live.style.load() : set.resolvedStyle();
    if (style >= kNumStyles) return kitIndexOf ("Betong Grund");
    const unsigned seed = (unsigned) juce::jlimit (1, 9999, (int) pSeed->load());
    return autoKitFor (style, seed);
}

juce::String KolvProcessor::currentKitName() const
{
    return kitNow >= 0 && kitNow < kNumKits ? juce::String::fromUTF8 (kKits[kitNow].name) : juce::String();
}

void KolvProcessor::refreshSounds()
{
    auto& lib = SampleLibrary::get();
    auto& user = UserLibrary::get();
    kitNow = juce::jlimit (0, kNumKits - 1, wantedKit());
    bibKeyNow = wantedBibKey();
    const bool bibOn = bibKeyNow >= 0;
    const int bibSeed = juce::jlimit (1, 9999, (int) pSeed->load());
    const auto& kit = kKits[kitNow];
    for (int l = 0; l < kLanes; ++l)
    {
        const auto& src = source[(size_t) l];
        if (src == "synt") { engines.setSample (l, nullptr); applied[l] = {}; continue; }
        if (src.startsWith ("kolv:"))
        {
            auto parts = juce::StringArray::fromTokens (src, ":", "");
            const int recipe = juce::jlimit (0, kNumAcidRecipes - 1, parts[1].getIntValue());
            engines.setAcid (l, recipe, (unsigned) juce::jmax (0, parts[2].getIntValue()));
            applied[l] = src;
            continue;
        }
        juce::String name = src.isNotEmpty() ? src : juce::String::fromUTF8 (kitSampleFor (kit, l));
        if (src.isEmpty() && bibOn)
        {
            // samma idé ger samma ljud ur biblioteket, ny idé ger nya
            const auto pick = user.pick (l, (unsigned) bibSeed * 2654435761u + (unsigned) l * 40503u);
            if (pick.isNotEmpty()) name = pick;
        }
        const SampleData* a = name.startsWith ("fil:") ? user.load (name)
                            : name.startsWith ("verk:") ? KickWorkshop::get().load (name) : lib.load (name);
        if (a == nullptr) // okänt namn (t.ex. från en äldre version): ta kitets ljud
        {
            name = juce::String::fromUTF8 (kitSampleFor (kit, l));
            a = lib.load (name);
        }
        const SampleData* alt = nullptr;
        if (l == Hat)  alt = lib.load (juce::String::fromUTF8 (kit.hatOpen));
        if (l == Perc) alt = src.isEmpty() ? lib.load (juce::String::fromUTF8 (kit.percAlt)) : nullptr;
        engines.setSample (l, a, alt);
        applied[l] = a != nullptr ? name : juce::String();
    }
}

void KolvProcessor::timerCallback()
{
    // NAV öppnas här, aldrig i ljudtråden
    if (pNav->load() > 0.5f && ! navTried) { navTried = true; navReady.store (nav.open()); }
    else if (pNav->load() <= 0.5f && ! navReady.load()) navTried = false;
   #if KOLV_DEMO
    enforceDemo();
   #endif
    if (wantedKit() != kitNow || wantedBibKey() != bibKeyNow) refreshSounds();
}

int KolvProcessor::wantedBibKey() const
{
    auto& user = UserLibrary::get();
    if (pEgetBib == nullptr || pEgetBib->load() < 0.5f || user.scanning() || user.count() == 0) return -1;
    return juce::jlimit (1, 9999, (int) pSeed->load()) * 8 + (user.count() & 7);
}

void KolvProcessor::setLaneSource (int lane, const juce::String& src)
{
    if (lane < 0 || lane >= kLanes) return;
    source[(size_t) lane] = src;
    refreshSounds();
}

juce::String KolvProcessor::laneSoundName (int lane) const
{
    if (lane < 0 || lane >= kLanes) return {};
    if (applied[lane].isEmpty()) return "SYNT";
    if (applied[lane].startsWith ("kolv:"))
    {
        auto parts = juce::StringArray::fromTokens (applied[lane], ":", "");
        return "KOLV " + juce::String::fromUTF8 (acidRecipes()[juce::jlimit (0, kNumAcidRecipes - 1, parts[1].getIntValue())].name)
             + " " + juce::String (parts[2].getIntValue() % 100);
    }
    if (applied[lane].startsWith ("fil:")) return UserLibrary::displayName (applied[lane]).toUpperCase();
    if (applied[lane].startsWith ("verk:")) return juce::String::fromUTF8 ("KICKVERKSTAD");
    return SampleLibrary::displayName (applied[lane]);
}

void KolvProcessor::shuffleLaneSound (int lane)
{
    if (source[(size_t) lane].startsWith ("kolv:"))
    {
        // gamla KOLV: ny variant, ibland ett nytt recept
        auto& r = juce::Random::getSystemRandom();
        auto parts = juce::StringArray::fromTokens (source[(size_t) lane], ":", "");
        const int recipe = r.nextFloat() < 0.3f ? r.nextInt (kNumAcidRecipes) : parts[1].getIntValue();
        setLaneSource (lane, "kolv:" + juce::String (recipe) + ":" + juce::String (1 + r.nextInt (999)));
        return;
    }
    if (applied[lane].startsWith ("verk:"))
    {
        setLaneSource (lane, KickWorkshop::random (juce::Random::getSystemRandom()).toSource());
        return;
    }
    auto pool = shufflePool (lane);
    if (applied[lane].startsWith ("fil:"))
    {
        // eget ljud: tärningen slår bland dina egna ljud för spåret
        auto& user = UserLibrary::get();
        const int n = user.countIn (lane);
        if (n > 1)
            for (int t = 0; t < 8; ++t)
            {
                const auto c = user.pick (lane, (unsigned) juce::Random::getSystemRandom().nextInt (n));
                if (c != applied[lane]) { setLaneSource (lane, c); return; }
            }
    }
    pool.removeString (applied[lane]);
    if (pool.isEmpty()) return;
    setLaneSource (lane, pool[juce::Random::getSystemRandom().nextInt (pool.size())]);
}

bool KolvProcessor::similarLaneSound (int lane)
{
    if (lane < 0 || lane >= kLanes || applied[lane].isEmpty() || applied[lane].startsWith ("kolv:") || applied[lane].startsWith ("verk:")) return false;
    const auto id = UserLibrary::get().similar (lane, applied[lane], similarRng);
    if (id.isEmpty()) return false;
    setLaneSource (lane, id);
    return true;
}

// ======================= IDÉER =======================
void KolvProcessor::setParam (const char* id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

// Banor slumpas efter ett recept, så att det blir techno och inte brus
void KolvProcessor::randomizeBana (int k)
{
    auto& r = rng();
    auto pick = [&] (std::initializer_list<std::pair<int, int>> w)
    {
        int total = 0; for (auto& x : w) total += x.second;
        int v = r.nextInt (juce::jmax (1, total));
        for (auto& x : w) { if (v < x.second) return x.first; v -= x.second; }
        return w.begin()->first;
    };
    const int t = pick ({ { BEko, 18 }, { BFilter, 18 }, { BStutter, 12 }, { BTon, 10 }, { BKross, 10 }, { BHacka, 10 },
                          { BM1, 6 }, { BM2, 3 }, { BM3, 2 }, { BM4, 2 }, { BRotate, 5 } });
    int lane = 0;
    switch (t)
    {
        case BEko:     lane = pick ({ { Stab, 5 }, { Perc, 4 }, { Click, 4 }, { Hat, 2 }, { Bass, 1 } }); break;
        case BTon:     lane = pick ({ { Perc, 5 }, { Stab, 3 }, { Bass, 2 }, { Click, 2 }, { Hat, 1 } }); break;
        case BStutter: lane = pick ({ { Perc, 4 }, { Hat, 3 }, { Click, 3 }, { Stab, 2 }, { Bass, 1 } }); break;
        case BHacka:   lane = pick ({ { Stab, 3 }, { Bass, 3 }, { Hat, 2 }, { kBanaAllLanes, 2 } }); break;
        case BFilter:  lane = pick ({ { Hat, 3 }, { Stab, 3 }, { Bass, 3 }, { Perc, 2 }, { kBanaAllLanes, 1 } }); break;
        case BKross:   lane = pick ({ { Perc, 3 }, { Click, 3 }, { Hat, 2 }, { Stab, 2 }, { kBanaAllLanes, 1 } }); break;
        default:       lane = pick ({ { Bass, 4 }, { Stab, 3 }, { Perc, 2 }, { Hat, 1 } }); break;
    }
    static const int stepChoices[] = { 5, 7, 8, 9, 11, 12, 13, 16, 16, 16 };
    const int steps = stepChoices[r.nextInt (10)];
    const int hits = 1 + r.nextInt (juce::jmax (1, steps / 2));
    const int rate = pick ({ { 1, 40 }, { 2, 15 }, { 4, 12 }, { 6, 10 }, { 7, 8 }, { 0, 8 }, { 5, 5 }, { 8, 4 } });
    float depth = 0.35f + r.nextFloat() * 0.55f;
    if ((t == BFilter || t == BTon) && r.nextFloat() < 0.35f) depth = -depth;
    const juce::String id = "b" + juce::String (k + 1);
    setParam ((id + "mal").toRawUTF8(), (float) t);
    setParam ((id + "spar").toRawUTF8(), (float) lane);
    setParam ((id + "steg").toRawUTF8(), (float) steps);
    setParam ((id + "slag").toRawUTF8(), (float) hits);
    setParam ((id + "rot").toRawUTF8(), (float) r.nextInt (steps));
    setParam ((id + "takt").toRawUTF8(), (float) rate);
    setParam ((id + "djup").toRawUTF8(), depth);
    setParam ((id + "decay").toRawUTF8(), 0.1f + r.nextFloat() * 0.5f);
}

juce::String KolvProcessor::randomizeBanor()
{
    auto& r = rng();
    const int active = 3 + r.nextInt (3);
    for (int k = 0; k < kBanor; ++k)
    {
        if (k < active) randomizeBana (k);
        else setParam (("b" + juce::String (k + 1) + "mal").toRawUTF8(), (float) BOff);
    }
    return juce::String::fromUTF8 ("Nya banor: ") + juce::String (active) + juce::String::fromUTF8 (" igång.");
}

namespace
{
juce::StringArray extraIdeaParams()
{
    juce::StringArray ids { "kross", "skev", "ekoTid", "ekoFb", "ekoTon", "ekoNiv", "betoning", "egetBib" };
    for (int i = 0; i < kLanes; ++i) ids.add ("eko" + juce::String (i));
    const char* suf[8] = { "mal", "spar", "steg", "slag", "rot", "takt", "djup", "decay" };
    for (int k = 0; k < kBanor; ++k) for (auto* x : suf) ids.add ("b" + juce::String (k + 1) + x);
    return ids;
}
} // namespace

KolvProcessor::Idea KolvProcessor::captureIdea() const
{
    Idea i;
    i.seed = (int) pSeed->load();
    i.stil = (int) pStil->load();
    i.kit = (int) pKit->load();
    i.rot = (int) pRot->load();
    i.svang = pSvang->load();
    i.src = source;
    for (const auto& id : extraIdeaParams())
        if (auto* v = apvts.getRawParameterValue (id)) i.extra.push_back ({ id, v->load() });
    return i;
}

void KolvProcessor::applyIdea (const Idea& i)
{
    setParam ("seed", (float) i.seed);
    setParam ("stil", (float) i.stil);
    setParam ("kit", (float) i.kit);
    setParam ("rot", (float) i.rot);
    setParam ("svang", i.svang);
    source = i.src;
    for (const auto& [id, v] : i.extra) setParam (id.toRawUTF8(), v);
    heldRoot = -1;
    clearPinsRequest = true; // fästen hör till den gamla idén
    refreshSounds();
}

void KolvProcessor::pushIdea (const Idea& i)
{
    if (ideaPos >= 0 && ideaPos + 1 < (int) ideas.size())
        ideas.erase (ideas.begin() + ideaPos + 1, ideas.end());
    ideas.push_back (i);
    if (ideas.size() > 64) ideas.erase (ideas.begin());
    ideaPos = (int) ideas.size() - 1;
}

juce::String KolvProcessor::describeIdea() const
{
    static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    auto s = const_cast<KolvProcessor*> (this)->buildSettings();
    const int st = s.resolvedStyle();
    const juce::String style = st >= kNumStyles ? learnedName() : juce::String::fromUTF8 (styleAt (st).name);
    return juce::String::fromUTF8 ("IDÉ ") + juce::String (ideaPos + 1) + "/" + juce::String ((int) ideas.size())
         + juce::String::fromUTF8 ("  ·  ") + style + juce::String::fromUTF8 ("  ·  kit ") + currentKitName()
         + juce::String::fromUTF8 ("  ·  ") + notes[juce::jlimit (0, 11, (int) pRot->load())] + "m";
}

juce::String KolvProcessor::newIdea()
{
    if (isDemo) return juce::String::fromUTF8 ("Finns i fullversionen");
    auto& rnd = juce::Random::getSystemRandom();
    if (ideas.empty()) pushIdea (captureIdea());
    else ideas[(size_t) ideaPos] = captureIdea(); // spara dina ändringar i den nuvarande

    Idea i = captureIdea();
    i.seed = 1 + rnd.nextInt (9999);
    i.stil = 0;  // AUTO: seeden väljer stil
    i.kit = 0;   // AUTO: kitet följer stilen
    static const int roots[] = { 9, 7, 5, 2, 0, 4, 10, 3, 6, 11, 8, 1 }; // vanligast först
    i.rot = roots[rnd.nextInt (rnd.nextFloat() < 0.75f ? 6 : 12)];
    i.svang = juce::jlimit (0.0f, 0.4f, 0.05f + rnd.nextFloat() * 0.25f);
    for (auto& x : i.src) x = {};
    applyIdea (i);
    randomizeBanor();
    // lite STÖK ibland
    setParam ("skev", rnd.nextFloat() < 0.3f ? rnd.nextFloat() * 0.4f : 0.0f);
    setParam ("kross", rnd.nextFloat() < 0.2f ? rnd.nextFloat() * 0.35f : 0.0f);
    setParam ("ekoTid", (float) (rnd.nextFloat() < 0.6f ? 3 : rnd.nextInt (7)));
    pushIdea (captureIdea());
    return describeIdea();
}

juce::String KolvProcessor::gnista()
{
    if (isDemo) return juce::String::fromUTF8 ("Finns i fullversionen");
    auto& r = juce::Random::getSystemRandom();
    auto laneU8 = [] (int l) { return juce::String::fromUTF8 (laneName (l)); };
    for (int attempt = 0; attempt < 8; ++attempt)
    {
        switch (r.nextInt (8))
        {
            case 0: // nytt ljud på ett spår som spelar BETONG-ljud
            {
                const int l = r.nextInt (kLanes);
                if (rack.isLoaded (l) || source[(size_t) l] == "synt") break;
                shuffleLaneSound (l);
                return juce::String::fromUTF8 ("GNISTA: nytt ljud på ") + laneU8 (l) + ": " + laneSoundName (l);
            }
            case 1: // en ny bana
            {
                const int k = r.nextInt (kBanor);
                randomizeBana (k);
                const int t = (int) apvts.getRawParameterValue ("b" + juce::String (k + 1) + "mal")->load();
                const int l = (int) apvts.getRawParameterValue ("b" + juce::String (k + 1) + "spar")->load();
                return juce::String::fromUTF8 ("GNISTA: bana ") + juce::String (k + 1) + " = " + juce::String::fromUTF8 (banaTargetName (t))
                     + juce::String::fromUTF8 (" på ") + (l >= kLanes ? juce::String ("ALLA") : laneU8 (l));
            }
            case 2: // eko på ett spår
            {
                const int pick[] = { Stab, Perc, Click, Hat };
                const int l = pick[r.nextInt (4)];
                const float v = 0.15f + r.nextFloat() * 0.45f;
                setParam (("eko" + juce::String (l)).toRawUTF8(), v);
                return juce::String::fromUTF8 ("GNISTA: eko på ") + laneU8 (l) + " " + juce::String (juce::roundToInt (v * 100)) + " %";
            }
            case 3: // nytt kit
            {
                const int k = 1 + r.nextInt (kNumKits);
                setParam ("kit", (float) k);
                refreshSounds();
                return juce::String::fromUTF8 ("GNISTA: kit ") + currentKitName();
            }
            case 4: // KAOS
            {
                const float v = 0.15f + r.nextFloat() * 0.7f;
                setParam ("kaos", v);
                return juce::String::fromUTF8 ("GNISTA: KAOS ") + juce::String (juce::roundToInt (v * 100)) + " %";
            }
            case 5: // SKEV eller KROSS
            {
                const bool skev = r.nextBool();
                const float v = r.nextFloat() < 0.3f ? 0.0f : r.nextFloat() * 0.5f;
                setParam (skev ? "skev" : "kross", v);
                return juce::String::fromUTF8 ("GNISTA: ") + (skev ? "SKEV " : "KROSS ") + juce::String (juce::roundToInt (v * 100)) + " %";
            }
            case 6: // vrid en bana som är igång
            {
                for (int tries = 0; tries < 8; ++tries)
                {
                    const int k = r.nextInt (kBanor);
                    const juce::String id = "b" + juce::String (k + 1);
                    if ((int) apvts.getRawParameterValue (id + "mal")->load() == BOff) continue;
                    const int steps = (int) apvts.getRawParameterValue (id + "steg")->load();
                    setParam ((id + "rot").toRawUTF8(), (float) r.nextInt (juce::jmax (1, steps)));
                    setParam ((id + "slag").toRawUTF8(), (float) (1 + r.nextInt (juce::jmax (1, steps / 2))));
                    return juce::String::fromUTF8 ("GNISTA: bana ") + juce::String (k + 1) + juce::String::fromUTF8 (" fick ny rytm");
                }
                break;
            }
            default: // SVÄNG
            {
                const float v = r.nextFloat() * 0.35f;
                setParam ("svang", v);
                return juce::String::fromUTF8 ("GNISTA: SVÄNG ") + juce::String (juce::roundToInt (v * 100)) + " %";
            }
        }
    }
    return juce::String::fromUTF8 ("GNISTA: inget att ändra just nu.");
}

juce::String KolvProcessor::similarIdea()
{
    if (isDemo) return juce::String::fromUTF8 ("Finns i fullversionen");
    if (ideas.empty()) pushIdea (captureIdea());
    else ideas[(size_t) ideaPos] = captureIdea();

    Idea i = captureIdea();
    // Lås stilen och kitet som spelar nu, så att bara mönstret byts
    const int st = buildSettings().resolvedStyle();
    if (i.stil == 0 && st < kNumStyles) i.stil = st + 1;
    if (i.kit == 0 && kitNow >= 0) i.kit = kitNow + 1;
    i.seed = 1 + juce::Random::getSystemRandom().nextInt (9999);
    applyIdea (i);
    pushIdea (i);
    return describeIdea();
}

// ======================= PROVA =======================
juce::String KolvProcessor::startTrial()
{
    if (isDemo) return juce::String::fromUTF8 ("Finns i fullversionen");
    if (trial) return flipTrial();
    trialA = captureIdea();
    Idea b = trialA;
    auto& r = juce::Random::getSystemRandom();
    const int st = buildSettings().resolvedStyle();
    if (b.stil == 0 && st < kNumStyles) b.stil = st + 1;
    if (b.kit == 0 && kitNow >= 0) b.kit = kitNow + 1;
    // varianten: nytt mönster, ofta ny sväng, ibland ett nytt ljud på ett spår
    b.seed = 1 + r.nextInt (9999);
    if (r.nextFloat() < 0.6f) b.svang = juce::jlimit (0.0f, 0.6f, b.svang + (r.nextFloat() - 0.4f) * 0.25f);
    if (r.nextFloat() < 0.5f)
    {
        const int l = 1 + r.nextInt (kLanes - 1);
        auto pool = shufflePool (l);
        if (pool.size() > 0) b.src[(size_t) l] = pool[r.nextInt (pool.size())];
    }
    trial = true;
    morph = 1.0f;
    applyIdea (b);
    if (r.nextFloat() < 0.35f) randomizeBanor();   // ibland även nya banor (de morfas mjukt)
    trialB = captureIdea();
    return juce::String::fromUTF8 ("PROVA: du hör B. A/B växlar, MORF glider mellan dem, ✓ behåller, ✕ går tillbaka.");
}

juce::String KolvProcessor::flipTrial()
{
    if (! trial) return {};
    setMorph (morph >= 0.5f ? 0.0f : 1.0f);
    return morph < 0.5f ? juce::String::fromUTF8 ("A: som det var") : juce::String::fromUTF8 ("B: varianten");
}

juce::String KolvProcessor::keepTrial()
{
    if (! trial) return {};
    trial = false;
    const auto now = captureIdea();
    if (ideas.empty()) pushIdea (trialA);
    else ideas[(size_t) ideaPos] = trialA;
    pushIdea (now);
    return juce::String::fromUTF8 ("Behållen. Den förra finns kvar bakom pilen.");
}

juce::String KolvProcessor::revertTrial()
{
    if (! trial) return {};
    trial = false;
    morph = 0.0f;
    applyIdea (trialA);
    return juce::String::fromUTF8 ("Tillbaka till A.");
}

// MORF: rattarna glider, ljuden byts spår för spår, mönstret och stilen byter vid mitten
void KolvProcessor::setMorph (float x)
{
    if (! trial) return;
    x = juce::jlimit (0.0f, 1.0f, x);
    const bool crossedMid = (x >= 0.5f) != (morph >= 0.5f);
    morph = x;
    const auto& A = trialA;
    const auto& B = trialB;
    const auto& pick = x >= 0.5f ? B : A;
    if (crossedMid || x == 0.0f || x == 1.0f)
    {
        setParam ("seed", (float) pick.seed);
        setParam ("stil", (float) pick.stil);
        setParam ("kit", (float) pick.kit);
        setParam ("rot", (float) pick.rot);
    }
    setParam ("svang", A.svang + (B.svang - A.svang) * x);
    bool srcChanged = false;
    for (int l = 0; l < kLanes; ++l)
    {
        const auto& want = x > ((float) l + 0.5f) / (float) kLanes ? B.src[(size_t) l] : A.src[(size_t) l];
        if (source[(size_t) l] != want) { source[(size_t) l] = want; srcChanged = true; }
    }
    for (size_t k = 0; k < A.extra.size() && k < B.extra.size(); ++k)
    {
        const auto& id = A.extra[k].first;
        auto* prm = apvts.getParameter (id);
        const float a = A.extra[k].second, b = B.extra[k].second;
        if (a == b || prm == nullptr) continue;
        const bool smooth = dynamic_cast<juce::AudioParameterFloat*> (prm) != nullptr;
        setParam (id.toRawUTF8(), smooth ? a + (b - a) * x : (x >= 0.5f ? b : a));
    }
    if (srcChanged || crossedMid) refreshSounds();
}

juce::String KolvProcessor::stepIdea (int dir)
{
    if (ideas.empty()) return juce::String::fromUTF8 ("Inga idéer än. Tryck NY IDÉ.");
    ideas[(size_t) ideaPos] = captureIdea();
    const int n = (int) ideas.size();
    const int next = isDemo ? (ideaPos + dir + n) % n                 // demon går runt bland sina låtar
                            : juce::jlimit (0, n - 1, ideaPos + dir);
    if (next == ideaPos) return describeIdea();
    ideaPos = next;
    applyIdea (ideas[(size_t) ideaPos]);
   #if KOLV_DEMO
    captureDemoLocks();
   #endif
    return describeIdea();
}

#if KOLV_DEMO
// ======================= DEMO =======================
// Fem färdiga låtar. Byggs med fast slump, så att demon låter likadant varje gång.
void KolvProcessor::setupDemo()
{
    static const int   seeds[kDemoSongs] = { 126, 303, 909, 1990, 4711 };
    static const int   roots[kDemoSongs] = { 7, 9, 5, 2, 0 };   // G, A, F, D, C
    static const float svang[kDemoSongs] = { 0.15f, 0.22f, 0.08f, 0.30f, 0.18f };

    setParam ("midiUt", 0.0f);
    juce::Random fixed (0x4b4f4c56);
    rngOverride = &fixed;
    ideas.clear();
    for (int d = 0; d < kDemoSongs; ++d)
    {
        Idea i = captureIdea();
        i.seed = seeds[d]; i.stil = 0; i.kit = 0; i.rot = roots[d]; i.svang = svang[d];
        for (auto& x : i.src) x = {};
        applyIdea (i);
        randomizeBanor();
        setParam ("skev", 0.0f);
        setParam ("kross", 0.0f);
        ideas.push_back (captureIdea());
    }
    rngOverride = nullptr;
    ideaPos = 0;
    applyIdea (ideas[0]);
    captureDemoLocks();
}

void KolvProcessor::captureDemoLocks()
{
    juce::StringArray ids { "seed", "kit", "rot", "fras", "langd", "pump", "midiUt", "kanaler", "evighet", "stilVandring", "tonVandring",
                            "skev", "ekoTid", "ekoFb", "ekoTon", "ekoNiv" };
    const char* suf[8] = { "mal", "spar", "steg", "slag", "rot", "takt", "djup", "decay" };
    for (int k = 0; k < kBanor; ++k) for (auto* x : suf) ids.add ("b" + juce::String (k + 1) + x);
    for (int l = 0; l < kLanes; ++l) ids.add ("tat" + juce::String (l));
    demoLocked.clear();
    for (const auto& id : ids)
        if (auto* v = apvts.getRawParameterValue (id))
            demoLocked.push_back ({ id, id == "midiUt" ? 0.0f : v->load() });
}

// Körs tio gånger i sekunden: låsta parametrar (även automation från DAW:en) går tillbaka
void KolvProcessor::enforceDemo()
{
    for (const auto& [id, v] : demoLocked)
        if (auto* raw = apvts.getRawParameterValue (id); raw != nullptr && std::abs (raw->load() - v) > 1.0e-4f)
            setParam (id.toRawUTF8(), v);
    if ((int) pStil->load() > kNumStyles) setParam ("stil", 0.0f); // LÄRD finns bara i fullversionen
    bool sourcesChanged = false;
    for (auto& x : source) if (x.isNotEmpty()) { x = {}; sourcesChanged = true; }
    if (sourcesChanged) refreshSounds();
}
#endif

juce::AudioProcessorEditor* KolvProcessor::createEditor() { return new KolvEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KolvProcessor(); }

// ---- GROOVE (GLAPP + TOMRUM)
void KolvProcessor::readGroove (kolv::Sequencer::Groove& g)
{
    if (pLuft == nullptr)   // första gången (ljudtråden ska inte bygga strängar varje block)
    {
        for (int i = 0; i < kolv::kLanes; ++i) pDrag[(size_t) i] = apvts.getRawParameterValue ("drag" + juce::String (i));
        pOtakt = apvts.getRawParameterValue ("otakt"); pTroghet = apvts.getRawParameterValue ("troghet"); pGrBana = apvts.getRawParameterValue ("bana");
        pLuft = apvts.getRawParameterValue ("luft");
    }
    for (int i = 0; i < kolv::kLanes; ++i) g.dragMs[i] = pDrag[(size_t) i]->load();
    g.luft = pLuft->load(); g.otakt = pOtakt->load(); g.troghet = pTroghet->load(); g.bana = pGrBana->load();
}

// sex färdiga gung: { drag KICK, HAT, CLICK, PERC, BAS, STAB, luft, otakt, tröghet, bana }
const std::vector<KolvProcessor::Gung>& KolvProcessor::gungMallar()
{
    static const std::vector<Gung> g = {
        { "RAK",            "Rakt i rutnätet, som KOLV alltid lät",            { 0, 0, 0, 0, 0, 0 },        0.00f, 0.00f, 0.00f, 0.00f },
        { "KÖLNSKOLAN",     "Luft och små fel: hats sent, click före",         { 0, 8, -4, 5, 3, 10 },      0.40f, 0.55f, 0.15f, 0.10f },
        { "MIKROFUNK",      "Basen hänger efter, perc kliver före",            { 0, 4, 2, -6, 12, 6 },      0.15f, 0.30f, 0.50f, 0.20f },
        { "PERFEKT OTAKT",  "Samma fel på samma plats varje takt",             { 0, 3, -2, 2, 0, 4 },       0.10f, 1.00f, 0.00f, 0.00f },
        { "DRAGSPEL",       "Allt släpar, som en sampler med tung hand",       { 0, 14, 10, 12, 16, 20 },   0.05f, 0.20f, 0.60f, 0.30f },
        { "STUDIODUB",      "Mycket tomrum, timingen kretsar långsamt",        { 0, 6, 0, 8, 4, 18 },       0.60f, 0.40f, 0.20f, 0.70f },
    };
    return g;
}

void KolvProcessor::applyGung (int index)
{
    const auto& m = gungMallar();
    const auto& g = m[(size_t) juce::jlimit (0, (int) m.size() - 1, index)];
    for (int i = 0; i < kolv::kLanes; ++i) setParam (("drag" + juce::String (i)).toRawUTF8(), g.drag[i]);
    setParam ("luft", g.luft); setParam ("otakt", g.otakt); setParam ("troghet", g.troghet); setParam ("bana", g.bana);
}

void KolvProcessor::setUserSteps (int lane, uint32_t m)
{
    if (lane < 0 || lane >= kLanes) return;
    userSteps[(size_t) lane].store (m, std::memory_order_relaxed);
    apvts.state.setProperty ("steg" + juce::String (lane), (juce::int64) m, nullptr);
}
