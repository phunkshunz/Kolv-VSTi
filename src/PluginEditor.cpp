#include "PluginEditor.h"

using namespace KolvColours;

KolvEditor::KolvEditor (KolvProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;

    auto setup = [&] (Knob& k, const char* id, const char* label, juce::Colour c)
    {
        k.attach (s, id, juce::String::fromUTF8 (label));
        k.setAccent (c);
        addAndMakeVisible (k);
        return &k;
    };

    sections.push_back ({ juce::String::fromUTF8 ("RÖST"), juce::String::fromUTF8 ("två oscillatorer + sub"), {},
        { setup (morph, "morph", "VÅGFORM", sodium), setup (oct, "oct", "OKTAV", sodium),
          setup (osc2, "osc2", "OSC 2", sodium), setup (osc2semi, "osc2semi", "OSC 2 TON", sodium),
          setup (osc2fine, "osc2fine", "OSC 2 FIN", sodium), setup (sub, "sub", "SUB", sodium) } });
    sections.push_back ({ "KOLV", "slag och glid", {},
        { setup (adec, "adec", "AMP-DECAY", concrete), setup (rel, "rel", "SLÄPP", concrete), setup (glide, "glide", "GLID", concrete) } });
    sections.push_back ({ "MASKIN", juce::String::fromUTF8 ("olja, rost, volym"), {},
        { setup (olja, "olja", "OLJA", sodium), setup (rost, "rost", "ROST", sodium), setup (vol, "vol", "VOLYM", concrete) } });
    sections.push_back ({ "FILTER", "zero-delay ladder, 4x oversampling", {},
        { setup (cut, "cut", "CUTOFF", cold), setup (reso, "reso", "RESONANS", cold), setup (env, "env", "ENV-MOD", cold),
          setup (fdec, "fdec", "DECAY", cold), setup (acc, "acc", "ACCENT", cold), setup (key, "key", "TANGENT", cold),
          setup (fdrv, "fdrv", "DRIV", cold) } });

    filterType.addItemList ({ "Ladder 24", "Acid 18", "Mjuk 12" }, 1);
    filterAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "filter", filterType);
    addAndMakeVisible (filterType);

    loopButton.setButtonText ("SPELA");
    loopButton.setClickingTogglesState (true);
    loopAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "loop", loopButton);
    addAndMakeVisible (loopButton);

    bpm.attach (s, "bpm", "TEMPO");
    bpm.setAccent (concrete);
    addAndMakeVisible (bpm);

    // sekvenser-fliken
    rootBox.addItemList ({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    rootAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "root", rootBox);
    addAndMakeVisible (rootBox);
    gateK.attach (s, "gate", "GATE"); gateK.setAccent (sodium); addAndMakeVisible (gateK);
    swingK.attach (s, "swing", "SWING"); swingK.setAccent (sodium); addAndMakeVisible (swingK);
    addAndMakeVisible (grid);
    resetButton.setButtonText (juce::String::fromUTF8 ("NOLLSTÄLL"));
    resetButton.setTooltip (juce::String::fromUTF8 ("Tillbaka till grundmönstret"));
    resetButton.onClick = [this] { proc.editPattern ([] (kolv::SeqPattern& pat) { pat = kolv::SeqPattern::acidDefault(); }); grid.repaint(); };
    addAndMakeVisible (resetButton);

    // euklidiska banor
    for (int l = 0; l < kolv::kEuclid; ++l)
    {
        euclid[(size_t) l] = std::make_unique<EuclidView> (proc, l);
        addChildComponent (*euclid[(size_t) l]);
    }

    tabSeq.setButtonText ("SEKVENSER");
    tabEu.setButtonText ("EUKLIDISKA BANOR");
    for (auto* b : { &tabSeq, &tabEu })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (77);
        addAndMakeVisible (*b);
    }
    tabSeq.onClick = [this] { showTab (0); };
    tabEu.onClick = [this] { showTab (1); };
    tabSeq.setToggleState (true, juce::dontSendNotification);

    addChildComponent (about);

    setSize (1040, 700);
    showTab (0);
    startTimerHz (30);
}

KolvEditor::~KolvEditor() { setLookAndFeel (nullptr); }

