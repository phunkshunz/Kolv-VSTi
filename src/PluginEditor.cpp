#include "PluginEditor.h"

using namespace KolvColours;

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

juce::Colour phaseColour (int p)
{
    switch (p)
    {
        case 0:  return concrete;  // INTRO
        case 1:  return cold;      // GROOVE
        case 2:  return sodium;    // SPÄNNING
        case 3:  return line2;     // DROPP
        default: return muted;     // SLÄPP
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

const char* styleNameOf (int idx, const juce::String& learned)
{
    static juce::String keep;
    if (idx >= kolv::kNumStyles) { keep = learned.isNotEmpty() ? learned : u8 ("LÄRD"); return keep.toRawUTF8(); }
    return kolv::styleAt (idx).name;
}
} // namespace

KolvEditor::KolvEditor (KolvProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;

    seed.attach (s, "seed", "SEED");
    kaos.attach (s, "kaos", "KAOS");
    energi.attach (s, "energi", "ENERGI");
    svang.attach (s, "svang", u8 ("SVÄNG"));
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

    setupBox (stil, s, "stil");       stilAtt    = std::make_unique<BoxAtt> (s, "stil", stil);
    setupBox (fras, s, "fras");       frasAtt    = std::make_unique<BoxAtt> (s, "fras", fras);
    setupBox (langd, s, "langd");     langdAtt   = std::make_unique<BoxAtt> (s, "langd", langd);
    setupBox (rot, s, "rot");         rotAtt     = std::make_unique<BoxAtt> (s, "rot", rot);
    setupBox (kanaler, s, "kanaler"); kanalerAtt = std::make_unique<BoxAtt> (s, "kanaler", kanaler);
    stil.setTooltip (u8 ("Rytmgrammatiken dirigenten följer. AUTO: seeden väljer, och med STILVANDRING glider den vidare mellan bågarna."));
    fras.setTooltip (u8 ("Takter mellan mutationerna."));
    langd.setTooltip (u8 ("Takter per låtbåge."));
    rot.setTooltip (u8 ("Grundton. Eller spela en tangent in i KOLV."));
    kanaler.setTooltip (u8 ("MIDI UT: GM-kanaler eller ett spår per kanal (KICK 1 ... STAB 6)."));
    for (auto* b : { &stil, &fras, &langd, &rot, &kanaler }) addAndMakeVisible (*b);

    for (auto* b : { &energiAuto, &spela, &midiUt, &evighet, &stilVandring, &tonVandring })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    energiAutoAtt   = std::make_unique<BtnAtt> (s, "energiAuto", energiAuto);
    spelaAtt        = std::make_unique<BtnAtt> (s, "spela", spela);
    midiUtAtt       = std::make_unique<BtnAtt> (s, "midiUt", midiUt);
    evighetAtt      = std::make_unique<BtnAtt> (s, "evighet", evighet);
    stilVandringAtt = std::make_unique<BtnAtt> (s, "stilVandring", stilVandring);
    tonVandringAtt  = std::make_unique<BtnAtt> (s, "tonVandring", tonVandring);
    energiAuto.setTooltip (u8 ("På: låtens båge styr energin. Av: ENERGI-ratten styr, live."));
    evighet.setTooltip (u8 ("Nya bågar föds i stället för att låten loopar. Går i evigheter utan att upprepa sig."));
    stilVandring.setTooltip (u8 ("Med STIL = AUTO glider stilen över i en granne vid nya bågar, ett spår per fras."));
    tonVandring.setTooltip (u8 ("Grundtonen vandrar en kvart eller kvint vid nya bågar."));
    midiUt.setTooltip (u8 ("Skickar noterna ut ur KOLV."));

    learnBtn.setButtonText (u8 ("LÄR MIDI..."));
    learnBtn.setTooltip (u8 ("Välj en eller flera MIDI-loopar. KOLV räknar fram en egen stil ur dem."));
    gillaBtn.setTooltip (u8 ("Fäst det som spelas nu: från nästa takt kretsar allt kring just detta."));
    angraBtn.setButtonText (u8 ("ÅNGRA"));
    angraBtn.setTooltip (u8 ("Ta bort det senaste fästet."));
    exportBtn.setTooltip (u8 ("Spara hela låten som MIDI-fil, ett spår per instrument."));
    learnBtn.onClick = [this] { doLearnMidi(); };
    gillaBtn.onClick = [this] { proc.requestGilla(); setStatus (u8 ("Fäst! Från nästa takt kretsar allt kring detta.")); };
    angraBtn.onClick = [this] { proc.requestAngra(); setStatus (u8 ("Senaste fästet borttaget.")); };
    exportBtn.onClick = [this] { doExport(); };
    for (auto* b : { &learnBtn, &gillaBtn, &angraBtn, &exportBtn }) addAndMakeVisible (*b);
    gillaBtn.setColour (juce::TextButton::buttonColourId, sodiumDk);

    const bool standalone = proc.isStandalone();
    spela.setVisible (standalone);
    tempo.setVisible (standalone);

    for (int i = 0; i < kolv::kLanes; ++i)
    {
        auto& b = lockBtn[(size_t) i];
        b.setButtonText (u8 ("LÅS"));
        b.setClickingTogglesState (true);
        b.setTooltip (u8 ("Frys spåret: inga mutationer, ingen klangvandring"));
        addAndMakeVisible (b);
        lockAtt[(size_t) i] = std::make_unique<BtnAtt> (s, "las" + juce::String (i), b);

        auto& k = levelKnob[(size_t) i];
        k.attach (s, "lvl" + juce::String (i), "NIV");
        k.setAccent (laneColour (i));
        addAndMakeVisible (k);

        auto& sb = slotBtn[(size_t) i];
        sb.setTooltip (u8 ("Välj ljud: inbyggd motor eller valfri VST3/AU (BETONG, ARMERING, VALV ...)"));
        sb.onClick = [this, i] { slotMenu (i); };
        addAndMakeVisible (sb);

        auto& vb = showBtn[(size_t) i];
        vb.setButtonText ("VISA");
        vb.setTooltip (u8 ("Öppna pluggens fönster"));
        vb.onClick = [this, i] { proc.rack.openEditor (i); };
        addAndMakeVisible (vb);

        for (int m = 0; m < 4; ++m)
        {
            auto& mb = macroBtn[(size_t) i][(size_t) m];
            mb.setButtonText ("M" + juce::String (m + 1));
            mb.onClick = [this, i, m] { macroClicked (i, m); };
            addAndMakeVisible (mb);
        }
    }

    addChildComponent (about);
    setSize (1180, 740);
    refreshSlots();
    startTimerHz (30);
}

KolvEditor::~KolvEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void KolvEditor::setStatus (const juce::String& s)
{
    status = s;
    repaint (statusArea);
}

// ---------------- racket ----------------
void KolvEditor::refreshSlots()
{
    static const char* macroInfo[] = { "öppenhet (följer energin)", "klang 1", "klang 2", "klang 3" };
    for (int i = 0; i < kolv::kLanes; ++i)
    {
        const bool loaded = proc.rack.isLoaded (i);
        auto& sb = slotBtn[(size_t) i];
        sb.setButtonText (loaded ? proc.rack.nameOf (i).toUpperCase() : u8 ("INBYGGD ▾"));
        sb.setColour (juce::TextButton::buttonColourId, loaded ? coldDk.darker (0.5f) : raised);
        showBtn[(size_t) i].setEnabled (loaded);
        for (int m = 0; m < 4; ++m)
        {
            auto& mb = macroBtn[(size_t) i][(size_t) m];
            mb.setEnabled (loaded);
            const bool linked = loaded && proc.rack.linked (i, m);
            const bool learning = loaded && proc.rack.learning (i) == m;
            mb.setColour (juce::TextButton::buttonColourId, learning ? ((blink / 8) % 2 ? sodium : sodiumDk) : (linked ? coldDk : raised));
            mb.setTooltip (linked ? u8 ("M") + juce::String (m + 1) + " (" + u8 (macroInfo[m]) + u8 (") styr: ") + proc.rack.linkName (i, m)
                                  : u8 ("Klicka, vrid sedan en ratt i pluggen: dirigenten tar över den. M1 följer energin."));
        }
    }
}

void KolvEditor::slotMenu (int lane)
{
    juce::PopupMenu m;
    m.addSectionHeader (u8 (kolv::laneName (lane)));
    m.addItem (1, u8 ("Ladda VST3/AU..."));
    m.addItem (2, u8 ("Inbyggd motor"), proc.rack.isLoaded (lane), ! proc.rack.isLoaded (lane));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slotBtn[(size_t) lane]), [this, lane] (int r)
    {
        if (r == 2) { proc.rack.unload (lane); refreshSlots(); return; }
        if (r != 1) return;
       #if JUCE_MAC
        auto dir = juce::File ("~/Library/Audio/Plug-Ins/VST3");
        const juce::String pattern = "*.vst3;*.component";
       #else
        auto dir = juce::File ("C:\\Program Files\\Common Files\\VST3");
        const juce::String pattern = "*.vst3";
       #endif
        chooser = std::make_unique<juce::FileChooser> (u8 ("Välj plugin för ") + u8 (kolv::laneName (lane)), dir, pattern);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectDirectories,
                              [this, lane] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            const auto err = proc.rack.loadFile (lane, f);
            setStatus (err.isEmpty() ? f.getFileNameWithoutExtension() + u8 (" spelar nu ") + u8 (kolv::laneName (lane))
                                      + u8 (". Tryck M1–M4 och vrid en ratt för att koppla dirigenten.")
                                     : err);
            refreshSlots();
        });
    });
}

