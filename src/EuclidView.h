#pragma once

#include "PluginProcessor.h"
#include "Gui.h"

// En euklidisk bana: mål, en cirkel som visar rytmen, och fem rattar.
class EuclidView : public juce::Component
{
public:
    EuclidView (KolvProcessor& p, int laneIndex) : proc (p), lane (laneIndex)
    {
        using namespace KolvColours;
        auto& s = proc.apvts;
        auto id = [this] (const char* x) { return KolvProcessor::laneId (lane, x); };

        target.addItemList (kolv::laneTargetNames(), 1);
        targetAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id ("tgt"), target);
        addAndMakeVisible (target);

        dice.setColour (colour());
        dice.setTooltip (juce::String::fromUTF8 ("Slumpa den här banan: mål, takt och rytm"));
        dice.onClick = [this] { proc.dice (KolvProcessor::DiceLane, lane); repaint(); };
        addAndMakeVisible (dice);

        for (int r = 0; r < kolv::kNumRates; ++r) rate.addItem (kolv::rateName (r), r + 1);
        rateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, id ("rate"), rate);
        addAndMakeVisible (rate);

        const char* labels[] = { "STEG", "SLAG", "ROTERA", "DJUP", "DECAY" };
        const char* ids[] = { "steps", "hits", "rot", "depth", "dec" };
        for (int i = 0; i < 5; ++i)
        {
            knobs[(size_t) i].attach (s, id (ids[i]), labels[i]);
            knobs[(size_t) i].setAccent (colour());
            addAndMakeVisible (knobs[(size_t) i]);
        }
        pSteps = s.getRawParameterValue (id ("steps"));
        pHits = s.getRawParameterValue (id ("hits"));
        pRot = s.getRawParameterValue (id ("rot"));
        pTarget = s.getRawParameterValue (id ("tgt"));
    }

    juce::Colour colour() const
    {
        using namespace KolvColours;
        static const juce::Colour c[] = { sodium, cold, concrete, coldDk };
        return c[(size_t) (lane % 4)];
    }

    void paint (juce::Graphics& g) override
    {
        using namespace KolvColours;
        drawPanel (g, getLocalBounds(), "BANA " + juce::String (lane + 1), {});

        const int steps = juce::roundToInt (pSteps->load());
        const int hits = juce::roundToInt (pHits->load());
        const int rot = juce::roundToInt (pRot->load()) + proc.sequencer.extraRot[(size_t) lane].load();
        const bool off = juce::roundToInt (pTarget->load()) == 0;
        const int playing = proc.isRunning() ? proc.sequencer.euclidStep[(size_t) lane].load() : -1;

        auto c = circleArea.toFloat();
        const float R = c.getWidth() * 0.5f - 6.0f;
        const float dot = juce::jlimit (3.0f, 9.0f, R * 3.0f / (float) juce::jmax (8, steps));
        const auto col = off ? muted : colour();

        juce::Path ring;
        ring.addEllipse (c.reduced (6.0f));
        g.setColour (line);
        g.strokePath (ring, juce::PathStrokeType (1.0f));

        // linjer mellan slagen: rytmens form
        juce::Path shape;
        bool first = true;
        for (int i = 0; i < steps; ++i)
        {
            if (! kolv::euclidHit (steps, hits, rot, i)) continue;
            const auto pt = pointOn (c, R, i, steps);
            if (first) { shape.startNewSubPath (pt); first = false; } else shape.lineTo (pt);
        }
        if (! first)
        {
            shape.closeSubPath();
            g.setColour (col.withAlpha (0.12f));
            g.fillPath (shape);
            g.setColour (col.withAlpha (0.5f));
            g.strokePath (shape, juce::PathStrokeType (1.0f));
        }

        for (int i = 0; i < steps; ++i)
        {
            const auto pt = pointOn (c, R, i, steps);
            const bool hit = kolv::euclidHit (steps, hits, rot, i);
            auto d = juce::Rectangle<float> (dot * 2.0f, dot * 2.0f).withCentre (pt);
            if (i == playing && hit && ! off)
            {
                g.setColour (col.withAlpha (0.35f));
                g.fillEllipse (d.expanded (4.0f));
            }
            g.setColour (hit ? col : line2);
            g.fillEllipse (hit ? d : d.reduced (dot * 0.35f));
            if (i == playing)
            {
                g.setColour (juce::Colours::white);
                g.drawEllipse (d.expanded (1.5f), 1.5f);
            }
        }

        g.setColour (off ? muted : text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String (juce::jmin (hits, steps)) + "/" + juce::String (steps), circleArea, juce::Justification::centred);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8);
        dice.setBounds (getWidth() - 10 - 20, 7, 20, 20);
        r.removeFromTop (22);
        auto top = r.removeFromTop (24);
        rate.setBounds (top.removeFromRight (juce::jmin (74, top.getWidth() / 3)));
        top.removeFromRight (4);
        target.setBounds (top);
        r.removeFromTop (4);
        auto knobRow = r.removeFromBottom (64);
        const int kw = knobRow.getWidth() / 5;
        for (auto& k : knobs) k.setBounds (knobRow.removeFromLeft (kw));
        const int d = juce::jmin (r.getWidth(), r.getHeight());
        circleArea = juce::Rectangle<int> (d, d).withCentre (r.getCentre());
    }

private:
    static juce::Point<float> pointOn (juce::Rectangle<float> c, float R, int i, int steps)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / (float) juce::jmax (1, steps);
        return { c.getCentreX() + R * std::sin (a), c.getCentreY() - R * std::cos (a) };
    }

    KolvProcessor& proc;
    int lane;
    juce::ComboBox target, rate;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> targetAtt, rateAtt;
    DiceButton dice;
    std::array<Knob, 5> knobs;
    juce::Rectangle<int> circleArea;
    std::atomic<float>* pSteps = nullptr; std::atomic<float>* pHits = nullptr;
    std::atomic<float>* pRot = nullptr; std::atomic<float>* pTarget = nullptr;
};
