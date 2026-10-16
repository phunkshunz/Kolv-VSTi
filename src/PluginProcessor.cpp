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

    // RÖST
    f ("morph", u8 ("Vågform"), { 0.0f, 1.0f }, 0.0f, Unit::Morph);
    f ("oct", "Oktav", { -2.0f, 1.0f, 1.0f }, 0.0f, Unit::Oct);
    f ("osc2", "Osc 2", { 0.0f, 1.0f }, 0.0f);
    f ("osc2semi", "Osc 2 ton", { -12.0f, 12.0f, 1.0f }, 7.0f, Unit::Semi);
    f ("osc2fine", "Osc 2 fin", { 0.0f, 50.0f }, 7.0f, Unit::Cent);
    f ("sub", "Sub", { 0.0f, 1.0f }, 0.35f);
    // FILTER
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "filter", 1 }, "Filtertyp",
                                                         StringArray { "Ladder 24", "Acid 18", "Mjuk 12" }, 1));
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
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "loop", 1 }, "Spela", false));
    f ("bpm", "Internt tempo", { 60.0f, 200.0f, 0.1f }, 128.0f, Unit::Bpm);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "root", 1 }, "Grundton",
                                                         StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 9));
    f ("gate", "Gate", { 0.1f, 0.95f }, 0.55f);
    f ("swing", "Swing", { 0.0f, 1.0f }, 0.15f, Unit::Swing);

    // EUKLIDISKA BANOR
    struct LaneDef { int target, steps, hits; float depth, decay; };
    const LaneDef defs[kolv::kEuclid] = { { 1, 16, 5, 0.45f, 140.0f }, { 2, 13, 4, 0.35f, 260.0f },
                                           { 0, 7, 3, 0.5f, 120.0f }, { 0, 9, 2, 0.6f, 400.0f } };
    for (int l = 0; l < kolv::kEuclid; ++l)
    {
        const String n = "Bana " + String (l + 1) + " ";
        auto id = [l] (const char* x) { return KolvProcessor::laneId (l, x); };
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id ("tgt"), 1 }, n + u8 ("mål"),
                                                             StringArray { "Av", "Cutoff", "Resonans", "ROST", "Decay", "Accent" }, defs[l].target));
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
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pMorph = get ("morph"); pOct = get ("oct"); pOsc2 = get ("osc2"); pOsc2Semi = get ("osc2semi"); pOsc2Fine = get ("osc2fine");
    pSub = get ("sub"); pFilter = get ("filter"); pCut = get ("cut"); pReso = get ("reso"); pEnv = get ("env");
    pFDec = get ("fdec"); pAcc = get ("acc"); pKey = get ("key"); pFDrv = get ("fdrv"); pADec = get ("adec");
    pRel = get ("rel"); pGlide = get ("glide"); pOlja = get ("olja"); pRost = get ("rost"); pVol = get ("vol");
    pLoop = get ("loop"); pBpm = get ("bpm");
    pRoot = get ("root"); pGate = get ("gate"); pSwing = get ("swing");
    for (int l = 0; l < kolv::kEuclid; ++l)
    {
        auto lg = [&] (const char* x) { return get (laneId (l, x).toRawUTF8()); };
        lanePs[(size_t) l] = { lg ("tgt"), lg ("steps"), lg ("hits"), lg ("rot"), lg ("depth"), lg ("dec") };
    }
}

bool KolvProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

kolv::EngineParams KolvProcessor::readParams() const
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
    return p;
}

void KolvProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    mono.assign ((size_t) samplesPerBlock, 0.0f);
    engine.setParams (readParams());
    engine.prepare (sampleRate, samplesPerBlock);
    sequencer.reset();
    wasLooping = false;
    numHeldKeys = 0;
    transpose = 0;
    setLatencySamples (engine.getLatency());
}

void KolvProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0) return;
    if ((int) mono.size() < n)
    {
        // DAW:en skickade ett större block än utlovat: kör i bitar
        juce::AudioBuffer<float> part;
        for (int start = 0; start < n; start += (int) mono.size())
        {
            const int len = juce::jmin ((int) mono.size(), n - start);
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

    engine.setParams (readParams());

    // var står DAW:en?
    double bpm = pBpm->load(), ppq = -1.0;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (pos->getIsPlaying())
                if (auto q = pos->getPpqPosition()) ppq = *q;
        }

    const bool looping = pLoop->load() > 0.5f;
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
                  juce::roundToInt (lp.hits->load()), juce::roundToInt (lp.rot->load()) };
        lanes[l] = { eu[l].target, lp.depth->load(), lp.decay->load() };
    }
    engine.setLanes (lanes);

    // samla alla händelser (MIDI och PROVKÖR) och kör motorn fram till varje händelse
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
        // MIDI före blockets första steg först, så att transponeringen gäller direkt
        handleMidiUpTo (0);
        sequencer.process (n, sr, juce::jlimit (40.0, 300.0, bpm), ppq, audioPattern, eu,
                           36 + juce::roundToInt (pRoot->load()), transpose, pGate->load(), pSwing->load(),
                           [&] (int off, auto fn)
                           {
                               handleMidiUpTo (off - 1);
                               advanceTo (off);
                               fn (engine);
                           });
    }

    handleMidiUpTo (n);
    advanceTo (n);

    const float red = engine.audio (mono.data(), n);
    valveReduction.store (juce::jmax (red, valveReduction.load() * 0.9f));

    float peak = 0.0f;
    int sp = scopePos.load();
    for (int i = 0; i < n; ++i)
    {
        const float v = mono[(size_t) i];
        peak = juce::jmax (peak, std::abs (v));
        scope[(size_t) sp] = v;
        if (++sp >= kScope) sp = 0;
    }
    scopePos.store (sp);
    level.store (juce::jmax (peak, level.load() * 0.85f));

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, mono.data(), n);
}

//==============================================================================
void KolvProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("pattern", getPattern().toString(), nullptr);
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
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* KolvProcessor::createEditor() { return new KolvEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KolvProcessor(); }