void KolvEditor::macroClicked (int lane, int macro)
{
    if (! proc.rack.isLoaded (lane)) return;
    if (! proc.rack.linked (lane, macro))
    {
        proc.rack.learn (lane, macro);
        setStatus (u8 ("LÄR M") + juce::String (macro + 1) + u8 (": vrid nu en ratt i ") + proc.rack.nameOf (lane) + u8 (" (VISA öppnar fönstret)."));
        refreshSlots();
        return;
    }
    juce::PopupMenu m;
    m.addSectionHeader (proc.rack.linkName (lane, macro));
    m.addItem (1, u8 ("Koppla om (LÄR)"));
    m.addItem (2, u8 ("Ta bort koppling"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&macroBtn[(size_t) lane][(size_t) macro]), [this, lane, macro] (int r)
    {
        if (r == 1) { proc.rack.unlink (lane, macro); proc.rack.learn (lane, macro); }
        if (r == 2) proc.rack.unlink (lane, macro);
        refreshSlots();
    });
}

void KolvEditor::doLearnMidi()
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Välj MIDI-loopar att lära av"), juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.mid;*.midi");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                          | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc)
    {
        const auto files = fc.getResults();
        if (files.isEmpty()) return;
        setStatus (proc.learnFromFiles (files));
    });
}

