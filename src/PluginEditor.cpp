#include "PluginEditor.h"

using namespace KolvColours;

namespace
{
juce::Colour phaseColour (int p)
{
    switch (p)
    {
        case 0:  return concrete;          // INTRO
        case 1:  return cold;              // GROOVE
        case 2:  return sodium;            // SPÄNNING
        case 3:  return line2;             // DROPP
        default: return muted;             // SLÄPP
    }
}

juce::Colour laneColour (int l)
{
    static const juce::Colour c[] = { sodium, concrete, cold, coldDk, sodiumDk, cold.brighter (0.3f) };
    return c[juce::jlimit (0, kolv::kLanes - 1, l)];
}

void setupBox (juce::ComboBox& b, juce::AudioProcessorValueTreeState& s, const juce::String& id)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
        b.addItemList (p->choices, 1);
    b.setJustificationType (juce::Justification::centred);
}
} // namespace

KolvEditor::KolvEditor (KolvProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;

    seed.attach (s, "seed", "SEED");
    kaos.attach (s, "kaos", "KAOS");
    energi.attach (s, "energi", "ENERGI");
    svang.attach (s, "svang", juce::String::fromUTF8 ("SVÄNG"));
    pump.attach (s, "pump", "PUMP");
    volym.attach (s, "volym", "VOLYM");
    tempo.attach (s, "tempo", "TEMPO");
    kaos.setAccent (sodium);
    energi.setAccent (cold);
    pump.setAccent (cold);
    for (auto* k : { &seed, &kaos, &energi, &svang, &pump, &volym, &tempo }) addAndMakeVisible (*k);

    dice.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter ("seed"))
        {
            const int v = 1 + juce::Random::getSystemRandom().nextInt (9999);
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v));
            prm->endChangeGesture();
        }
    };
    addAndMakeVisible (dice);

    setupBox (stil, s, "stil");   stilAtt  = std::make_unique<BoxAtt> (s, "stil", stil);
    stil.setTooltip (juce::String::fromUTF8 ("Rytmgrammatiken dirigenten följer. AUTO: seeden väljer."));
    setupBox (fras, s, "fras");   frasAtt  = std::make_unique<BoxAtt> (s, "fras", fras);
    setupBox (langd, s, "langd"); langdAtt = std::make_unique<BoxAtt> (s, "langd", langd);
    setupBox (rot, s, "rot");     rotAtt   = std::make_unique<BoxAtt> (s, "rot", rot);
    for (auto* b : { &stil, &fras, &langd, &rot }) addAndMakeVisible (*b);

    for (auto* b : { &energiAuto, &spela, &midiUt }) { b->setClickingTogglesState (true); addAndMakeVisible (*b); }
    energiAutoAtt = std::make_unique<BtnAtt> (s, "energiAuto", energiAuto);
    spelaAtt = std::make_unique<BtnAtt> (s, "spela", spela);
    midiUtAtt = std::make_unique<BtnAtt> (s, "midiUt", midiUt);
    energiAuto.setTooltip (juce::String::fromUTF8 ("På: låtens båge styr energin. Av: ENERGI-ratten styr."));
    midiUt.setTooltip (juce::String::fromUTF8 ("Skickar notkerna ut: trummor kanal 10, bas 1, stab 2"));

    const bool standalone = proc.isStandalone();
    spela.setVisible (standalone);
    tempo.setVisible (standalone);

    for (int i = 0; i < kolv::kLanes; ++i)
    {
        auto& b = lockBtn[(size_t) i];
        b.setButtonText (juce::String::fromUTF8 ("LÅS"));
        b.setClickingTogglesState (true);
        b.setTooltip (juce::String::fromUTF8 ("Frys spåret: inga mutationer, ingen klangvandring"));
        addAndMakeVisible (b);
        lockAtt[(size_t) i] = std::make_unique<BtnAtt> (s, "las" + juce::String (i), b);

        auto& k = levelKnob[(size_t) i];
        k.attach (s, "lvl" + juce::String (i), "NIV");
        k.setAccent (laneColour (i));
        addAndMakeVisible (k);
    }

    addChildComponent (about);
    setSize (980, 700);
    startTimerHz (30);
}

