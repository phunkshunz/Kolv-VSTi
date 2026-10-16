#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::NormalisableRange<float> freqRange (float lo, float hi)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (std::sqrt (lo * hi));
    return r;
}

enum class Unit { Pct, Hz, Ms, MsHold, Db, Semi, Cent, Oct, Morph, Bpm, Int, Bipolar, Swing };

juce::String formatValue (Unit u, float v)
{
    using juce::String;
    switch (u)
    {
        case Unit::Pct:    return String (juce::roundToInt (v * 100.0f)) + " %";
        case Unit::Hz:     return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (juce::roundToInt (v)) + " Hz";
        case Unit::Ms:     return String (juce::roundToInt (v)) + " ms";
        case Unit::MsHold: return v >= 1999.0f ? u8 ("Håll") : String (juce::roundToInt (v)) + " ms";
        case Unit::Db:     return (v > 0 ? "+" : "") + String (v, 1) + " dB";
        case Unit::Semi:   { const int st = juce::roundToInt (v); return st == 0 ? String ("0 st") : (st > 0 ? "+" : "") + String (st) + " st"; }
        case Unit::Cent:   return String (juce::roundToInt (v)) + " c";
        case Unit::Oct:    { const int o = juce::roundToInt (v); return o == 0 ? String ("0") : (o > 0 ? "+" : "") + String (o); }
        case Unit::Morph:  return v < 0.02f ? u8 ("Såg") : (v > 0.98f ? String ("Fyrkant") : String (juce::roundToInt (v * 100.0f)) + " %");
        case Unit::Bpm:    return String (v, 1);
        case Unit::Int:    return String (juce::roundToInt (v));
        case Unit::Bipolar: return (v > 0.005f ? "+" : "") + String (juce::roundToInt (v * 100.0f)) + " %";
        case Unit::Swing:  return String (juce::roundToInt (50.0f + v * 16.5f)) + " %";
    }
    return String (v, 2);
}

const juce::StringArray kEchoTimes { "1/16", "1/8", "3/16", "1/8T", "5/16", "1/4", "3/8", "1/2" };
constexpr double kEchoBeats[] = { 0.25, 0.5, 0.75, 1.0 / 3.0, 1.25, 1.0, 1.5, 2.0 };

