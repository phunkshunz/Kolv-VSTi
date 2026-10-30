#pragma once
// KOLV — en BANA i gränssnittet: cirkeln med rytmen, mål, spår, takt, steg/slag/rotera, djup och decay.

#include "Gui.h"
#include "PluginProcessor.h"

class BanaPanel : public juce::Component
{
public:
    std::function<void()> onDice;

    BanaPanel (KolvProcessor& p, int index) : proc (p), k (index)
    {
        auto& s = proc.apvts;
        const juce::String id = "b" + juce::String (k + 1);
        auto setupBox = [&] (juce::ComboBox& b, const juce::String& pid, std::unique_ptr<BoxAtt>& att)
        {
            if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (pid)))
                b.addItemList (prm->choices, 1);
            b.setJustificationType (juce::Justification::centred);
            att = std::make_unique<BoxAtt> (s, pid, b);
            addAndMakeVisible (b);
        };
        setupBox (target, id + "mal", targetAtt);
        setupBox (lane, id + "spar", laneAtt);
        setupBox (rate, id + "takt", rateAtt);
        target.setTooltip (juce::String::fromUTF8 ("Vad banan rycker i. M1–M4 styr även rattar i inladdade VST:er."));
        lane.setTooltip (juce::String::fromUTF8 ("Vilket spår banan verkar på."));
        rate.setTooltip (juce::String::fromUTF8 ("Banans egen takt. Olika takter mot varandra ger polyrytm."));

        auto setupBar = [&] (juce::Slider& sl, const juce::String& pid, std::unique_ptr<SlAtt>& att, const char* tip)
        {
            sl.setSliderStyle (juce::Slider::LinearBar);
            sl.setTextBoxStyle (juce::Slider::TextBoxAbove, false, 0, 0);
            sl.setColour (juce::Slider::trackColourId, KolvColours::coldDk.withAlpha (0.55f));
            sl.setColour (juce::Slider::textBoxTextColourId, KolvColours::text);
            sl.setColour (juce::Slider::backgroundColourId, KolvColours::raised);
            sl.setTooltip (juce::String::fromUTF8 (tip));
            att = std::make_unique<SlAtt> (s, pid, sl);
            addAndMakeVisible (sl);
        };
        setupBar (steps, id + "steg", stepsAtt, "STEG: hur lång rytmen är");
        setupBar (hits, id + "slag", hitsAtt, "SLAG: hur många slag som sprids ut över stegen");
        setupBar (rot, id + "rot", rotAtt, "ROTERA: flyttar rytmen");
        for (auto* sl : { &steps, &hits, &rot }) sl->onValueChange = [this] { repaint(); };
        steps.textFromValueFunction = [] (double v) { return juce::String::fromUTF8 ("STEG ") + juce::String ((int) v); };
        hits.textFromValueFunction  = [] (double v) { return juce::String::fromUTF8 ("SLAG ") + juce::String ((int) v); };
        rot.textFromValueFunction   = [] (double v) { return juce::String::fromUTF8 ("ROT ") + juce::String ((int) v); };
        for (auto* sl : { &steps, &hits, &rot }) sl->updateText();

        depth.attach (s, id + "djup", "DJUP");
        decay.attach (s, id + "decay", "DECAY");
        depth.setAccent (KolvColours::sodium);
        decay.setAccent (KolvColours::cold);
        addAndMakeVisible (depth);
        addAndMakeVisible (decay);

        dice.onClick = [this] { if (onDice) onDice(); };
        addAndMakeVisible (dice);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (6, 4);
        circleArea = r.removeFromTop (66);
        dice.setBounds (circleArea.getRight() - 20, circleArea.getY(), 20, 20);
        r.removeFromTop (4);
        for (auto* b : { &target, &lane, &rate }) { b->setBounds (r.removeFromTop (22)); r.removeFromTop (3); }
        r.removeFromTop (2);
        for (auto* sl : { &steps, &hits, &rot }) { sl->setBounds (r.removeFromTop (17)); r.removeFromTop (2); }
        r.removeFromTop (2);
        auto knobs = r.removeFromTop (66);
        depth.setBounds (knobs.removeFromLeft (knobs.getWidth() / 2));
        decay.setBounds (knobs);
    }

    void paint (juce::Graphics& g) override
    {
        using namespace KolvColours;
        g.setColour (raised.withAlpha (0.5f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 5.0f);

        const int t = (int) target.getSelectedItemIndex();
        const bool on = t > 0;
        const float lvl = proc.live.banaLevel[(size_t) k].load();
        const int n = juce::jmax (1, (int) steps.getValue());
        const int h = (int) hits.getValue();
        const int rr = (int) rot.getValue() + proc.live.banaRot[(size_t) k].load();
        const long cur = proc.live.playing.load() ? proc.live.banaStep[(size_t) k].load() : -1;
        const int curIdx = cur >= 0 ? (int) (((cur % n) + n) % n) : -1;

        auto c = circleArea.toFloat().withSizeKeepingCentre (62.0f, 62.0f);
        const auto centre = c.getCentre();
        const float rad = 26.0f;
        g.setColour (line2);
        g.drawEllipse (c.reduced (5.0f), 1.0f);
        if (on && lvl > 0.01f)
        {
            g.setColour (sodium.withAlpha (0.18f * lvl));
            g.fillEllipse (c.reduced (6.0f));
        }
        for (int i = 0; i < n; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) n - juce::MathConstants<float>::halfPi;
            const auto pt = centre + juce::Point<float> (std::cos (a), std::sin (a)) * rad;
            const bool hit = kolv::euclidHit (n, h, rr, i);
            const float d = hit ? 6.0f : 3.0f;
            auto col = hit ? (on ? sodium : muted) : line2;
            if (i == curIdx) col = hit ? text : muted;
            g.setColour (col);
            g.fillEllipse (pt.x - d * 0.5f, pt.y - d * 0.5f, d, d);
        }
        g.setColour (on ? text : muted);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String (k + 1), c, juce::Justification::centred);
    }

    void tick() { repaint (circleArea); }

private:
    using BoxAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using SlAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    KolvProcessor& proc;
    int k;
    juce::ComboBox target, lane, rate;
    std::unique_ptr<BoxAtt> targetAtt, laneAtt, rateAtt;
    juce::Slider steps, hits, rot;
    std::unique_ptr<SlAtt> stepsAtt, hitsAtt, rotAtt;
    Knob depth, decay;
    DiceButton dice { juce::String::fromUTF8 ("Slumpa den här banan") };
    juce::Rectangle<int> circleArea;
};
