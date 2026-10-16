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

    loopButton.setButtonText (proc.followsHost() ? "SEKVENSER" : "SPELA");
    loopButton.setTooltip (proc.followsHost() ? juce::String::fromUTF8 ("På: sekvensern spelar när du trycker play i DAW:en. Av: spela själv med MIDI.")
                                              : juce::String::fromUTF8 ("Startar och stoppar sekvensern."));

    // PRESETS: grupper med rubriker, ◀ ▶ bläddrar
    {
        const auto& list = kolv::factoryPresets();
        juce::String lastGroup;
        for (int i = 0; i < (int) list.size(); ++i)
        {
            if (list[(size_t) i].group != lastGroup) { presetBox.addSectionHeading (list[(size_t) i].group); lastGroup = list[(size_t) i].group; }
            presetBox.addItem (list[(size_t) i].name, i + 1);
        }
        presetBox.setTextWhenNothingSelected (juce::String::fromUTF8 ("Välj preset…"));
        if (const int cp = proc.currentPreset.load(); cp >= 0) presetBox.setSelectedId (cp + 1, juce::dontSendNotification);
        shownPreset = proc.currentPreset.load();
        presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id > 0) proc.loadPreset (id - 1); };
        addAndMakeVisible (presetBox);
        prevPreset.setButtonText (juce::String::fromUTF8 ("◀"));
        nextPreset.setButtonText (juce::String::fromUTF8 ("▶"));
        prevPreset.onClick = [this] { stepPreset (-1); };
        nextPreset.onClick = [this] { stepPreset (1); };
        addAndMakeVisible (prevPreset);
        addAndMakeVisible (nextPreset);
    }
    loopButton.setClickingTogglesState (true);
    loopAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, "loop", loopButton);
    // I en DAW startar KOLV med DAW:ens play, så knappen behövs bara i den fristående appen
    addChildComponent (loopButton);
    loopButton.setVisible (! proc.followsHost());

    // TÄRNINGAR
    bigDice.onClick = [this] { proc.dice (KolvProcessor::DiceAll); };
    addAndMakeVisible (bigDice);
    undoButton.setButtonText (juce::String::fromUTF8 ("ÅNGRA"));
    undoButton.setTooltip (juce::String::fromUTF8 ("Backa senaste tärningsslaget (upp till 30 steg)"));
    undoButton.onClick = [this] { proc.undo(); };
    addAndMakeVisible (undoButton);
    patternDice.onClick = [this] { proc.dice (KolvProcessor::DicePattern); };
    addChildComponent (patternDice);
    {
        const int secKinds[] = { KolvProcessor::DiceVoice, KolvProcessor::DiceKolv, KolvProcessor::DiceMachine, KolvProcessor::DiceFilter };
        const char* secTips[] = { "Slumpa rösten", "Slumpa slag och glid", "Slumpa olja och rost", "Slumpa filtret" };
        for (size_t i = 0; i < sections.size() && i < 4; ++i)
        {
            auto d = std::make_unique<DiceButton> (juce::String::fromUTF8 (secTips[i]));
            const int kind = secKinds[i];
            d->onClick = [this, kind] { proc.dice (kind); };
            addAndMakeVisible (*d);
            secDice.push_back (std::move (d));
        }
    }

    bpm.attach (s, "bpm", "TEMPO");
    bpm.setAccent (concrete);
    addAndMakeVisible (bpm);

    // sekvenser-fliken
    rootBox.addItemList ({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    rootAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "root", rootBox);
    addAndMakeVisible (rootBox);
    gateK.attach (s, "gate", "GATE"); gateK.setAccent (sodium); addAndMakeVisible (gateK);
    swingK.attach (s, "swing", "SWING"); swingK.setAccent (sodium); addAndMakeVisible (swingK);
    glappK.attach (s, "glapp", "GLAPP"); glappK.setAccent (concrete); addAndMakeVisible (glappK);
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

    // STÖK-fliken
    stokSections.push_back ({ "SKEV", juce::String::fromUTF8 ("böj vågen"), {},
        { setup (veckK, "veck", "VECK", sodium), setup (skevK, "skev", "SKEV", sodium), setup (fmK, "fm", "FM", sodium) } });
    stokSections.push_back ({ "KROSS", "lo-fi", {},
        { setup (bitsK, "bits", "BITAR", cold), setup (decimK, "decim", "DECIMERA", cold) } });
    stokSections.push_back ({ "EKO", "ping-pong dub", {},
        { setup (ekoSendK, "ekosend", "SÄNDNING", concrete), setup (ekoFbK, "ekofb", "ÅTERKOPPL.", concrete),
          setup (ekoTonK, "ekoton", "TON", concrete), setup (ekoWobK, "ekowob", "WOBBLE", concrete), setup (ekoLvlK, "ekolvl", "NIVÅ", concrete) } });
    stokSections.push_back ({ "SLAG", juce::String::fromUTF8 ("pump i takt"), {},
        { setup (slagK, "slag", "DJUP", sodium), setup (slagRelK, "slagrel", "SLÄPP", sodium) } });
    ekoTid.addItemList ({ "1/16", "1/8", "3/16", "1/8T", "5/16", "1/4", "3/8", "1/2" }, 1);
    ekoTidAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, "ekotid", ekoTid);
    addAndMakeVisible (ekoTid);

    // tärningar på STÖK-panelerna (skapas efter panelerna)
    {
        const int stokKinds[] = { KolvProcessor::DiceFold, KolvProcessor::DiceCrush, KolvProcessor::DiceEcho, KolvProcessor::DiceSlag };
        const char* stokTips[] = { "Slumpa veck, skev och FM", "Slumpa krossen", "Slumpa ekot", "Slumpa slaget" };
        for (size_t i = 0; i < stokSections.size() && i < 4; ++i)
        {
            auto d = std::make_unique<DiceButton> (juce::String::fromUTF8 (stokTips[i]));
            const int kind = stokKinds[i];
            d->onClick = [this, kind] { proc.dice (kind); };
            addChildComponent (*d);
            stokDice.push_back (std::move (d));
        }
    }

    const char* tabNames[] = { "SEKVENSER", "BANOR 1–4", "BANOR 5–8", "STÖK" };
    for (int t = 0; t < 4; ++t)
    {
        auto& b = tabs[(size_t) t];
        b.setButtonText (juce::String::fromUTF8 (tabNames[t]));
        b.setClickingTogglesState (true);
        b.setRadioGroupId (77);
        b.onClick = [this, t] { showTab (t); };
        addAndMakeVisible (b);
    }
    tabs[0].setToggleState (true, juce::dontSendNotification);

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

    // status: spelar med Bitwig, väntar på play, eller av
    {
        static const char* txt[] = { "tryck SPELA för att starta", "väntar på play i DAW:en", "spelar" };
        const int sc = statusCode();
        g.setColour (sc == 2 ? sodium : muted);
        g.setFont (juce::FontOptions (10.5f, sc == 2 ? juce::Font::bold : juce::Font::plain));
        juce::String t = juce::String::fromUTF8 (txt[sc]);
        if (sc == 2) t = juce::String::fromUTF8 ("▶ ") + t + (proc.followsHost() ? juce::String::fromUTF8 ("  ·  följer DAW:ens play/stopp") : juce::String());
        else if (sc == 1) t = juce::String::fromUTF8 ("■ ") + t;
        g.drawText (t, statusArea, juce::Justification::centredLeft);
    }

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
    if (tab == 3)
    {
        // kort förklaring under rattarna i varje panel
        static const char* help[] = {
            "VECK viker vågen som en wavefolder.\nSKEV böjer fasen, som en gammal Casio CZ.\nFM låter osc 2 skaka osc 1.",
            "BITAR tar bort upplösning.\nDECIMERA sänker samplerate.\nGrus och knaster som en gammal sampler.",
            "SÄNDNING styr hur mycket som går in i ekot.\nTips: sätt en bana på målet Eko, så kastas enstaka slag in i ekot.",
            "Pumpar ner ljudet på varje fjärdedel, som en kick som trycker undan basen."
        };
        for (size_t i = 0; i < stokSections.size(); ++i)
        {
            const auto& sec = stokSections[i];
            drawPanel (g, sec.area, sec.title, sec.sub);
            if (i < 4)
            {
                g.setColour (muted);
                g.setFont (juce::FontOptions (11.0f));
                g.drawFittedText (juce::String::fromUTF8 (help[i]), sec.area.withTrimmedTop (150).reduced (14, 12),
                                  juce::Justification::topLeft, 6, 1.0f);
            }
        }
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
    if (! proc.followsHost())
    {
        loopButton.setBounds (h.removeFromRight (110).reduced (0, 6));
        h.removeFromRight (8);
    }
    undoButton.setBounds (h.removeFromRight (70).reduced (0, 10));
    h.removeFromRight (6);
    bigDice.setBounds (h.removeFromRight (40).reduced (0, 4));
    h.removeFromRight (12);
    bpm.setBounds (h.removeFromRight (64).withTrimmedTop (-6).withTrimmedBottom (-6));

    // preset-raden mellan loggan och tempot
    h.removeFromLeft (200 + 20);
    h.removeFromRight (16);
    auto pr = h.withHeight (28);
    prevPreset.setBounds (pr.removeFromLeft (28));
    pr.removeFromLeft (4);
    nextPreset.setBounds (pr.removeFromRight (28));
    pr.removeFromRight (4);
    presetBox.setBounds (pr);
    statusArea = h.withTrimmedTop (32).withHeight (16);

    r.reduce (12, 0);
    r.removeFromBottom (12);
    // panelerna upptill är kompakta, så att sekvensern nedtill får plats
    const int knobW = 78, knobH = 80, pad = 12;
    auto row1 = r.removeFromTop (122);
    r.removeFromTop (10);
    auto row2 = r.removeFromTop (122);

    auto layoutSection = [&] (Section& sec, juce::Rectangle<int> area, int extraLeft)
    {
        sec.area = area;
        auto k = area.reduced (pad, 0).withTrimmedTop (30).withTrimmedBottom (8);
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
    filterType.setBounds (filterArea.getX() + pad, filterArea.getY() + 48, comboW, 28);
    row2.removeFromLeft (12);
    scopeArea = row2;

    // nedre delen: flikar + sekvenser eller banor
    r.removeFromTop (10);
    auto tabRow = r.removeFromTop (28);
    const int tabW[] = { 120, 110, 110, 90 };
    for (int t = 0; t < 4; ++t) { tabs[(size_t) t].setBounds (tabRow.removeFromLeft (tabW[t])); tabRow.removeFromLeft (6); }
    r.removeFromTop (8);
    bottomArea = r;

    auto inner = bottomArea.reduced (12, 10).withTrimmedTop (24);
    seqCtrlArea = inner.removeFromLeft (150);
    {
        auto c = seqCtrlArea;
        c.removeFromTop (16);
        auto top = c.removeFromTop (26);
        rootBox.setBounds (top.removeFromLeft (64));
        top.removeFromLeft (6);
        resetButton.setBounds (top);
        c.removeFromTop (6);
        auto kn = c.removeFromTop (86);
        gateK.setBounds (kn.removeFromLeft (50));
        swingK.setBounds (kn.removeFromLeft (50));
        glappK.setBounds (kn.removeFromLeft (50));
    }
    inner.removeFromLeft (8);
    grid.setBounds (inner);

    // banor: fyra per flik
    for (int page = 0; page < 2; ++page)
    {
        auto eu = bottomArea;
        const int w = (eu.getWidth() - 3 * 10) / 4;
        for (int i = 0; i < 4; ++i)
        {
            euclid[(size_t) (page * 4 + i)]->setBounds (eu.removeFromLeft (w));
            eu.removeFromLeft (10);
        }
    }

    // STÖK: fyra paneler i rad
    {
        auto st = bottomArea;
        const int kw = 62, kh = 96;
        for (auto& sec : stokSections)
        {
            const int extra = sec.title == "EKO" ? 80 : 0;
            const int w = pad * 2 + kw * (int) sec.knobs.size() + extra;
            sec.area = st.removeFromLeft (w);
            st.removeFromLeft (10);
            auto k = sec.area.reduced (pad, 0).withTrimmedTop (40);
            if (extra > 0)
            {
                ekoTid.setBounds (k.getX(), k.getY() + 20, extra - 8, 26);
                k.removeFromLeft (extra);
            }
            for (auto* knob : sec.knobs)
                knob->setBounds (k.removeFromLeft (kw).withHeight (kh));
        }
    }

    // tärningar efter panelernas rubriker
    for (size_t i = 0; i < secDice.size(); ++i) placeDice (sections[i], *secDice[i]);
    for (size_t i = 0; i < stokDice.size(); ++i) placeDice (stokSections[i], *stokDice[i]);
    placeDice ({ "SEKVENSER", {}, bottomArea, {} }, patternDice);

    about.setBounds (getLocalBounds());
}

void KolvEditor::placeDice (const Section& sec, DiceButton& d)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)), sec.title, 0.0f, 0.0f);
    const int w = (int) std::ceil (ga.getBoundingBox (0, -1, true).getWidth());
    d.setBounds (sec.area.getX() + 12 + w + 8, sec.area.getY() + 6, 19, 19);
}