juce::StringArray rateNames()
{
    juce::StringArray s;
    for (int r = 0; r < kolv::kNumRates; ++r) s.add (kolv::rateName (r));
    return s;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto f = [&] (const String& id, const String& name, NormalisableRange<float> r, float def, Unit unit = Unit::Pct)
    {
        auto attrs = AudioParameterFloatAttributes()
                         .withStringFromValueFunction ([unit] (float v, int) { return formatValue (unit, v); })
                         .withValueFromStringFunction ([] (const String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); });
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, attrs));
    };
    auto c = [&] (const String& id, const String& name, const StringArray& choices, int def)
    { layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, choices, def)); };

    // RÖST
    f ("morph", u8 ("Vågform"), { 0.0f, 1.0f }, 0.0f, Unit::Morph);
    f ("oct", "Oktav", { -2.0f, 1.0f, 1.0f }, 0.0f, Unit::Oct);
    f ("osc2", "Osc 2", { 0.0f, 1.0f }, 0.0f);
    f ("osc2semi", "Osc 2 ton", { -12.0f, 12.0f, 1.0f }, 7.0f, Unit::Semi);
    f ("osc2fine", "Osc 2 fin", { 0.0f, 50.0f }, 7.0f, Unit::Cent);
    f ("sub", "Sub", { 0.0f, 1.0f }, 0.35f);
    // FILTER
    c ("filter", "Filtertyp", { "Ladder 24", "Acid 18", "Mjuk 12" }, 1);
    f ("cut", "Cutoff", freqRange (30.0f, 16000.0f), 420.0f, Unit::Hz);
    f ("reso", "Resonans", { 0.0f, 1.0f }, 0.55f);
    f ("env", "Env-mod", { 0.0f, 1.0f }, 0.55f);
    f ("fdec", "Filter-decay", freqRange (30.0f, 2500.0f), 300.0f, Unit::Ms);
    f ("acc", "Accent", { 0.0f, 1.0f }, 0.6f);
    f ("key", u8 ("Tangentföljning"), { 0.0f, 1.0f }, 0.4f);
    f ("fdrv", "Filterdriv", { 0.0f, 1.0f }, 0.3f);
    // KOLV (envelope och slide)
    f ("adec", "Amp-decay", freqRange (40.0f, 2000.0f), 2000.0f, Unit::MsHold);
    f ("rel", u8 ("Släpp"), freqRange (5.0f, 800.0f), 40.0f, Unit::Ms);
    f ("glide", "Glid", freqRange (10.0f, 400.0f), 70.0f, Unit::Ms);
    // MASKIN
    f ("olja", "OLJA", { 0.0f, 1.0f }, 0.25f);
    f ("rost", "ROST", { 0.0f, 1.0f }, 0.2f);
    f ("vol", "Volym", { -24.0f, 6.0f }, 0.0f, Unit::Db);
    // SEKVENSER
    // på från start: i en DAW spelar sekvensern när DAW:en spelar
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "loop", 1 }, "Sekvenser", true));
    f ("bpm", "Internt tempo", { 60.0f, 200.0f, 0.1f }, 128.0f, Unit::Bpm);
    c ("root", "Grundton", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 9);
    f ("gate", "Gate", { 0.1f, 0.95f }, 0.55f);
    f ("swing", "Swing", { 0.0f, 1.0f }, 0.15f, Unit::Swing);
    f ("glapp", "Glapp", { 0.0f, 1.0f }, 0.0f);
    // STÖK
    f ("veck", "VECK", { 0.0f, 1.0f }, 0.0f);
    f ("skev", "SKEV", { 0.0f, 1.0f }, 0.0f);
    f ("fm", "FM", { 0.0f, 1.0f }, 0.0f);
    f ("bits", "Kross bitar", { 0.0f, 1.0f }, 0.0f);
    f ("decim", "Kross decimering", { 0.0f, 1.0f }, 0.0f);
    // EKO
    c ("ekotid", "Eko-tid", kEchoTimes, 2);
    f ("ekofb", u8 ("Eko-återkoppling"), { 0.0f, 0.95f }, 0.55f);
    f ("ekoton", "Eko-ton", { 0.0f, 1.0f }, 0.45f);
    f ("ekowob", "Eko-wobble", { 0.0f, 1.0f }, 0.25f);
    f ("ekosend", u8 ("Eko-sändning"), { 0.0f, 1.0f }, 0.0f);
    f ("ekolvl", u8 ("Eko-nivå"), { 0.0f, 1.0f }, 0.6f);
    // SLAG
    f ("slag", "SLAG", { 0.0f, 1.0f }, 0.0f);
    f ("slagrel", u8 ("Slag-släpp"), freqRange (40.0f, 600.0f), 180.0f, Unit::Ms);

    // EUKLIDISKA BANOR
    struct LaneDef { int target, steps, hits, rate; float depth, decay; };
    const LaneDef defs[kolv::kEuclid] = {
        { kolv::LaneCutoff, 16, 5, 1, 0.45f, 140.0f }, { kolv::LaneReso, 13, 4, 1, 0.35f, 260.0f },
        { kolv::LaneOff, 7, 3, 1, 0.5f, 120.0f },      { kolv::LaneOff, 9, 2, 1, 0.6f, 400.0f },
        { kolv::LaneOff, 5, 2, 4, 0.4f, 90.0f },       { kolv::LaneOff, 11, 3, 0, 0.5f, 60.0f },
        { kolv::LaneOff, 12, 5, 7, 0.5f, 300.0f },     { kolv::LaneOff, 3, 1, 2, 0.5f, 200.0f } };
    for (int l = 0; l < kolv::kEuclid; ++l)
    {
        const String n = "Bana " + String (l + 1) + " ";
        auto id = [l] (const char* x) { return KolvProcessor::laneId (l, x); };
        c (id ("tgt"), n + u8 ("mål"), kolv::laneTargetNames(), defs[l].target);
        c (id ("rate"), n + "takt", rateNames(), defs[l].rate);
        f (id ("steps"), n + "steg", { 1.0f, 32.0f, 1.0f }, (float) defs[l].steps, Unit::Int);
        f (id ("hits"), n + "slag", { 0.0f, 32.0f, 1.0f }, (float) defs[l].hits, Unit::Int);
        f (id ("rot"), n + "rotation", { 0.0f, 31.0f, 1.0f }, 0.0f, Unit::Int);
        f (id ("depth"), n + "djup", { -1.0f, 1.0f }, defs[l].depth, Unit::Bipolar);
        f (id ("dec"), n + "decay", freqRange (10.0f, 1500.0f), defs[l].decay, Unit::Ms);
    }
    return layout;
}
} // namespace

