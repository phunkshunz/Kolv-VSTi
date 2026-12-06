#pragma once

#include "PluginProcessor.h"
#include "Gui.h"
#include "About.h"
#include "BanaPanel.h"
#include "Sprak.h"
#include "Licens.h"

// Själva panelen. Byggs om när språket byts.
class KolvPanel : public juce::Component, private juce::Timer
{
public:
    explicit KolvPanel (KolvProcessor&);
    ~KolvPanel() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void paintHeader (juce::Graphics&, juce::Rectangle<int>);
    void paintArc (juce::Graphics&, juce::Rectangle<int>);
    void paintLanes (juce::Graphics&, juce::Rectangle<int>);
    void refreshSlots();
    void slotMenu (int lane);
    void fxMenu (int lane);
    void loadPlugin (int lane, bool fx, const juce::File& f);
    void addPluginItems (juce::PopupMenu& m, bool fx);
    bool handlePluginItem (int lane, bool fx, int r);
    void macroClicked (int lane, int macro);
    void doLearnMidi();
    void doExport();
    void setStatus (const juce::String& s);

    KolvProcessor& proc;
    KolvLnF lnf;
    juce::TooltipWindow tooltips { this, 600 };

    using BtnAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using BoxAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    Knob seed, kaos, svaj, energi, svang, pump, volym, tempo;
    DiceButton dice { sprak::trU ("Ny låt: slumpa seed") };
    juce::ComboBox stil, fras, langd, rot, kanaler, kit;
    std::unique_ptr<BoxAtt> stilAtt, frasAtt, langdAtt, rotAtt, kanalerAtt, kitAtt;
    DiceButton kitDice { sprak::trU ("Slumpa ett annat kit") };

    // idéer
    juce::TextButton ideaBtn, similarBtn, prevBtn, nextBtn, gnistaBtn;
    juce::TextButton provaBtn { "PROVA" }, keepBtn, backBtn;
    juce::Slider morfSlider;
    void refreshTrial();
    std::array<DiceButton, kolv::kLanes> soundDice;
    std::array<juce::TextButton, kolv::kLanes> likeBtn;   // LIKNANDE: närmaste ljud i klang
    juce::TextButton bibBtn { "MITT BIBLIOTEK" }, bibMenuBtn { "..." };
    std::unique_ptr<BtnAtt> bibAtt;
    bool wasScanning = false;
    void chooseLibrary();
    void libraryMenu();
    int lastKit = -2;
    juce::TextButton energiAuto { "AUTO" }, spela { "SPELA" }, midiUt { "MIDI UT" }, multiUt { "MULTI UT" },
                     evighet { "EVIGHET" }, tajt { "TAJT" }, stilVandring { "STILVANDRING" }, tonVandring { "TONVANDRING" };
    std::unique_ptr<BtnAtt> energiAutoAtt, spelaAtt, midiUtAtt, multiUtAtt, evighetAtt, tajtAtt, stilVandringAtt, tonVandringAtt;
    juce::TextButton learnBtn, gillaBtn { "GILLA" }, angraBtn, exportBtn { "EXPORT MIDI..." };
    juce::String status;

    // DEMO: köpknapp och listan över låsta delar (får ett hänglås)
    juce::TextButton buyBtn;
    std::vector<juce::Component*> demoLocked;
    void setupDemo();

    std::array<juce::TextButton, kolv::kLanes> lockBtn;
    std::array<std::unique_ptr<BtnAtt>, kolv::kLanes> lockAtt;
    std::array<juce::TextButton, kolv::kLanes> egenBtn;     // EGEN: knappa in egna steg
    std::array<std::unique_ptr<BtnAtt>, kolv::kLanes> egenAtt;
    juce::TextButton baraMidi { "BARA MIDI" };
    std::unique_ptr<BtnAtt> baraMidiAtt;
    void toggleStep (int lane, int step, bool accent);
    void chooseOwnSound (int lane);
    std::array<juce::ComboBox, kolv::kLanes> lenBox;
    std::array<std::unique_ptr<BoxAtt>, kolv::kLanes> lenAtt;
    std::array<Knob, kolv::kLanes> levelKnob, ekoKnob, tonKnob, tatKnob;
    juce::ComboBox betoning;
    std::unique_ptr<BoxAtt> betoningAtt;
    juce::ComboBox byggsatt;
    std::unique_ptr<BoxAtt> byggsattAtt;
    juce::Slider variation { juce::Slider::LinearBar, juce::Slider::TextBoxLeft };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> variationAtt;

    // flikar: 0 DIRIGENT, 1 BANOR, 2 STÖK, 3 GROOVE (GLAPP + TOMRUM)
    int tab = 0;
    std::array<juce::TextButton, 4> tabBtn;
    Knob luft, otakt, troghet, bana;
    std::array<Knob, kolv::kLanes> drag;
    juce::ComboBox gungBox, navBox;
    std::unique_ptr<BoxAtt> navAtt;
    int navShown = -1;
    juce::Rectangle<int> grooveArea;
    std::vector<std::unique_ptr<BanaPanel>> banaPanels;
    juce::TextButton banorDice;
    Knob kross, skev, ekoFb, ekoTon, ekoNiv, muller, tryck, morker;
    juce::ComboBox ekoTid;
    std::unique_ptr<BoxAtt> ekoTidAtt;
    void showTab (int t);
    juce::Rectangle<int> stokArea;

    // racket
    std::array<juce::TextButton, kolv::kLanes> slotBtn, showBtn, fxBtn;
    std::array<std::array<juce::TextButton, 4>, kolv::kLanes> macroBtn;
    int lastRackChange = -1;
    int blink = 0;

    std::unique_ptr<juce::FileChooser> chooser;

    AboutOverlay about { "KOLV", sprak::trU ("Techno-dirigent · bygger låten medan den spelar") };

    juce::Rectangle<int> headerArea, arcArea, lanesArea, controlsArea, logoArea, statusArea, laneHead;
    std::array<juce::Rectangle<int>, kolv::kLanes> laneRows, gridAreas;
    std::array<float, kolv::kLanes> flash {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvPanel)
};

//==============================================================================
// Ramen runt panelen: SV | EN-knappen bygger om panelen på valt språk.
class KolvEditor : public juce::AudioProcessorEditor
{
public:
    explicit KolvEditor (KolvProcessor&);
    ~KolvEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff121314)); }

private:
    void byggPanel();

    KolvProcessor& proc;
    std::unique_ptr<KolvPanel> panel;
    sprak::Knapp sprakKnapp;

    licens::Ruta licensRuta; // fullversionen: ber om nyckeln tills maskinen är upplåst
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KolvEditor)
};
