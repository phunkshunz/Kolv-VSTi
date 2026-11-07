// KOLV plugintest: spelar som en värd och mäter ljudet
#include "PluginProcessor.h"
#include <cstdio>
struct Host : juce::AudioPlayHead
{
    double bpm = 126, ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setIsPlaying (playing); p.setPpqPosition (ppq); return p; }
};
int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    KolvProcessor p; Host h; p.setPlayHead (&h);
    // som Bitwig: slå på ALLA utgångar
    auto layout = p.getBusesLayout();
    for (int b = 1; b < layout.outputBuses.size(); ++b) layout.outputBuses.getReference (b) = juce::AudioChannelSet::stereo();
    const bool ok = p.setBusesLayout (layout);
    std::printf ("all %d outputs enabled: %s\n", layout.outputBuses.size(), ok ? "yes" : "no");
    p.prepareToPlay (48000, 512);
    for (int i = 0; i < 20; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    juce::AudioBuffer<float> buf (std::max (2, p.getTotalNumOutputChannels()), 512);   // kanal 0-1 = huvudutgången
    juce::MidiBuffer midi;
    double sum = 0, pk = 0; long n = 0; int midiOut = 0;
    for (int b = 0; b < 94 * 8; ++b)
    {
        buf.clear(); midi.clear(); h.ppq = b * 512 * 126.0 / 60.0 / 48000.0;
        p.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 512; ++i) { const float v = buf.getSample (c, i); sum += v * v; pk = std::max (pk, (double) std::fabs (v)); ++n; }
        midiOut += midi.getNumEvents();
        if (b % 50 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (5);
    }
    std::printf ("KOLV 8 s playing: rms %.4f, peak %.3f, MIDI out events %d, outputs %d\n", std::sqrt (sum / n), pk, midiOut, p.getTotalNumOutputChannels());
    return pk > 0.01 ? 0 : 1;
}