void KolvEditor::doExport()
{
    juce::PopupMenu m;
    m.addSectionHeader (u8 ("Hur många takter?"));
    const int opts[] = { 64, 128, 256, 512, 1024, 2048 };
    for (int i = 0; i < 6; ++i)
        m.addItem (i + 1, juce::String (opts[i]) + u8 (" takter (~") + juce::String (juce::roundToInt (opts[i] * 4 * 60.0 / proc.live.bpm.load() / 60.0)) + " min)");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&exportBtn), [this, opts] (int r)
    {
        if (r < 1 || r > 6) return;
        const int bars = opts[r - 1];
        const auto name = "KOLV_seed" + juce::String ((int) proc.apvts.getRawParameterValue ("seed")->load()) + "_" + juce::String (bars) + "takter.mid";
        chooser = std::make_unique<juce::FileChooser> (u8 ("Spara MIDI"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (name), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, bars] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult();
            if (f == juce::File()) return;
            if (! f.hasFileExtension ("mid")) f = f.withFileExtension ("mid");
            const auto err = proc.exportMidi (f, bars);
            setStatus (err.isEmpty() ? u8 ("Sparad: ") + f.getFileName() : err);
        });
    });
}

// ---------------- tid ----------------
void KolvEditor::timerCallback()
{
    for (int l = 0; l < kolv::kLanes; ++l)
    {
        const float f = proc.live.flash[(size_t) l].exchange (0.0f, std::memory_order_relaxed);
        flash[(size_t) l] = juce::jmax (f, flash[(size_t) l] * 0.82f);
    }
    ++blink;
    bool anyLearning = false;
    for (int l = 0; l < kolv::kLanes; ++l) anyLearning |= proc.rack.learning (l) >= 0;
    const int rc = proc.rack.changeCounter.load();
    if (rc != lastRackChange || anyLearning || blink % 30 == 0)
    {
        if (rc != lastRackChange && lastRackChange >= 0) setStatus (u8 ("Kopplad! Dirigenten styr nu den ratten."));
        lastRackChange = rc;
        refreshSlots();
    }
    angraBtn.setEnabled (proc.live.numPins.load() > 0);
    repaint (headerArea);
    repaint (arcArea);
    for (auto& g : gridAreas) repaint (g);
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

// ---------------- layout ----------------
void KolvEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    headerArea = r.removeFromTop (64);
    logoArea = headerArea.withWidth (120);
    r.removeFromTop (8);
    arcArea = r.removeFromTop (58);
    r.removeFromTop (10);
    lanesArea = r.removeFromTop (6 * 50 + 16);
    r.removeFromTop (10);
    controlsArea = r;

    auto lanes = lanesArea.reduced (10, 8);
    for (int i = 0; i < kolv::kLanes; ++i)
    {
        auto row = lanes.removeFromTop (50);
        laneRows[(size_t) i] = row;

        auto slot = row.removeFromRight (372).reduced (0, 12);
        slotBtn[(size_t) i].setBounds (slot.removeFromLeft (140));
        slot.removeFromLeft (6);
        showBtn[(size_t) i].setBounds (slot.removeFromLeft (48));
        slot.removeFromLeft (6);
        for (int m = 0; m < 4; ++m)
        {
            macroBtn[(size_t) i][(size_t) m].setBounds (slot.removeFromLeft (38));
            slot.removeFromLeft (4);
        }

        row.removeFromRight (8);
        levelKnob[(size_t) i].setBounds (row.removeFromRight (52).withSizeKeepingCentre (52, 48).translated (0, 2));
        row.removeFromRight (8);
        row.removeFromLeft (64);
        lockBtn[(size_t) i].setBounds (row.removeFromLeft (44).withSizeKeepingCentre (44, 22));
        row.removeFromLeft (8);
        gridAreas[(size_t) i] = row;
    }

    auto c = controlsArea.reduced (12, 10);
    c.removeFromTop (22); // panelrubrik
    statusArea = c.removeFromBottom (18);

    const int kw = 80;
    auto knobs = c.removeFromLeft (kw * (proc.isStandalone() ? 7 : 6));
    auto knobRow = knobs.removeFromTop (110);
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
        energiAuto.setBounds (e.getX() + 12, e.getBottom() + 4, e.getWidth() - 24, 22);
    }
    place (svang);
    place (pump);
    place (volym);
    if (proc.isStandalone())
    {
        auto t = knobRow.removeFromLeft (kw);
        tempo.setBounds (t.reduced (4, 0));
        spela.setBounds (t.getX() + 8, t.getBottom() + 4, t.getWidth() - 16, 22);
    }

    c.removeFromLeft (16);
    auto boxes = c.removeFromLeft (250);
    for (auto* b : { &stil, &fras, &langd, &rot, &kanaler })
    {
        auto line = boxes.removeFromTop (28);
        line.removeFromLeft (64);
        b->setBounds (line.reduced (0, 2));
        boxes.removeFromTop (4);
    }

    c.removeFromLeft (16);
    auto toggles = c.removeFromLeft (140);
    for (auto* b : { &evighet, &stilVandring, &tonVandring, &midiUt })
    {
        b->setBounds (toggles.removeFromTop (28).reduced (0, 2));
        toggles.removeFromTop (4);
    }

    c.removeFromLeft (16);
    auto actions = c;
    for (auto* b : { &learnBtn, &gillaBtn, &angraBtn, &exportBtn })
    {
        b->setBounds (actions.removeFromTop (28).reduced (0, 2));
        actions.removeFromTop (4);
    }

    about.setBounds (getLocalBounds());
}