//==============================================================================
KolvProcessor::KolvProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KOLV", createLayout())
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    pMorph = get ("morph"); pOct = get ("oct"); pOsc2 = get ("osc2"); pOsc2Semi = get ("osc2semi"); pOsc2Fine = get ("osc2fine");
    pSub = get ("sub"); pFilter = get ("filter"); pCut = get ("cut"); pReso = get ("reso"); pEnv = get ("env");
    pFDec = get ("fdec"); pAcc = get ("acc"); pKey = get ("key"); pFDrv = get ("fdrv"); pADec = get ("adec");
    pRel = get ("rel"); pGlide = get ("glide"); pOlja = get ("olja"); pRost = get ("rost"); pVol = get ("vol");
    pLoop = get ("loop"); pBpm = get ("bpm");
    pRoot = get ("root"); pGate = get ("gate"); pSwing = get ("swing"); pGlapp = get ("glapp");
    pVeck = get ("veck"); pSkev = get ("skev"); pFm = get ("fm"); pBits = get ("bits"); pDecim = get ("decim");
    pEkoTid = get ("ekotid"); pEkoFb = get ("ekofb"); pEkoTon = get ("ekoton"); pEkoWob = get ("ekowob");
    pEkoSend = get ("ekosend"); pEkoLvl = get ("ekolvl");
    pSlag = get ("slag"); pSlagRel = get ("slagrel");
    for (int l = 0; l < kolv::kEuclid; ++l)
    {
        auto lg = [&] (const char* x) { return get (laneId (l, x)); };
        lanePs[(size_t) l] = { lg ("tgt"), lg ("steps"), lg ("hits"), lg ("rot"), lg ("depth"), lg ("dec"), lg ("rate") };
    }
}

bool KolvProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

kolv::EngineParams KolvProcessor::readParams (double bpm) const
{
    kolv::EngineParams p;
    p.morph = pMorph->load();
    p.octave = juce::roundToInt (pOct->load());
    p.osc2Level = pOsc2->load();
    p.osc2Semi = std::round (pOsc2Semi->load());
    p.osc2Fine = pOsc2Fine->load();
    p.subLevel = pSub->load();
    p.filterMode = juce::roundToInt (pFilter->load());
    p.cutoff = pCut->load();
    p.reso = pReso->load();
    p.envMod = pEnv->load();
    p.fDecayMs = pFDec->load();
    p.accent = pAcc->load();
    p.keytrack = pKey->load();
    p.fDrive = pFDrv->load();
    p.aDecayMs = pADec->load();
    p.releaseMs = pRel->load();
    p.glideMs = pGlide->load();
    p.olja = pOlja->load();
    p.rost = pRost->load();
    p.volumeDb = pVol->load();
    p.veck = pVeck->load();
    p.skev = pSkev->load();
    p.fm = pFm->load();
    p.bits = pBits->load();
    p.decim = pDecim->load();
    const int et = juce::jlimit (0, kEchoTimes.size() - 1, juce::roundToInt (pEkoTid->load()));
    p.echoSec = (float) (kEchoBeats[et] * 60.0 / juce::jlimit (40.0, 300.0, bpm));
    p.echoFb = pEkoFb->load();
    p.echoTone = pEkoTon->load();
    p.echoWobble = pEkoWob->load();
    p.echoSend = pEkoSend->load();
    p.echoLevel = pEkoLvl->load();
    return p;
}

void KolvProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    engine.setParams (readParams (pBpm->load()));
    engine.prepare (sampleRate, samplesPerBlock);
    valve.prepare (sampleRate);
    sequencer.reset();
    wasLooping = false;
    numHeldKeys = 0;
    transpose = 0;
    pumpEnv = 0.0f;
    lastBeat = -1.0;
    setLatencySamples (engine.getLatency() + valve.getLatency());
}

void KolvProcessor::loadPreset (int index)
{
    const auto& list = kolv::factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) list.size())) return;
    const auto& pr = list[(size_t) index];
    pushUndo(); // ÅNGRA tar dig tillbaka till ljudet innan

    // allt utom sekvenser-knappen och tempot nollställs först, så att inget blir kvar från förra ljudet
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            const auto id = rp->getParameterID();
            if (id == "loop" || id == "bpm") continue;
            rp->setValueNotifyingHost (rp->getDefaultValue());
        }
    for (const auto& [id, value] : pr.params)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    if (auto* v = apvts.getParameter ("vol"))
        v->setValueNotifyingHost (v->convertTo0to1 (kolv::presetTrimDb (index)));

    const auto pat = pr.pattern;
    editPattern ([&pat] (kolv::SeqPattern& x) { x = pat; });
    currentPreset.store (index);
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void KolvProcessor::pushUndo()
{
    juce::MemoryBlock mb;
    getStateInformation (mb);
    undoStack.push_back (std::move (mb));
    while (undoStack.size() > 30) undoStack.pop_front();
}