KolvEditor::~KolvEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void KolvEditor::timerCallback()
{
    for (int l = 0; l < kolv::kLanes; ++l)
    {
        const float f = proc.live.flash[(size_t) l].exchange (0.0f, std::memory_order_relaxed);
        flash[(size_t) l] = juce::jmax (f, flash[(size_t) l] * 0.82f);
    }
    repaint (headerArea);
    repaint (arcArea);
    repaint (lanesArea);
}

void KolvEditor::mouseDown (const juce::MouseEvent& e)
{
    if (logoArea.contains (e.getPosition()))
    {
        about.setBounds (getLocalBounds());
        about.setVisible (true);
        about.toFront (false);
    }
}

void KolvEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    headerArea = r.removeFromTop (64);
    logoArea = headerArea.withWidth (240);
    r.removeFromTop (8);
    arcArea = r.removeFromTop (58);
    r.removeFromTop (10);
    lanesArea = r.removeFromTop (6 * 46 + 16);
    r.removeFromTop (10);
    controlsArea = r;

    auto lanes = lanesArea.reduced (10, 8);
    for (int i = 0; i < kolv::kLanes; ++i)
    {
        auto row = lanes.removeFromTop (46);
        laneRows[(size_t) i] = row;
        auto knob = row.removeFromRight (56);
        levelKnob[(size_t) i].setBounds (knob.withSizeKeepingCentre (56, 46).translated (0, 2));
        row.removeFromLeft (64);
        lockBtn[(size_t) i].setBounds (row.removeFromLeft (44).withSizeKeepingCentre (44, 22));
    }

    auto c = controlsArea.reduced (12, 10);
    c.removeFromTop (22); // panelrubrik
    const int kw = 84;
    auto knobRow = c.removeFromTop (132);

    auto place = [&] (Knob& k) { k.setBounds (knobRow.removeFromLeft (kw).reduced (4, 0)); };
    {
        auto seedCol = knobRow.removeFromLeft (kw);
        seed.setBounds (seedCol.reduced (4, 0));
        dice.setBounds (seedCol.getRight() - 22, seedCol.getY(), 20, 20);
    }
    place (kaos);
    {
        auto e = knobRow.removeFromLeft (kw);
        energi.setBounds (e.reduced (4, 0));
        energiAuto.setBounds (e.getX() + 14, e.getBottom() + 4, e.getWidth() - 28, 22);
    }
    place (svang);
    place (pump);
    place (volym);

    auto boxes = knobRow.removeFromLeft (230).reduced (6, 0);
    auto boxRow = [&] (juce::ComboBox& b)
    {
        auto line = boxes.removeFromTop (28);
        line.removeFromLeft (60);
        b.setBounds (line.reduced (0, 2));
        boxes.removeFromTop (2);
    };
    boxRow (stil);
    boxRow (fras);
    boxRow (langd);
    boxRow (rot);

    auto side = knobRow.reduced (8, 6);
    midiUt.setBounds (side.removeFromTop (26).removeFromRight (100));
    if (proc.isStandalone())
    {
        side.removeFromTop (6);
        auto row = side;
        spela.setBounds (row.removeFromRight (100).withHeight (26));
        tempo.setBounds (row.removeFromRight (84).withHeight (juce::jmin (row.getHeight(), 84)));
    }

    about.setBounds (getLocalBounds());
}

