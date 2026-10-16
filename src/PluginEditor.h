#pragma once

#include "PluginProcessor.h"
#include "Gui.h"
#include "About.h"
#include "SeqGrid.h"
#include "EuclidView.h"

// KOLV: tillfällig panel för steg 1–3. Den riktiga layouten (kolven, varvräknaren, glöden) kommer i steg 6.
class KolvEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit KolvEditor (KolvProcessor&);
    ~KolvEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

private:
    void timerCallback() override;

    struct Section { juce::String title, sub; juce::Rectangle<int> area; std::vector<Knob*> knobs; };

    KolvProcessor& proc;
    KolvLnF lnf;

    Knob morph, oct, osc2, osc2semi, osc2fine, sub;
    Knob cut, reso, env, fdec, acc, key, fdrv;
    Knob adec, rel, glide;
    Knob olja, rost, vol;
    Knob bpm, gateK, swingK, glappK;
    Knob veckK, skevK, fmK, bitsK, decimK, ekoSendK, ekoFbK, ekoTonK, ekoWobK, ekoLvlK, slagK, slagRelK;
    juce::ComboBox ekoTid;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ekoTidAtt;
    std::vector<Section> stokSections;
    juce::ComboBox rootBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rootAtt;
    SeqGrid grid { proc };
    std::array<std::unique_ptr<EuclidView>, kolv::kEuclid> euclid;
    std::array<juce::TextButton, 4> tabs;
    juce::TextButton resetButton;
    int tab = 0, lastPatternVersion = -1;
    void showTab (int t);
    juce::Rectangle<int> bottomArea, seqCtrlArea;
    juce::ComboBox filterType;
    juce::TextButton loopButton;

    // presets och status för Bitwigs play/stopp
    juce::ComboBox presetBox;
    juce::TextButton prevPreset, nextPreset;
    juce::Rectangle<int> statusArea;
    int shownPreset = -2, shownStatus = -1, shownDice = 0;

    // tärningar
    DiceButton bigDice { juce::String::fromUTF8 ("SLUMPA ALLT: ett helt nytt ljud och mönster") };
    DiceButton patternDice { juce::String::fromUTF8 ("Slumpa hela mönstret") };
    juce::TextButton undoButton;
    std::vector<std::unique_ptr<DiceButton>> secDice, stokDice;
    void placeDice (const Section& sec, DiceButton& d);
    void stepPreset (int delta);
    int statusCode() const;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> filterAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> loopAtt;

    std::vector<Section> sections;
    juce::Rectangle<int> headerArea, logoArea, scopeArea, valveArea;
    std::array<float, 256> scopeView {};
    float valveShown = 0.0f, levelShown = 0.0f;

    AboutOverlay about { "KOLV", juce::String::fromUTF8 ("TECHNO-MASKIN") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvEditor)
};
