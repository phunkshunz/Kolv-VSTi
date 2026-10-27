#include "PluginProcessor.h"
#include "PluginEditor.h"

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
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout KolvProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    auto pct = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (juce::roundToInt (v * 100)) + "%"; });

    l.add (std::make_unique<AudioParameterInt> (ParameterID { "seed", 1 }, "SEED", 1, 9999, 126));
    StringArray stilar { "AUTO (SEED)" };
    for (int i = 0; i < kNumStyles; ++i) stilar.add (String::fromUTF8 (kStyles[i].name));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "stil", 1 }, "STIL", stilar, 0));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "kaos", 1 }, "KAOS", NormalisableRange<float> (0.0f, 1.0f), 0.35f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fras", 1 }, "FRAS", kFras, 1));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "langd", 1 }, String::fromUTF8 ("LÄNGD"), kLangd, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "energiAuto", 1 }, "ENERGI AUTO", true));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "energi", 1 }, "ENERGI", NormalisableRange<float> (0.0f, 1.0f), 0.6f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "svang", 1 }, String::fromUTF8 ("SVÄNG"), NormalisableRange<float> (0.0f, 1.0f), 0.15f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pump", 1 }, "PUMP", NormalisableRange<float> (0.0f, 1.0f), 0.55f, pct));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "rot", 1 }, "ROT", kRot, 7));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "volym", 1 }, "VOLYM", NormalisableRange<float> (0.0f, 1.0f), 0.75f, pct));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "tempo", 1 }, "TEMPO", NormalisableRange<float> (80.0f, 160.0f, 0.1f), 126.0f,
                                                  AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " BPM"; })));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "spela", 1 }, "SPELA", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "midiUt", 1 }, "MIDI UT", true));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "kanaler", 1 }, "MIDI-KANALER",
                                                   StringArray { String::fromUTF8 ("GM (trummor 10)"), String::fromUTF8 ("ETT PER SPÅR") }, 1));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "evighet", 1 }, "EVIGHET", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "stilVandring", 1 }, "STILVANDRING", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "tonVandring", 1 }, "TONVANDRING", true));

    for (int i = 0; i < kLanes; ++i)
    {
        const String nm = String::fromUTF8 (laneName (i));
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { laneId ("lvl", i), 1 }, nm + " NIV", NormalisableRange<float> (0.0f, 1.5f), 1.0f, pct));
        l.add (std::make_unique<AudioParameterBool> (ParameterID { laneId ("las", i), 1 }, nm + String::fromUTF8 (" LÅS"), false));
    }
    return l;
}

KolvProcessor::KolvProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "KOLV", createLayout())
{
    pSeed = apvts.getRawParameterValue ("seed");
    pStil = apvts.getRawParameterValue ("stil");
    pKaos = apvts.getRawParameterValue ("kaos");
    pFras = apvts.getRawParameterValue ("fras");
    pLangd = apvts.getRawParameterValue ("langd");
    pEnergiAuto = apvts.getRawParameterValue ("energiAuto");
    pEnergi = apvts.getRawParameterValue ("energi");
    pSvang = apvts.getRawParameterValue ("svang");
    pPump = apvts.getRawParameterValue ("pump");
    pRot = apvts.getRawParameterValue ("rot");
    pVolym = apvts.getRawParameterValue ("volym");
    pTempo = apvts.getRawParameterValue ("tempo");
    pSpela = apvts.getRawParameterValue ("spela");
    pMidiUt = apvts.getRawParameterValue ("midiUt");
    pKanaler = apvts.getRawParameterValue ("kanaler");
    pEvighet = apvts.getRawParameterValue ("evighet");
    pStilVandring = apvts.getRawParameterValue ("stilVandring");
    pTonVandring = apvts.getRawParameterValue ("tonVandring");
    for (int i = 0; i < kLanes; ++i)
    {
        pLevel[(size_t) i] = apvts.getRawParameterValue (laneId ("lvl", i));
        pLock[(size_t) i] = apvts.getRawParameterValue (laneId ("las", i));
    }
}

bool KolvProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void KolvProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate > 0 ? sampleRate : 44100.0;
    rack.prepare (sr, kChunk);
    lastBpm = -1.0;
    numPending = 0;
    wasPlaying = false;
    seq.invalidate();
}