void KolvEditor::paint (juce::Graphics& g)
{
    g.fillAll (ground);
    paintHeader (g, headerArea);
    paintArc (g, arcArea);
    paintLanes (g, lanesArea);

    drawPanel (g, controlsArea, "DIRIGENT",
               juce::String::fromUTF8 ("en förändring per fras · KAOS ger fler · LÅS fryser · tärningen ger ny låt"));

    // etiketter till rutorna
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    auto lbl = [&] (juce::ComboBox& b, const char* t)
    {
        g.drawText (juce::String::fromUTF8 (t), b.getBounds().withX (b.getX() - 60).withWidth (54), juce::Justification::centredRight);
    };
    lbl (stil, "STIL");
    lbl (fras, "FRAS");
    lbl (langd, "LÄNGD");
    lbl (rot, "ROT");
    g.setFont (juce::FontOptions (9.5f));
    g.drawText (juce::String::fromUTF8 ("Tangent in = ny grundton"),
                rot.getBounds().withY (rot.getBottom() + 4).withHeight (14).withX (rot.getX() - 60).withWidth (rot.getWidth() + 60),
                juce::Justification::centredRight);
}

void KolvEditor::paintHeader (juce::Graphics& g, juce::Rectangle<int> r)
{
    auto left = r;
    g.setColour (sodium);
    g.setFont (juce::FontOptions (44.0f, juce::Font::bold).withHorizontalScale (0.85f));
    g.drawText ("KOLV", left.removeFromLeft (120), juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.5f));
    {
        auto sub = left.removeFromLeft (360);
        g.drawText (juce::String::fromUTF8 ("TECHNO-DIRIGENT · MASKINHALLEN"), sub.removeFromTop (22).withTrimmedTop (6), juce::Justification::bottomLeft);
        const auto& st = kolv::styleAt (proc.live.style.load());
        g.setColour (cold);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (st.name), sub.removeFromTop (18), juce::Justification::centredLeft);
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.5f));
        g.drawText (juce::String::fromUTF8 (st.origin) + juce::String::fromUTF8 (" · ~") + juce::String (st.bpmHint) + " BPM",
                    sub.removeFromTop (14), juce::Justification::centredLeft, true);
    }

    // status till höger
    const bool playing = proc.live.playing.load();
    const int phase = proc.live.phase.load();
    const float energy = proc.live.energy.load();
    const long bar = proc.live.bar.load();

    auto right = r.removeFromRight (420);
    auto meter = right.removeFromRight (150).withSizeKeepingCentre (150, 14);
    g.setColour (raised);
    g.fillRoundedRectangle (meter.toFloat(), 3.0f);
    g.setColour (phaseColour (phase));
    g.fillRoundedRectangle (meter.toFloat().withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, energy)), 3.0f);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.5f));
    g.drawText ("ENERGI", meter.translated (0, -16), juce::Justification::centredLeft);

    right.removeFromRight (16);
    g.setColour (playing ? phaseColour (phase) : muted);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold).withHorizontalScale (0.9f));
    g.drawText (playing ? juce::String::fromUTF8 (kolv::phaseName ((kolv::Phase) phase)) : juce::String::fromUTF8 ("VÄNTAR PÅ PLAY"),
                right.removeFromTop (38), juce::Justification::bottomRight);
    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f));
    static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    g.drawText ("TAKT " + juce::String (bar + 1) + "   ROT " + notes[proc.live.root.load() % 12] + "m",
                right, juce::Justification::topRight);
}