int KolvEditor::statusCode() const
{
    if (proc.isRunning()) return 2;
    return proc.followsHost() ? 1 : 0;
}

void KolvEditor::stepPreset (int delta)
{
    const int n = (int) kolv::factoryPresets().size();
    const int cur = proc.currentPreset.load();
    const int next = cur < 0 ? (delta > 0 ? 0 : n - 1) : (cur + delta + n) % n;
    proc.loadPreset (next);
}

void KolvEditor::timerCallback()
{
    // preset-namnet och statusraden följer processorn (också när Bitwig byter preset)
    if (const int cp = proc.currentPreset.load(); cp != shownPreset)
    {
        shownPreset = cp;
        presetBox.setSelectedId (cp >= 0 ? cp + 1 : 0, juce::dontSendNotification);
    }
    if (const int sc = statusCode(); sc != shownStatus) { shownStatus = sc; repaint (statusArea); }

    // efter ett tärningsslag eller ÅNGRA: rita om mönster och banor
    if (const int dc = proc.diceCount.load(); dc != shownDice)
    {
        shownDice = dc;
        presetBox.setTextWhenNothingSelected (juce::String::fromUTF8 ("Slumpat ljud"));
        if (proc.currentPreset.load() < 0) presetBox.setSelectedId (0, juce::dontSendNotification);
        grid.repaint();
        for (auto& v : euclid) v->repaint();
    }
    undoButton.setEnabled (proc.canUndo());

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
    if (tab == 1 || tab == 2)
        for (int i = 0; i < 4; ++i) euclid[(size_t) ((tab - 1) * 4 + i)]->repaint();
    lastPatternVersion = pv;
}

void KolvEditor::showTab (int t)
{
    tab = t;
    const bool seq = t == 0;
    for (juce::Component* c : { (juce::Component*) &grid, (juce::Component*) &rootBox, (juce::Component*) &gateK,
                                (juce::Component*) &swingK, (juce::Component*) &glappK, (juce::Component*) &resetButton })
        c->setVisible (seq);
    for (int i = 0; i < kolv::kEuclid; ++i)
        euclid[(size_t) i]->setVisible ((t == 1 && i < 4) || (t == 2 && i >= 4));
    for (auto& sec : stokSections)
        for (auto* k : sec.knobs) k->setVisible (t == 3);
    for (auto& d : stokDice) d->setVisible (t == 3);
    patternDice.setVisible (t == 0);
    ekoTid.setVisible (t == 3);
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