void KolvProcessor::readSettings()
{
    Settings s;
    s.seed = (uint32_t) juce::jlimit (1, 9999, (int) pSeed->load());
    s.style = juce::jlimit (0, kNumStyles, (int) pStil->load()) - 1; // 0 = AUTO
    s.kaos = pKaos->load();
    s.phraseBars = kFrasVal[juce::jlimit (0, 3, (int) pFras->load())];
    s.songBars = kLangdVal[juce::jlimit (0, 4, (int) pLangd->load())];
    s.energyAuto = pEnergiAuto->load() > 0.5f;
    s.energyManual = pEnergi->load();
    s.eternity = pEvighet->load() > 0.5f;
    s.styleWander = pStilVandring->load() > 0.5f;
    s.keyWander = pTonVandring->load() > 0.5f;
    for (int i = 0; i < kLanes; ++i) s.locked[i] = pLock[(size_t) i]->load() > 0.5f;

    if (! settingsInit || ! s.sameStructure (lastSettings))
        seq.invalidate();
    lastSettings = s;
    settingsInit = true;
    seq.settings = s;
    seq.swing = pSvang->load();

    const int rootParam = juce::jlimit (0, 11, (int) pRot->load());
    if (rootParam != lastRootParam) { heldRoot = -1; lastRootParam = rootParam; }
    seq.rootNote = heldRoot >= 0 ? heldRoot : 36 + rootParam; // G -> 43 (G1)

    for (int i = 0; i < kLanes; ++i) rack.level[(size_t) i] = pLevel[(size_t) i]->load();
    rack.pump = pPump->load();
    rack.master = pVolym->load() * 1.2f;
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
        {
            out.addEvent (juce::MidiMessage::noteOff (p.channel, p.note), allNow ? 0 : juce::jlimit (0, numSamples - 1, p.samplesLeft));
        }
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
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    if (numSamples <= 0) return;

    // MIDI in: en tangent sätter grundtonen (latchad tills ROT-ratten vrids)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) heldRoot = 36 + (m.getNoteNumber() % 12);
    }
    midi.clear();

    readSettings();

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

    const bool midiOut = pMidiUt->load() > 0.5f;
    if (! playing && wasPlaying)
        flushPending (midi, numSamples, true); // stopp: släpp alla toner (ljudsvansarna får ringa ut)
    wasPlaying = playing;

    if (std::abs (bpm - lastBpm) > 1.0e-3) { rack.setTempo (bpm); lastBpm = bpm; }

    auto* outL = buffer.getWritePointer (0);
    auto* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        Transport tp;
        tp.playing = playing;
        tp.ppq = ppq + start / sr * bpm / 60.0;
        tp.bpm = bpm;
        tp.sampleRate = sr;
        tp.numSamples = n;

        const int count = seq.process (tp, events);
        rack.applyMacros (seq.now());

        for (int i = 0; i < count; ++i)
        {
            live.flash[(size_t) events[i].lane].store (1.0f, std::memory_order_relaxed);
            if (midiOut) emitMidi (midi, events[i], start + events[i].offset);
        }

        rack.render (events, count, tmpL.data(), tmpR.data(), n);
        std::copy_n (tmpL.data(), n, outL + start);
        if (outR) std::copy_n (tmpR.data(), n, outR + start);
    }

    // not-av som inträffar i detta block (räknas från blockets början)
    if (midiOut) flushPending (midi, numSamples, false);
    else numPending = 0;

    live.playing.store (playing, std::memory_order_relaxed);
    live.root.store (seq.rootNote + seq.now().rootShift, std::memory_order_relaxed);
    publishLiveView ((long) std::floor ((ppq + numSamples / sr * bpm / 60.0) * 4.0));
}

void KolvProcessor::publishLiveView (long globalStep)
{
    const auto& st = seq.now();
    for (int l = 0; l < kLanes; ++l)
    {
        uint32_t mask = 0;
        const auto& g = st.lanes[l];
        for (int i = 0; i < g.length && i < 32; ++i)
            if (g.steps[i].on) mask |= (1u << i);
        live.mask[(size_t) l].store (mask, std::memory_order_relaxed);
        live.length[(size_t) l].store (g.length, std::memory_order_relaxed);
        live.active[(size_t) l].store (st.active[l], std::memory_order_relaxed);
    }
    live.globalStep.store (globalStep, std::memory_order_relaxed);
    live.bar.store (st.bar, std::memory_order_relaxed);
    live.phase.store ((int) st.phase, std::memory_order_relaxed);
    live.energy.store (st.energy, std::memory_order_relaxed);
    live.style.store (st.style, std::memory_order_relaxed);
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

void KolvProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void KolvProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* KolvProcessor::createEditor() { return new KolvEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new KolvProcessor(); }