bool KolvProcessor::undo()
{
    if (undoStack.empty()) return false;
    const auto mb = undoStack.back();
    undoStack.pop_back();
    setStateInformation (mb.getData(), (int) mb.getSize());
    diceCount.fetch_add (1);
    return true;
}

void KolvProcessor::applyParams (const std::vector<std::pair<juce::String, float>>& params, const juce::StringArray& only)
{
    for (const auto& [id, value] : params)
        if (only.isEmpty() || only.contains (id))
            if (auto* rp = apvts.getParameter (id))
                rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

void KolvProcessor::dice (int what, int index)
{
    pushUndo();
    if (diceCount.load() == 0) diceRng.setSeedRandomly();
    auto& r = diceRng;

    // håll dig oftast i samma grupp som ljudet du har, ibland något helt annat
    const int cur = currentPreset.load();
    const int groups = kolv::numPresetGroups();
    int group = (cur >= 0 && r.nextFloat() < 0.6f) ? cur / 10 : r.nextInt (groups);
    if (what == DiceAll && r.nextFloat() < 0.5f) group = r.nextInt (groups);
    const auto cand = kolv::randomPreset (group, r);

    switch (what)
    {
        case DiceAll:
        {
            for (auto* prm : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                {
                    const auto id = rp->getParameterID();
                    if (id == "loop" || id == "bpm" || id == "vol") continue;
                    rp->setValueNotifyingHost (rp->getDefaultValue());
                }
            applyParams (cand.params, {});
            // volym: gruppens snitt, så att ett slumpat ljud ligger på rätt nivå
            float trim = 0.0f;
            for (int i = 0; i < 10; ++i) trim += kolv::presetTrimDb (group * 10 + i);
            if (auto* v = apvts.getParameter ("vol")) v->setValueNotifyingHost (v->convertTo0to1 (trim / 10.0f));
            const auto pat = cand.pattern;
            editPattern ([&pat] (kolv::SeqPattern& x) { x = pat; });
            currentPreset.store (-1);
            break;
        }
        case DiceVoice:   applyParams (cand.params, { "morph", "oct", "osc2", "osc2semi", "osc2fine", "sub" }); break;
        case DiceFilter:  applyParams (cand.params, { "filter", "cut", "reso", "env", "fdec", "acc", "key", "fdrv" }); break;
        case DiceKolv:    applyParams (cand.params, { "adec", "rel", "glide" }); break;
        case DiceMachine: applyParams (cand.params, { "olja", "rost" }); break;
        case DiceFold:
        {
            // SKEV-panelen: alltid något som hörs
            auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
            set ("veck", r.nextFloat() * 0.6f); set ("skev", r.nextFloat() * 0.7f); set ("fm", r.nextFloat() < 0.5f ? r.nextFloat() * 0.6f : 0.0f);
            break;
        }
        case DiceCrush:
        {
            auto set = [this] (const char* id, float v) { if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
            set ("bits", 0.2f + r.nextFloat() * 0.6f); set ("decim", r.nextFloat() * 0.7f);
            break;
        }
        case DiceEcho:
        {
            applyParams (cand.params, { "ekotid", "ekofb", "ekoton", "ekowob" });
            if (auto* p = apvts.getParameter ("ekosend")) p->setValueNotifyingHost (p->convertTo0to1 (0.15f + r.nextFloat() * 0.45f));
            break;
        }
        case DiceSlag:
        {
            if (auto* p = apvts.getParameter ("slag")) p->setValueNotifyingHost (p->convertTo0to1 (0.2f + r.nextFloat() * 0.6f));
            applyParams (cand.params, { "slagrel" });
            break;
        }
        case DicePattern:
        {
            applyParams (cand.params, { "gate", "swing", "glapp" });
            const auto pat = cand.pattern;
            editPattern ([&pat] (kolv::SeqPattern& x) { x = pat; });
            break;
        }
        case DiceRow:
        {
            const int row = juce::jlimit (0, kolv::kRows - 1, index);
            const auto src = cand.pattern;
            editPattern ([&src, row] (kolv::SeqPattern& x)
            {
                const auto rr = (size_t) row;
                x.len[rr] = src.len[rr]; x.rate[rr] = src.rate[rr]; x.dir[rr] = src.dir[rr];
                switch (row)
                {
                    case kolv::RowNote:    x.on = src.on; x.semi = src.semi; break;
                    case kolv::RowAccent:  x.accent = src.accent; break;
                    case kolv::RowSlide:   x.slide = src.slide; break;
                    case kolv::RowLock:    x.lock = src.lock; break;
                    case kolv::RowChance:  x.chance = src.chance; break;
                    case kolv::RowRatchet: x.ratchet = src.ratchet; break;
                    default: break;
                }
            });
            break;
        }
        case DiceLane:
        {
            const int l = juce::jlimit (0, kolv::kEuclid - 1, index);
            auto set = [this, l] (const char* name, float v) { if (auto* p = apvts.getParameter (laneId (l, name))) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
            static const int targets[] = { 1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 };
            static const int steps[] = { 16, 13, 11, 9, 7, 5, 12, 10, 15, 3, 8, 6 };
            static const int rates[] = { 1, 1, 1, 2, 0, 4, 5, 6, 7, 8 };
            const int target = targets[r.nextInt (12)];
            const int st = steps[r.nextInt (12)];
            set ("tgt", (float) target);
            set ("rate", (float) rates[r.nextInt (10)]);
            set ("steps", (float) st);
            set ("hits", (float) (1 + r.nextInt (juce::jmax (1, st / 2 + 1))));
            set ("rot", (float) r.nextInt (st));
            float depth = 0.25f + r.nextFloat() * 0.5f;
            if ((target == 1 || target == 6) && r.nextBool()) depth = -depth;
            set ("depth", depth);
            set ("dec", 40.0f * std::pow (12.0f, r.nextFloat()));
            break;
        }
        default: break;
    }
    diceCount.fetch_add (1);
}

void KolvProcessor::applyEvent (const kolv::SeqEvent& e)
{
    switch (e.kind)
    {
        case kolv::SeqEvent::NoteOn:  engine.trigger (e.note, e.accent, e.tie, e.accent ? 1.0f : 0.8f, e.lock); break;
        case kolv::SeqEvent::NoteOff: engine.release(); break;
        case kolv::SeqEvent::LaneHit: engine.laneHit (e.lane); break;
    }
}

void KolvProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() < 2) { buffer.clear(); return; }
    const int maxN = getBlockSize() > 0 ? getBlockSize() : n;
    if (n > maxN)
    {
        // DAW:en skickade ett större block än utlovat: kör i bitar
        juce::AudioBuffer<float> part;
        for (int start = 0; start < n; start += maxN)
        {
            const int len = juce::jmin (maxN, n - start);
            part.setDataToReferTo (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, len);
            juce::MidiBuffer sub;
            for (const auto m : midi)
                if (m.samplePosition >= start && m.samplePosition < start + len)
                    sub.addEvent (m.getMessage(), m.samplePosition - start);
            processBlock (part, sub);
        }
        midi.clear();
        return;
    }

    // var står DAW:en?
    double bpm = pBpm->load(), ppq = -1.0;
    bool hostPlaying = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            hostPlaying = pos->getIsPlaying();
            if (hostPlaying)
                if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    bpm = juce::jlimit (40.0, 300.0, bpm);

    engine.setParams (readParams (bpm));

    // I en DAW: sekvensern startar och stoppar med DAW:ens play/stopp (Bitwig), ingen egen knapp.
    // I den fristående appen: SPELA startar och stoppar.
    const bool looping = followsHost() ? hostPlaying : pLoop->load() > 0.5f;
    if (wasLooping && ! looping) engine.allNotesOff();
    if (looping && ! wasLooping && ppq < 0.0) sequencer.reset();
    wasLooping = looping;
    running.store (looping);

    {
        const juce::SpinLock::ScopedTryLockType sl (patternLock);
        if (sl.isLocked()) audioPattern = pattern;
    }

    std::array<kolv::EuclidSettings, kolv::kEuclid> eu {};
    std::array<kolv::Engine::Lane, kolv::kEuclid> lanes {};
    for (size_t l = 0; l < (size_t) kolv::kEuclid; ++l)
    {
        const auto& lp = lanePs[l];
        eu[l] = { juce::roundToInt (lp.target->load()), juce::roundToInt (lp.steps->load()),
                  juce::roundToInt (lp.hits->load()), juce::roundToInt (lp.rot->load()), juce::roundToInt (lp.rate->load()) };
        lanes[l] = { eu[l].target, lp.depth->load(), lp.decay->load() };
    }
    engine.setLanes (lanes);

    // takt-position vid blockets början (för SLAG)
    const double beatStart = ppq >= 0.0 ? ppq : sequencer.position() / 4.0;

    int cursor = 0;
    auto advanceTo = [&] (int pos)
    {
        pos = juce::jlimit (cursor, n, pos);
        if (pos > cursor) { engine.control (cursor, pos); cursor = pos; }
    };

    auto midiIt = midi.cbegin();
    auto handleMidiUpTo = [&] (int pos)
    {
        for (; midiIt != midi.cend() && (*midiIt).samplePosition <= pos; ++midiIt)
        {
            const auto meta = *midiIt;
            const auto m = meta.getMessage();
            advanceTo (meta.samplePosition);
            if (looping)
            {
                // när sekvensern går transponerar tangenterna hela mönstret (C3 = ingen ändring)
                if (m.isNoteOn())
                {
                    if (numHeldKeys < (int) heldKeys.size()) heldKeys[(size_t) numHeldKeys++] = m.getNoteNumber();
                    transpose = m.getNoteNumber() - 60;
                }
                else if (m.isNoteOff())
                {
                    int w = 0;
                    for (int r = 0; r < numHeldKeys; ++r) if (heldKeys[(size_t) r] != m.getNoteNumber()) heldKeys[(size_t) w++] = heldKeys[(size_t) r];
                    numHeldKeys = w;
                    transpose = numHeldKeys > 0 ? heldKeys[(size_t) numHeldKeys - 1] - 60 : 0;
                }
            }
            else if (m.isNoteOn()) engine.midiNoteOn (m.getNoteNumber(), m.getFloatVelocity());
            else if (m.isNoteOff()) engine.midiNoteOff (m.getNoteNumber());
            else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
        }
    };

    if (looping)
    {
        handleMidiUpTo (0); // transponeringen gäller direkt
        const int count = sequencer.process (n, sr, bpm, ppq, audioPattern, eu,
                                             36 + juce::roundToInt (pRoot->load()), transpose,
                                             pGate->load(), pSwing->load(), pGlapp->load(), events);
        for (int i = 0; i < count; ++i)
        {
            const auto& e = events[(size_t) i];
            handleMidiUpTo (e.offset - 1);
            advanceTo (e.offset);
            applyEvent (e);
        }
    }

    handleMidiUpTo (n);
    advanceTo (n);

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);
    engine.audio (L, R, n);

    // SLAG: pumpar ner ljudet på varje fjärdedel, som en sidechain från en kick
    const float slag = pSlag->load();
    if (slag > 0.001f)
    {
        const double beatsPerSample = bpm / 60.0 / sr;
        const float relCoef = std::exp (-1.0f / (pSlagRel->load() * 0.001f * (float) sr * 0.35f));
        for (int i = 0; i < n; ++i)
        {
            const double beat = beatStart + i * beatsPerSample;
            if ((long) std::floor (beat) != (long) std::floor (lastBeat) || lastBeat < 0.0) pumpEnv = 1.0f;
            lastBeat = beat;
            const float g = 1.0f - slag * 0.9f * pumpEnv;
            L[i] *= g; R[i] *= g;
            pumpEnv *= relCoef;
        }
    }
    else lastBeat = -1.0;

    const float red = valve.process (L, R, n);
    valveReduction.store (juce::jmax (red, valveReduction.load() * 0.9f));

    float peak = 0.0f;
    int sp = scopePos.load();
    for (int i = 0; i < n; ++i)
    {
        const float v = 0.5f * (L[i] + R[i]);
        peak = juce::jmax (peak, std::abs (L[i]), std::abs (R[i]));
        scope[(size_t) sp] = v;
        if (++sp >= kScope) sp = 0;
    }
    scopePos.store (sp);
    level.store (juce::jmax (peak, level.load() * 0.85f));
}

//==============================================================================
void KolvProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pattern", getPattern().toString(), nullptr);
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void KolvProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            if (tree.hasProperty ("pattern"))
            {
                const auto p = kolv::SeqPattern::fromString (tree["pattern"].toString());
                editPattern ([&p] (kolv::SeqPattern& x) { x = p; });
            }
            currentPreset.store (tree.hasProperty ("preset") ? (int) tree["preset"] : -1);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* KolvProcessor::createEditor() { return new KolvEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KolvProcessor(); }