void KolvEditor::paint (juce::Graphics& g)
{
    g.fillAll (ground);

    // header
    auto h = headerArea.reduced (16, 8);
    auto logo = h.removeFromLeft (200);
    g.setColour (sodium);
    g.setFont (juce::FontOptions (40.0f, juce::Font::bold).withHorizontalScale (0.82f));
    g.drawText ("KOLV", logo.removeFromTop (38), juce::Justification::centredLeft);
    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f));
    g.drawText (juce::String::fromUTF8 ("TECHNO-MASKIN · MASKINHALLEN"), logo, juce::Justification::topLeft);

    // SÄKERHETSVENTIL: lyser när den tar i
    {
        auto r = valveArea;
        g.setColour (panel);
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
        g.setColour (line2);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 5.0f, 1.0f);
        auto lamp = r.removeFromLeft (r.getHeight()).reduced (11).toFloat();
        const float glow = juce::jlimit (0.0f, 1.0f, valveShown * 4.0f);
        if (glow > 0.01f)
        {
            g.setColour (sodium.withAlpha (0.25f * glow));
            g.fillEllipse (lamp.expanded (5.0f));
        }
        g.setColour (glow > 0.01f ? sodium.interpolatedWith (juce::Colours::white, 0.2f * glow).withAlpha (0.4f + 0.6f * glow) : line2);
        g.fillEllipse (lamp);
        g.setColour (text);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("SÄKERHETSVENTIL"), r.removeFromTop (r.getHeight() / 2 + 2).withTrimmedRight (6), juce::Justification::bottomLeft);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f));
        const auto db = valveShown > 0.005f ? juce::String (juce::Decibels::gainToDecibels (1.0f - valveShown), 1) + " dB" : juce::String::fromUTF8 ("vilar");
        g.drawText (db, r.withTrimmedRight (6), juce::Justification::topLeft);
    }

    // paneler
    for (auto& sec : sections)
        drawPanel (g, sec.area, sec.title, sec.sub);

    if (tab == 0)
    {
        drawPanel (g, bottomArea, "SEKVENSER", juce::String::fromUTF8 ("polymeter: varje rad har sin egen längd  ·  dra upp/ner på TON för att byta ton  ·  högerklick nollar"));
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.5f));
        g.drawText ("GRUNDTON", seqCtrlArea.withHeight (14), juce::Justification::centredLeft);
    }

    // oscilloskop
    drawPanel (g, scopeArea, "LJUD", {});
    {
        auto r = scopeArea.reduced (12, 10).withTrimmedTop (22).toFloat();
        g.setColour (line);
        g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
        juce::Path wave;
        for (size_t i = 0; i < scopeView.size(); ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / (float) (scopeView.size() - 1);
            const float y = r.getCentreY() - scopeView[i] * r.getHeight() * 0.6f;
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        g.setColour (cold.withAlpha (0.25f));
        g.strokePath (wave, juce::PathStrokeType (4.0f));
        g.setColour (cold);
        g.strokePath (wave, juce::PathStrokeType (1.5f));

        // nivåmätare längs botten
        auto meter = scopeArea.reduced (12, 0).removeFromBottom (14).withTrimmedBottom (8).toFloat();
        g.setColour (line);
        g.fillRoundedRectangle (meter, 2.0f);
        g.setColour (levelShown > kolv::SafetyValve::threshold - 0.02f ? sodium : cold);
        g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, levelShown)), 2.0f);
    }
}