// ---------------- ritning ----------------
void KolvEditor::paint (juce::Graphics& g)
{
    g.fillAll (ground);
    paintHeader (g, headerArea);
    paintArc (g, arcArea);
    paintLanes (g, lanesArea);

    drawPanel (g, controlsArea, "DIRIGENT",
               u8 ("en förändring per fras · KAOS ger fler · LÅS fryser · tärningen ger ny låt · GILLA fäster"));

    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    auto lbl = [&] (juce::ComboBox& b, const char* t)
    {
        g.drawText (u8 (t), b.getBounds().withX (b.getX() - 64).withWidth (58), juce::Justification::centredRight);
    };
    lbl (stil, "STIL");
    lbl (fras, "FRAS");
    lbl (langd, "LÄNGD");
    lbl (rot, "ROT");
    lbl (kanaler, "KANALER");

    g.setColour (status.isNotEmpty() ? cold : muted);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (status.isNotEmpty() ? status
                                    : u8 ("Fästen: ") + juce::String (proc.live.numPins.load())
                                          + u8 ("  ·  Spola i Bitwig: samma seed ger alltid samma takt på samma ställe."),
                statusArea, juce::Justification::centredLeft, true);
}

void KolvEditor::paintHeader (juce::Graphics& g, juce::Rectangle<int> r)
{
    auto left = r;
    g.setColour (sodium);
    g.setFont (juce::FontOptions (44.0f, juce::Font::bold).withHorizontalScale (0.85f));
    g.drawText ("KOLV", left.removeFromLeft (120), juce::Justification::centredLeft);

    {
        auto sub = left.removeFromLeft (520);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (u8 ("TECHNO-DIRIGENT · MASKINHALLEN"), sub.removeFromTop (22).withTrimmedTop (6), juce::Justification::bottomLeft);
        const int si = proc.live.style.load();
        g.setColour (cold);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (u8 (styleNameOf (si, proc.learnedName())), sub.removeFromTop (18), juce::Justification::centredLeft);
        if (si < kolv::kNumStyles)
        {
            const auto& st = kolv::styleAt (si);
            g.setColour (muted);
            g.setFont (juce::FontOptions (9.5f));
            g.drawText (u8 (st.origin) + u8 (" · ~") + juce::String (st.bpmHint) + " BPM", sub.removeFromTop (14), juce::Justification::centredLeft, true);
        }
    }

    const bool playing = proc.live.playing.load();
    const int phase = proc.live.phase.load();
    const float energy = proc.live.energy.load();
    const long bar = proc.live.bar.load();

    auto right = r.removeFromRight (440);
    auto meterCol = right.removeFromRight (150);
    auto meter = meterCol.withSizeKeepingCentre (150, 12).translated (0, -8);
    g.setColour (raised);
    g.fillRoundedRectangle (meter.toFloat(), 3.0f);
    g.setColour (phaseColour (phase));
    g.fillRoundedRectangle (meter.toFloat().withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, energy)), 3.0f);
    g.setColour (muted);
    g.setFont (juce::FontOptions (9.5f));
    g.drawText ("ENERGI", meter.translated (0, -14), juce::Justification::centredLeft);

    const float cpu = proc.live.cpu.load();
    auto cpuBar = meter.translated (0, 24).withHeight (6);
    g.setColour (raised);
    g.fillRoundedRectangle (cpuBar.toFloat(), 2.0f);
    g.setColour (cpu > 0.7f ? sodium : coldDk);
    g.fillRoundedRectangle (cpuBar.toFloat().withWidth (cpuBar.getWidth() * juce::jlimit (0.0f, 1.0f, cpu)), 2.0f);
    g.setColour (muted);
    g.drawText ("CPU " + juce::String (juce::roundToInt (cpu * 100.0f)) + "%", cpuBar.translated (0, 8).withHeight (12), juce::Justification::centredLeft);

    right.removeFromRight (16);
    g.setColour (playing ? phaseColour (phase) : muted);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold).withHorizontalScale (0.9f));
    g.drawText (playing ? u8 (kolv::phaseName ((kolv::Phase) phase)) : u8 ("VÄNTAR PÅ PLAY"),
                right.removeFromTop (38), juce::Justification::bottomRight);
    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f));
    static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    g.drawText ("TAKT " + juce::String (bar + 1) + "   ROT " + notes[((proc.live.root.load() % 12) + 12) % 12] + "m",
                right, juce::Justification::topRight);
}

