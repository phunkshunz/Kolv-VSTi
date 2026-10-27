#pragma once

#include "PluginProcessor.h"
#include "Gui.h"
#include "About.h"

class KolvEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KolvEditor (KolvProcessor&);
    ~KolvEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintHeader (juce::Graphics&, juce::Rectangle<int>);
    void paintArc (juce::Graphics&, juce::Rectangle<int>);
    void paintLanes (juce::Graphics&, juce::Rectangle<int>);

    KolvProcessor& proc;
    KolvLnF lnf;

    using BtnAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using BoxAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    Knob seed, kaos, energi, svang, pump, volym, tempo;
    DiceButton dice { juce::String::fromUTF8 ("Ny låt: slumpa seed") };
    juce::ComboBox stil, fras, langd, rot;
    std::unique_ptr<BoxAtt> stilAtt, frasAtt, langdAtt, rotAtt;
    juce::TextButton energiAuto { "AUTO" }, spela { "SPELA" }, midiUt { "MIDI UT" };
    std::unique_ptr<BtnAtt> energiAutoAtt, spelaAtt, midiUtAtt;

    std::array<juce::TextButton, kolv::kLanes> lockBtn;
    std::array<std::unique_ptr<BtnAtt>, kolv::kLanes> lockAtt;
    std::array<Knob, kolv::kLanes> levelKnob;

    AboutOverlay about { "KOLV", juce::String::fromUTF8 ("Techno-dirigent · bygger låten medan den spelar") };

    juce::Rectangle<int> headerArea, arcArea, lanesArea, controlsArea, logoArea;
    std::array<juce::Rectangle<int>, kolv::kLanes> laneRows;
    std::array<float, kolv::kLanes> flash {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvEditor)
};