void KolvEditor::resized()
{
    auto r = getLocalBounds();
    headerArea = r.removeFromTop (72);
    logoArea = headerArea.reduced (16, 8).removeFromLeft (200);

    auto h = headerArea.reduced (16, 12);
    valveArea = h.removeFromRight (190);
    h.removeFromRight (12);
    loopButton.setBounds (h.removeFromRight (120).reduced (0, 6));
    h.removeFromRight (8);
    bpm.setBounds (h.removeFromRight (64).withTrimmedTop (-6).withTrimmedBottom (-6));

    r.reduce (12, 0);
    r.removeFromBottom (12);
    const int knobW = 78, knobH = 96, pad = 12;
    auto row1 = r.removeFromTop (150);
    r.removeFromTop (12);
    auto row2 = r.removeFromTop (150);

    auto layoutSection = [&] (Section& sec, juce::Rectangle<int> area, int extraLeft)
    {
        sec.area = area;
        auto k = area.reduced (pad, 0).withTrimmedTop (36).withTrimmedBottom (14);
        k.removeFromLeft (extraLeft);
        for (auto* knob : sec.knobs)
            knob->setBounds (k.removeFromLeft (knobW).withHeight (knobH));
    };

    auto width = [&] (const Section& s, int extra) { return pad * 2 + knobW * (int) s.knobs.size() + extra; };

    layoutSection (sections[0], row1.removeFromLeft (width (sections[0], 0)), 0);
    row1.removeFromLeft (12);
    layoutSection (sections[1], row1.removeFromLeft (width (sections[1], 0)), 0);
    row1.removeFromLeft (12);
    layoutSection (sections[2], row1, 0);

    const int comboW = 110;
    auto filterArea = row2.removeFromLeft (width (sections[3], comboW + 10));
    layoutSection (sections[3], filterArea, comboW + 10);
    filterType.setBounds (filterArea.getX() + pad, filterArea.getY() + 56, comboW, 28);
    row2.removeFromLeft (12);
    scopeArea = row2;

    // nedre delen: flikar + sekvenser eller banor
    r.removeFromTop (12);
    auto tabs = r.removeFromTop (28);
    tabSeq.setBounds (tabs.removeFromLeft (130));
    tabs.removeFromLeft (6);
    tabEu.setBounds (tabs.removeFromLeft (170));
    r.removeFromTop (8);
    bottomArea = r;

    auto inner = bottomArea.reduced (12, 10).withTrimmedTop (24);
    seqCtrlArea = inner.removeFromLeft (120);
    {
        auto c = seqCtrlArea;
        c.removeFromTop (16);
        rootBox.setBounds (c.removeFromTop (26).withWidth (100));
        c.removeFromTop (6);
        auto kn = c.removeFromTop (88);
        gateK.setBounds (kn.removeFromLeft (58));
        swingK.setBounds (kn.removeFromLeft (58));
        c.removeFromTop (6);
        resetButton.setBounds (c.removeFromTop (26).withWidth (110));
    }
    inner.removeFromLeft (8);
    grid.setBounds (inner);

    auto eu = bottomArea;
    const int w = (eu.getWidth() - 3 * 10) / kolv::kEuclid;
    for (auto& v : euclid)
    {
        v->setBounds (eu.removeFromLeft (w));
        eu.removeFromLeft (10);
    }

    about.setBounds (getLocalBounds());
}

void KolvEditor::timerCallback()
{
    // hämta senaste vågformen, letar upp en nollgenomgång så att bilden står still
    const int end = proc.scopePos.load();
    const int N = KolvProcessor::kScope;
    int start = (end - (int) scopeView.size() * 3 + N * 2) % N;
    for (int i = 0; i < 512; ++i)
    {
        const int a = (start + N - 1) % N;
        if (proc.scope[(size_t) a] < 0.0f && proc.scope[(size_t) start] >= 0.0f) break;
        start = (start + 1) % N;
    }
    for (size_t i = 0; i < scopeView.size(); ++i)
        scopeView[i] = proc.scope[(size_t) ((start + (int) i * 2) % N)];

    valveShown = proc.valveReduction.load();
    levelShown = proc.level.load();
    repaint (scopeArea);
    repaint (valveArea);

    // rutnätet och banorna ritas om när sekvensern går eller mönstret ändrats
    const int pv = proc.patternVersion.load();
    if (tab == 0 && (proc.isRunning() || pv != lastPatternVersion)) grid.repaint();
    if (tab == 1) for (auto& v : euclid) v->repaint();
    lastPatternVersion = pv;
}

void KolvEditor::showTab (int t)
{
    tab = t;
    const bool seq = t == 0;
    for (juce::Component* c : { (juce::Component*) &grid, (juce::Component*) &rootBox, (juce::Component*) &gateK,
                                (juce::Component*) &swingK, (juce::Component*) &resetButton })
        c->setVisible (seq);
    for (auto& v : euclid) v->setVisible (! seq);
    repaint();
}

void KolvEditor::mouseUp (const juce::MouseEvent& e)
{
    if (logoArea.contains (e.getPosition())) { about.setVisible (true); about.toFront (false); }
}

void KolvEditor::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (logoArea.contains (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}