void KolvEditor::paintArc (juce::Graphics& g, juce::Rectangle<int> r)
{
    drawPanel (g, r, {});
    auto a = r.reduced (12, 10);
    {
        auto top = a.removeFromTop (12);
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (u8 ("BÅGE ") + juce::String (proc.live.arc.load() + 1), top, juce::Justification::centredLeft);
        const int nx = proc.live.nextStyle.load();
        if (nx >= 0)
        {
            g.setColour (cold);
            g.drawText (u8 ("MIXAR IN → ") + u8 (styleNameOf (nx, proc.learnedName())), top, juce::Justification::centred);
        }
        g.setColour (muted);
        g.drawText (u8 ("TÄTHET ") + juce::String (proc.live.density.load()) + "/" + juce::String (proc.live.budget.load()),
                    top, juce::Justification::centredRight);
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
            g.drawText (u8 (kolv::phaseName ((kolv::Phase) ph)), blk.reduced (4, 0), juce::Justification::centredLeft, true);
    }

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

        auto name = row.removeFromLeft (64);
        g.setColour (active ? col : muted.withAlpha (0.6f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (u8 (kolv::laneName (l)), name, juce::Justification::centredLeft);
        if (len != 16)
        {
            g.setColour (muted);
            g.setFont (juce::FontOptions (9.0f));
            g.drawText (juce::String (len) + "/16", name.withTrimmedLeft (40), juce::Justification::centredLeft);
        }

        auto grid = gridAreas[(size_t) l].reduced (0, 12).toFloat();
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