void KolvEditor::paintArc (juce::Graphics& g, juce::Rectangle<int> r)
{
    drawPanel (g, r, {});
    auto a = r.reduced (12, 10);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    {
        auto top = a.removeFromTop (12);
        g.drawText (juce::String::fromUTF8 ("BÅGE ") + juce::String (proc.live.arc.load() + 1), top, juce::Justification::centredLeft);
        const int nx = proc.live.nextStyle.load();
        g.setColour (cold);
        if (nx >= 0)
            g.drawText (juce::String::fromUTF8 ("MIXAR IN → ") + juce::String::fromUTF8 (kolv::styleAt (nx).name), top, juce::Justification::centred);
        g.setColour (muted);
        g.drawText (juce::String::fromUTF8 ("TÄTHET ") + juce::String (proc.live.density.load()) + "/" + juce::String (proc.live.budget.load()), top, juce::Justification::centredRight);
    }
    a.removeFromTop (4);

    const int ns = proc.live.numSections.load();
    const int arc = juce::jmax (1, proc.live.arcBars.load());
    const float w = (float) a.getWidth();
    for (int i = 0; i < ns; ++i)
    {
        const int s0 = proc.live.secStart[(size_t) i].load();
        const int s1 = i + 1 < ns ? proc.live.secStart[(size_t) i + 1].load() : arc;
        const float x0 = a.getX() + w * (float) s0 / (float) arc;
        const float x1 = a.getX() + w * (float) s1 / (float) arc;
        const int ph = proc.live.secPhase[(size_t) i].load();
        auto blk = juce::Rectangle<float> (x0 + 1.0f, (float) a.getY(), juce::jmax (1.0f, x1 - x0 - 2.0f), (float) a.getHeight());
        g.setColour (phaseColour (ph).withAlpha (0.35f));
        g.fillRoundedRectangle (blk, 3.0f);
        g.setColour (phaseColour (ph));
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        if (blk.getWidth() > 40)
            g.drawText (juce::String::fromUTF8 (kolv::phaseName ((kolv::Phase) ph)), blk.reduced (4, 0), juce::Justification::centredLeft, true);
    }

    // spelhuvud: position i aktuell båge
    const long bar = proc.live.bar.load() - proc.live.arcStart.load();
    const float x = a.getX() + w * (float) juce::jlimit (0L, (long) arc, bar) / (float) arc;
    g.setColour (text);
    g.fillRect (juce::Rectangle<float> (x - 1.0f, (float) a.getY() - 2.0f, 2.0f, (float) a.getHeight() + 4.0f));
}

void KolvEditor::paintLanes (juce::Graphics& g, juce::Rectangle<int> r)
{
    drawPanel (g, r, {});
    const long gstep = proc.live.globalStep.load();
    const bool playing = proc.live.playing.load();

    for (int l = 0; l < kolv::kLanes; ++l)
    {
        auto row = laneRows[(size_t) l];
        const bool active = proc.live.active[(size_t) l].load();
        const int len = juce::jlimit (1, 32, proc.live.length[(size_t) l].load());
        const uint32_t mask = proc.live.mask[(size_t) l].load();
        const auto col = laneColour (l);

        row.removeFromRight (64);
        auto name = row.removeFromLeft (64);
        g.setColour (active ? col : muted.withAlpha (0.6f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 (kolv::laneName (l)), name, juce::Justification::centredLeft);
        if (len != 16)
        {
            g.setColour (muted);
            g.setFont (juce::FontOptions (9.0f));
            g.drawText (juce::String (len) + "/16", name.withTrimmedLeft (40), juce::Justification::centredLeft);
        }
        row.removeFromLeft (52);

        auto grid = row.reduced (0, 9).toFloat();
        const float cell = grid.getWidth() / (float) juce::jmax (16, len);
        const int cur = playing ? (int) (gstep % len) : -1;
        for (int i = 0; i < len; ++i)
        {
            auto c = juce::Rectangle<float> (grid.getX() + i * cell, grid.getY(), cell, grid.getHeight()).reduced (1.5f, 0.0f);
            const bool on = (mask >> i) & 1u;
            const bool beat = (i % 4) == 0 && len == 16;
            g.setColour (beat ? line2 : line);
            g.fillRoundedRectangle (c, 2.5f);
            if (on)
            {
                auto fill = col.withAlpha (active ? 0.9f : 0.25f);
                if (i == cur) fill = fill.brighter (0.4f + flash[(size_t) l]);
                g.setColour (fill);
                g.fillRoundedRectangle (c.reduced (2.0f, 3.0f), 2.0f);
            }
            if (i == cur)
            {
                g.setColour (text.withAlpha (0.8f));
                g.drawRoundedRectangle (c, 2.5f, 1.2f);
            }
        }
    }
}
