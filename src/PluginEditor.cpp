#include "PluginEditor.h"
#include "UserLib.h"
#include "KickVerk.h"
#include "Sprak.h"

using namespace KolvColours;

namespace
{
juce::String u8 (const char* s) { return sprak::trU (s); }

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

KolvPanel::KolvPanel (KolvProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    auto& s = proc.apvts;

    seed.attach (s, "seed", "SEED");
    kaos.attach (s, "kaos", "KAOS");
    svaj.attach (s, "svaj", "SVAJ");
    svaj.slider.setTooltip (u8 ("Perc, click och hats får egna toner ur en mörk skala, varje fras kan byta tonart, och allt vandrar sakta som ett band. 0 = rakt."));
    energi.attach (s, "energi", "ENERGI");
    svang.attach (s, "svang", u8 ("SVÄNG"));
    pump.attach (s, "pump", "PUMP");
    volym.attach (s, "volym", "VOLYM");
    tempo.attach (s, "tempo", "TEMPO");
    kaos.setAccent (sodium);
    energi.setAccent (cold);
    pump.setAccent (cold);
    for (auto* k : { &seed, &kaos, &svaj, &energi, &svang, &pump, &volym, &tempo }) addAndMakeVisible (*k);
    svaj.setAccent (concrete);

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
    setupBox (kit, s, "kit");         kitAtt     = std::make_unique<BoxAtt> (s, "kit", kit);
    kit.setTooltip (u8 ("Ljuden från BETONG. AUTO väljer ett kit som passar stilen och byter när stilen vandrar."));
    kitDice.onClick = [this]
    {
        const int k = 1 + juce::Random::getSystemRandom().nextInt (kolv::kNumKits);
        if (auto* prm = proc.apvts.getParameter ("kit"))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) k));
            prm->endChangeGesture();
        }
        proc.refreshSounds();
        setStatus (u8 ("Kit: ") + proc.currentKitName());
        refreshSlots();
    };
    addAndMakeVisible (kitDice);

    bibAtt = std::make_unique<BtnAtt> (s, "egetBib", bibBtn);
    bibBtn.setClickingTogglesState (true);
    bibBtn.setTooltip (u8 ("MITT BIBLIOTEK: tomma spår tar ljud ur din egen mapp med samplingar. KOLV lyssnar på varje ljud och sorterar det till rätt spår. Ny idé ger nya ljud."));
    bibBtn.onClick = [this]
    {
        auto& u = kolv::UserLibrary::get();
        if (bibBtn.getToggleState() && u.count() == 0 && ! u.scanning()) chooseLibrary();
    };
    bibMenuBtn.setTooltip (u8 ("Välj mapp, läs in igen, se vad KOLV hittade"));
    bibMenuBtn.onClick = [this] { libraryMenu(); };
    setupBox (betoning, s, "betoning");
    betoningAtt = std::make_unique<BoxAtt> (s, "betoning", betoning);
    setupBox (byggsatt, s, "byggsatt");
    byggsattAtt = std::make_unique<BoxAtt> (s, "byggsatt", byggsatt);
    byggsatt.setTooltip (u8 ("BYGGSÄTT: hur låtbågen byggs. Klassisk, Trappan, Hypnos, Pendel, Falskt slut, Dubtunnel, Hårt direkt, Smyg, Brandvägg eller Kaosstorm."));
    addAndMakeVisible (byggsatt);
    variation.setTextValueSuffix ("");
    variation.textFromValueFunction = [] (double v) { return juce::String ("VARIATION ") + juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    variation.setColour (juce::Slider::trackColourId, juce::Colour (0xffff8a1f).withAlpha (0.55f));
    variation.setColour (juce::Slider::backgroundColourId, juce::Colour (0xff1d1f22));
    variation.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    variation.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    variationAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, "variation", variation);
    variation.textFromValueFunction = [] (double v) { return juce::String ("VARIATION ") + juce::String (juce::roundToInt (v * 100.0)) + "%"; };
    variation.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 0, 0);
    variation.updateText();
    variation.setTooltip (u8 ("VARIATION: hur olika varje ny båge blir. Delar blir längre eller kortare, byter plats eller hoppas över, och ibland får en hel båge ett annat byggsätt. 0 = samma byggsätt varje gång."));
    addAndMakeVisible (variation);
    betoning.setTooltip (u8 ("BETONING: vilka sextondelar som trycks fram på hat, click och perc. VAR 3:E och VAR 5:E glider mot takten: polyrytmik."));
    addAndMakeVisible (betoning);
    addAndMakeVisible (bibBtn);
    addAndMakeVisible (bibMenuBtn);

    ideaBtn.setButtonText (u8 ("NY IDÉ"));
    ideaBtn.setTooltip (u8 ("En helt ny idé: ny låt, stil, kit och grundton. Den förra sparas, gå tillbaka med pilen."));
    ideaBtn.setColour (juce::TextButton::buttonColourId, sodiumDk);
    ideaBtn.onClick = [this] { setStatus (proc.newIdea()); refreshSlots(); };
    similarBtn.setButtonText ("LIKNANDE");
    similarBtn.setTooltip (u8 ("Samma stil och kit, nytt mönster."));
    similarBtn.onClick = [this] { setStatus (proc.similarIdea()); refreshSlots(); };
    provaBtn.setTooltip (u8 ("PROVA: gör en variant (B) av det som spelar (A). Tryck igen för att växla A/B."));
    provaBtn.onClick = [this] { setStatus (proc.startTrial()); refreshTrial(); refreshSlots(); };
    keepBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x9c\x93"));
    keepBtn.setTooltip (u8 ("Behåll det som spelar"));
    keepBtn.onClick = [this] { setStatus (proc.keepTrial()); refreshTrial(); refreshSlots(); };
    backBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x9c\x95"));
    backBtn.setTooltip (u8 ("Tillbaka till A"));
    backBtn.onClick = [this] { setStatus (proc.revertTrial()); refreshTrial(); refreshSlots(); };
    morfSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    morfSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    morfSlider.setRange (0.0, 1.0, 0.0);
    morfSlider.setValue (1.0, juce::dontSendNotification);
    morfSlider.setTooltip (u8 ("MORF: från A (vänster) till B (höger). Rattarna glider, ljuden byts spår för spår, mönstret byter vid mitten."));
    morfSlider.setColour (juce::Slider::trackColourId, cold);
    morfSlider.onValueChange = [this] { proc.setMorph ((float) morfSlider.getValue()); refreshTrial(); };
    morfSlider.onDragEnd = [this] { refreshSlots(); };
    for (auto* c : std::initializer_list<juce::Component*> { &provaBtn, &keepBtn, &backBtn, &morfSlider }) addAndMakeVisible (c);
    refreshTrial();
    prevBtn.setButtonText (u8 ("◀"));
    prevBtn.setTooltip (u8 ("Förra idén"));
    prevBtn.onClick = [this] { setStatus (proc.stepIdea (-1)); refreshSlots(); };
    nextBtn.setButtonText (u8 ("▶"));
    nextBtn.setTooltip (u8 ("Nästa idé"));
    nextBtn.onClick = [this] { setStatus (proc.stepIdea (1)); refreshSlots(); };
    gnistaBtn.setButtonText ("GNISTA");
    gnistaBtn.setTooltip (u8 ("En oväntad förändring live: nytt ljud på ett spår, en ny bana, eko, kit, kaos eller sväng. Låten fortsätter."));
    gnistaBtn.setColour (juce::TextButton::buttonColourId, coldDk.darker (0.3f));
    gnistaBtn.onClick = [this] { setStatus (proc.gnista()); refreshSlots(); };
    for (auto* b : { &ideaBtn, &similarBtn, &gnistaBtn, &prevBtn, &nextBtn }) addAndMakeVisible (*b);
    stil.setTooltip (u8 ("Rytmgrammatiken dirigenten följer. AUTO: seeden väljer, och med STILVANDRING glider den vidare mellan bågarna."));
    fras.setTooltip (u8 ("Takter mellan mutationerna."));
    langd.setTooltip (u8 ("Takter per låtbåge."));
    rot.setTooltip (u8 ("Grundton. Eller spela en tangent in i KOLV."));
    kanaler.setTooltip (u8 ("MIDI UT: GM-kanaler eller ett spår per kanal (KICK 1 ... STAB 6)."));
    for (auto* b : { &stil, &fras, &langd, &rot, &kanaler, &kit }) addAndMakeVisible (*b);

    for (auto* b : { &energiAuto, &spela, &midiUt, &multiUt, &evighet, &tajt, &stilVandring, &tonVandring })
    {
        b->setClickingTogglesState (true);
        addAndMakeVisible (*b);
    }
    energiAutoAtt   = std::make_unique<BtnAtt> (s, "energiAuto", energiAuto);
    spelaAtt        = std::make_unique<BtnAtt> (s, "spela", spela);
    midiUtAtt       = std::make_unique<BtnAtt> (s, "midiUt", midiUt);
    multiUtAtt      = std::make_unique<BtnAtt> (s, "multiUt", multiUt);
    multiUt.setTooltip (u8 ("PÅ: varje spår får egen utgång i DAW:en (KICK, HAT ...). AV: allt i huvudutgången."));
    evighetAtt      = std::make_unique<BtnAtt> (s, "evighet", evighet);
    tajtAtt         = std::make_unique<BtnAtt> (s, "tajt", tajt);
    baraMidi.setClickingTogglesState (true);
    addAndMakeVisible (baraMidi);
    baraMidiAtt     = std::make_unique<BtnAtt> (s, "baraMidi", baraMidi);
    baraMidi.setTooltip (u8 ("PÅ: KOLV blir en ren sekvenser. Ljudet tystas och noterna går ut som MIDI till dina egna instrument."));
    tajt.setTooltip (u8 ("PÅ: allt slår rakt på rutnätet (bara SVÄNG svänger) och HAT, CLICK och PERC går i 16 steg. AV: KOLVs mikrotajming, gung och polymeter."));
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

        auto& eb = egenBtn[(size_t) i];
        eb.setButtonText ("EGEN");
        eb.setClickingTogglesState (true);
        eb.setTooltip (u8 ("PÅ: spåret spelar dina egna 16 steg. Klicka i rutnätet för att sätta steg, högerklick (eller shift) för accent. AV: KOLV bygger mönstret."));
        addAndMakeVisible (eb);
        egenAtt[(size_t) i] = std::make_unique<BtnAtt> (s, "egen" + juce::String (i), eb);

        auto& lb = lenBox[(size_t) i];
        lb.addItem ("AUTO", 1);
        for (int n = 3; n <= 32; ++n) lb.addItem (juce::String (n), n - 1);
        lb.setTooltip (u8 ("Spårets längd i steg. Olika längder på olika spår glider isär och möts igen: polyrytmik. AUTO = stilen bestämmer."));
        addAndMakeVisible (lb);
        lenAtt[(size_t) i] = std::make_unique<BoxAtt> (s, "len" + juce::String (i), lb);

        auto& k = levelKnob[(size_t) i];
        k.attach (s, "lvl" + juce::String (i), "NIV");
        k.setAccent (laneColour (i));
        addAndMakeVisible (k);
        auto& tk = tonKnob[(size_t) i];
        tk.attach (s, "ton" + juce::String (i), "TON");
        tk.setAccent (concrete);
        tk.slider.setTooltip (u8 ("Stäm spåret: ner till två oktaver under, upp till en över. Dubbelklick = noll."));
        addAndMakeVisible (tk);
        auto& tt = tatKnob[(size_t) i];
        tt.attach (s, "tat" + juce::String (i), juce::String::fromUTF8 ("TÄTHET"));
        tt.setAccent (laneColour (i));
        tt.slider.setTooltip (u8 ("TÄTHET: mitten = som dirigenten vill. Vänster tunnar ut (betonade slag blir kvar), höger fyller luckorna med spökslag."));
        addAndMakeVisible (tt);
        auto& ek = ekoKnob[(size_t) i];
        ek.attach (s, "eko" + juce::String (i), "EKO");
        ek.setAccent (cold);
        addAndMakeVisible (ek);
        for (auto* k : { &tk, &tt, &ek, &levelKnob[(size_t) i] }) k->rad = true;   // kompakt: namnet står överst i kolumnen

        auto& sb = slotBtn[(size_t) i];
        sb.setTooltip (u8 ("Välj ljud: från kitet, ett eget ur biblioteket, KOLVs synt eller valfri VST3/AU"));
        sb.onClick = [this, i] { slotMenu (i); };
        addAndMakeVisible (sb);

        auto& lk = likeBtn[(size_t) i];
        lk.setButtonText (juce::String::fromUTF8 ("\xe2\x89\x88"));
        lk.setTooltip (u8 ("LIKNANDE: ett ljud som låter nästan som det här, ur KOLVs ljud och ditt eget bibliotek. Tryck igen för nästa."));
        lk.onClick = [this, i]
        {
            if (proc.rack.isLoaded (i)) { setStatus (u8 ("LIKNANDE fungerar på ljud, inte på pluggar.")); return; }
            if (proc.similarLaneSound (i)) setStatus (u8 (kolv::laneName (i)) + u8 (" liknande: ") + proc.laneSoundName (i));
            else setStatus (u8 ("Hittade inget liknande ljud för ") + u8 (kolv::laneName (i)) + u8 (" (synten har inga grannar)."));
            refreshSlots();
        };
        addAndMakeVisible (lk);

        auto& dc = soundDice[(size_t) i];
        dc.setTooltip (u8 ("Nytt ljud av samma sort på ") + u8 (kolv::laneName (i)));
        dc.setColour (laneColour (i));
        dc.onClick = [this, i]
        {
            if (proc.rack.isLoaded (i))
            {
                const int c = proc.rack.randomize (i, false, 0.25f);
                setStatus (proc.rack.nameOf (i) + u8 (": ") + juce::String (c) + u8 (" rattar knuffade. Ångra finns i menyn."));
                return;
            }
            proc.shuffleLaneSound (i);
            setStatus (u8 (kolv::laneName (i)) + ": " + proc.laneSoundName (i));
            refreshSlots();
        };
        addAndMakeVisible (dc);

        auto& vb = showBtn[(size_t) i];
        vb.setButtonText ("VISA");
        vb.setTooltip (u8 ("Öppna pluggens fönster"));
        vb.onClick = [this, i] { proc.rack.openEditor (i); };
        addAndMakeVisible (vb);

        auto& fb = fxBtn[(size_t) i];
        fb.setTooltip (u8 ("Effektplats: lägg FUKT, KULVERT, FRÄS eller valfri effekt efter spårets ljud"));
        fb.onClick = [this, i] { fxMenu (i); };
        addAndMakeVisible (fb);

        for (int m = 0; m < 4; ++m)
        {
            auto& mb = macroBtn[(size_t) i][(size_t) m];
            mb.setButtonText ("M" + juce::String (m + 1));
            mb.onClick = [this, i, m] { macroClicked (i, m); };
            addAndMakeVisible (mb);
        }
    }

    // ---- flikar ----
    const char* tabNames[4] = { "DIRIGENT", "BANOR", "STÖK", "GROOVE" };
    for (int t = 0; t < 4; ++t)
    {
        auto& b = tabBtn[(size_t) t];
        b.setButtonText (u8 (tabNames[t]));
        b.setClickingTogglesState (false);
        b.onClick = [this, t] { showTab (t); };
        addAndMakeVisible (b);
    }
    for (int k = 0; k < kolv::kBanor; ++k)
    {
        auto bp = std::make_unique<BanaPanel> (proc, k);
        bp->onDice = [this, k] { proc.randomizeBana (k); setStatus (u8 ("Bana ") + juce::String (k + 1) + u8 (" slumpad.")); };
        addChildComponent (*bp);
        banaPanels.push_back (std::move (bp));
    }
    banorDice.setButtonText (u8 ("SLUMPA BANOR"));
    banorDice.setTooltip (u8 ("Nya banor efter receptet: 3–5 igång, olika mål, spår och takter."));
    banorDice.onClick = [this] { setStatus (proc.randomizeBanor()); };
    addChildComponent (banorDice);

    // GROOVE: GLAPP (mikrotiming per spår) + TOMRUM (luft och perfekt otakt)
    luft.attach (s, "luft", "LUFT"); otakt.attach (s, "otakt", "OTAKT"); troghet.attach (s, "troghet", u8 ("TRÖGHET")); bana.attach (s, "bana", "BANA");
    luft.setAccent (cold); otakt.setAccent (sodium); troghet.setAccent (sodium); bana.setAccent (cold);
    luft.slider.setTooltip (u8 ("TOMRUM: tar bort slag men behåller kicken, accenterna och taktslagen. Groovet byggs av det som saknas."));
    otakt.slider.setTooltip (u8 ("PERFEKT OTAKT: varje plats i takten får ett eget litet fel, samma varje takt. Som en noga inspelad människa."));
    troghet.slider.setTooltip (u8 ("GLAPP TRÖGHET: slag efter slag på samma spår kommer allt senare, som en tung hand."));
    bana.slider.setTooltip (u8 ("GLAPP BANA: timingen kretsar långsamt över åtta takter, olika för varje spår."));
    {
        const char* ln[kolv::kLanes] = { "KICK", "HAT", "CLICK", "PERC", "BAS", "STAB" };
        for (int i = 0; i < kolv::kLanes; ++i)
        {
            drag[(size_t) i].attach (s, "drag" + juce::String (i), u8 (ln[i]));
            drag[(size_t) i].setAccent (i == 0 ? concrete : sodium);
            drag[(size_t) i].slider.setTooltip (u8 ("DRAG: flytta spåret före (minus) eller efter (plus) rutnätet, i millisekunder."));
            addChildComponent (drag[(size_t) i]);
        }
        for (auto* k : { &luft, &otakt, &troghet, &bana }) addChildComponent (*k);
        juce::StringArray names; for (auto& g : KolvProcessor::gungMallar()) names.add (u8 (g.name));
        gungBox.addItemList (names, 1);
        gungBox.setTextWhenNothingSelected (u8 ("GUNG ..."));
        gungBox.setTooltip (u8 ("Färdiga gung: ställer in DRAG, LUFT, OTAKT, TRÖGHET och BANA på en gång."));
        setupBox (navBox, s, "nav");
        navAtt = std::make_unique<BoxAtt> (s, "nav", navBox);
        navBox.setTooltip (u8 ("NAV: lyssna på BETONG. KOLV svänger med BETONGs swing och släp, och PUMP och MULLER viker undan där BETONGs kick slår. PÅ + TYST KICK: KOLVs egen kick tystnar, BETONG har kicken. Slå på NAV i BETONG också. Grön prick = KOLV hör BETONG."));
        addChildComponent (navBox);
        gungBox.onChange = [this]
        {
            const int i = gungBox.getSelectedItemIndex();
            if (i < 0) return;
            proc.applyGung (i);
            setStatus (u8 ("GUNG: ") + u8 (KolvProcessor::gungMallar()[(size_t) i].name) + " · " + u8 (KolvProcessor::gungMallar()[(size_t) i].info));
        };
        addChildComponent (gungBox);
    }

    kross.attach (s, "kross", "KROSS");
    skev.attach (s, "skev", "SKEV");
    ekoFb.attach (s, "ekoFb", u8 ("ÅTERKOPPLING"));
    ekoTon.attach (s, "ekoTon", "TON");
    ekoNiv.attach (s, "ekoNiv", u8 ("NIVÅ"));
    kross.setAccent (sodium); skev.setAccent (cold);
    // MÖRKERSTEGET: hård, mörk, fläskig master
    muller.attach (s, "muller", "MULLER");
    tryck.attach (s, "tryck", "TRYCK");
    morker.attach (s, "morker", u8 ("MÖRKER"));
    muller.setAccent (cold); tryck.setAccent (sodium); morker.setAccent (concrete);
    muller.slider.setTooltip (u8 ("Kicken genom ett mörkt betongrum, bara basen kvar och duckad av kicken: mullret under hård techno."));
    tryck.slider.setTooltip (u8 ("Kicken klipps hårt, allt annat parallellkomprimeras och mättas, och mastern pressas. Mer = fläskigare och tätare."));
    morker.slider.setTooltip (u8 ("Allt utom kicken tappar sin gnistrande diskant. Mörka hattar, mörk perc, inget glatt."));
    for (auto* k : { &kross, &skev, &ekoFb, &ekoTon, &ekoNiv, &muller, &tryck, &morker }) addChildComponent (*k);
    setupBox (ekoTid, s, "ekoTid"); ekoTidAtt = std::make_unique<BoxAtt> (s, "ekoTid", ekoTid);
    addChildComponent (ekoTid);

    addChildComponent (about);
    if (KolvProcessor::isDemo) setupDemo();
    setSize (1260, 640);
    showTab (0);
    refreshSlots();
    startTimerHz (30);
}

KolvPanel::~KolvPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

// ---------------- demo ----------------
void KolvPanel::setupDemo()
{
    std::vector<juce::Component*> l { &seed, &dice, &kitDice, &kit, &rot, &fras, &langd, &kanaler, &pump, &midiUt, &baraMidi, &multiUt, &evighet, &stilVandring,
                                      &tonVandring, &learnBtn, &gillaBtn, &angraBtn, &exportBtn, &gnistaBtn, &banorDice,
                                      &skev, &ekoFb, &ekoTon, &ekoNiv, &ekoTid, &muller, &tryck, &morker };
    for (int i = 0; i < kolv::kLanes; ++i)
    {
        l.push_back (&soundDice[(size_t) i]);
        l.push_back (&likeBtn[(size_t) i]);
        l.push_back (&slotBtn[(size_t) i]);
        l.push_back (&fxBtn[(size_t) i]);
        l.push_back (&showBtn[(size_t) i]);
        for (auto& mb : macroBtn[(size_t) i]) l.push_back (&mb);
    }
    for (auto& bp : banaPanels) l.push_back (bp.get());
    l.push_back (&bibBtn);
    l.push_back (&provaBtn);
    l.push_back (&bibMenuBtn);
    demoLocked = l;

    const auto tip = u8 ("Finns i fullversionen");
    for (auto* c : demoLocked)
    {
        c->setEnabled (false);
        c->setAlpha (0.35f);
        if (auto* k = dynamic_cast<Knob*> (c)) k->slider.setTooltip (tip);
        else if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (c)) t->setTooltip (tip);
    }

    // NY IDÉ och LIKNANDE ger oändligt med låtar, så i demon sitter köpknappen där
    ideaBtn.setVisible (false);
    similarBtn.setVisible (false);
    buyBtn.setButtonText (u8 ("KÖP FULLVERSION"));
    buyBtn.setTooltip (u8 ("Lås upp allt i KOLV: €20, eller alla 13 maskiner för €89"));
    buyBtn.setColour (juce::TextButton::buttonColourId, sodium);
    buyBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::black);
    buyBtn.onClick = [] { juce::URL ("https://payhip.com/b/byKko").launchInDefaultBrowser(); };
    addAndMakeVisible (buyBtn);
    prevBtn.setTooltip (u8 ("Förra demo-låten"));
    nextBtn.setTooltip (u8 ("Nästa demo-låt"));
    status = u8 ("DEMO: 5 låtar, byt med pilarna. Vrid på KAOS, ENERGI, SVÄNG, NIV, EKO och KROSS. Resten finns i fullversionen.");
}

void KolvPanel::paintOverChildren (juce::Graphics& g)
{
    if (! KolvProcessor::isDemo || about.isVisible()) return;
    for (auto* c : demoLocked)
    {
        if (! c->isVisible() || c->getWidth() < 12) continue;
        // litet hänglås i övre högra hörnet
        const auto b = c->getBounds().toFloat();
        const float w = 8.0f, h = 6.0f;
        juce::Rectangle<float> body (b.getRight() - w - 1.0f, b.getY() + 5.0f, w, h);
        g.setColour (sodium);
        g.fillRoundedRectangle (body, 1.2f);
        juce::Path shackle;
        shackle.addCentredArc (body.getCentreX(), body.getY(), w * 0.32f, w * 0.38f, 0.0f,
                               -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (shackle, juce::PathStrokeType (1.3f));
    }
}

void KolvPanel::showTab (int t)
{
    tab = juce::jlimit (0, 3, t);
    for (int i = 0; i < 4; ++i)
        tabBtn[(size_t) i].setColour (juce::TextButton::buttonColourId, i == tab ? sodiumDk : raised);
    const bool d = tab == 0, b = tab == 1, st = tab == 2;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &seed, &kaos, &svaj, &energi, &svang, &pump, &volym, &dice, &stil, &fras, &langd, &rot, &kanaler, &kit,
                                &kitDice, &energiAuto, &midiUt, &multiUt, &evighet, &tajt, &baraMidi, &stilVandring, &tonVandring, &learnBtn, &gillaBtn, &angraBtn, &exportBtn,
                                &bibBtn, &bibMenuBtn, &betoning, &byggsatt, &variation })
        c->setVisible (d);
    tempo.setVisible (d && proc.isStandalone());
    spela.setVisible (d && proc.isStandalone());
    for (auto& bp : banaPanels) bp->setVisible (b);
    banorDice.setVisible (b);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &kross, &skev, &ekoFb, &ekoTon, &ekoNiv, &ekoTid, &muller, &tryck, &morker }) c->setVisible (st);
    const bool gr = tab == 3;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &luft, &otakt, &troghet, &bana, &gungBox, &navBox }) c->setVisible (gr);
    for (auto& k : drag) k.setVisible (gr);
    repaint();
}

void KolvPanel::setStatus (const juce::String& s)
{
    status = s;
    repaint (statusArea);
}

// ---------------- racket ----------------
void KolvPanel::refreshSlots()
{
    static const char* macroInfo[] = { "öppenhet (följer energin)", "klang 1", "klang 2", "klang 3" };
    for (int i = 0; i < kolv::kLanes; ++i)
    {
        const bool loaded = proc.rack.isLoaded (i);
        auto& sb = slotBtn[(size_t) i];
        sb.setButtonText ((loaded ? proc.rack.nameOf (i) : proc.laneSoundName (i)).toUpperCase() + u8 (" ▾"));
        sb.setColour (juce::TextButton::buttonColourId, loaded ? coldDk.darker (0.5f)
                                                                : (proc.laneSource (i).isNotEmpty() ? sodiumDk.darker (0.6f) : raised));
        showBtn[(size_t) i].setEnabled (loaded);
        const bool fxOn = proc.rack.isFxLoaded (i);
        fxBtn[(size_t) i].setButtonText (fxOn ? proc.rack.fxName (i).toUpperCase().substring (0, 8) : u8 ("FX ▾"));
        fxBtn[(size_t) i].setColour (juce::TextButton::buttonColourId, fxOn ? coldDk.darker (0.5f) : raised);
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

// KICKVERKSTAD: sex rattar och kickens vågform. Ändringen hörs när man släpper ratten.
class KickVerkPanel : public juce::Component
{
public:
    KickVerkPanel (KolvProcessor& p, int laneIn, std::function<void()> changed) : proc (p), lane (laneIn), onChange (std::move (changed))
    {
        kolv::KickRecipe::fromSource (proc.laneSource (lane), recipe);
        for (int i = 0; i < kolv::KickRecipe::kNum; ++i)
        {
            auto& sl = knobs[(size_t) i];
            sl.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            sl.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            sl.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            sl.setRange (0.0, 1.0, 0.01);
            sl.setValue (recipe[i], juce::dontSendNotification);
            sl.setColour (juce::Slider::rotarySliderFillColourId, KolvColours::sodium);
            sl.onValueChange = [this, i] { recipe[i] = (float) knobs[(size_t) i].getValue(); redraw(); };
            sl.onDragEnd = [this] { apply(); };
            sl.setDoubleClickReturnValue (true, kolv::KickRecipe()[i]);
            addAndMakeVisible (sl);
        }
        slumpa.setButtonText (sprak::trU ("SLUMPA"));
        slumpa.onClick = [this]
        {
            recipe = kolv::KickWorkshop::random (juce::Random::getSystemRandom());
            for (int i = 0; i < kolv::KickRecipe::kNum; ++i) knobs[(size_t) i].setValue (recipe[i], juce::dontSendNotification);
            redraw();
            apply();
        };
        addAndMakeVisible (slumpa);
        setSize (420, 230);
        redraw();
        if (! proc.laneSource (lane).startsWith ("verk:")) apply();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace KolvColours;
        g.fillAll (ground);
        g.setColour (sodium);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (sprak::trU ("KICKVERKSTAD"), 12, 8, 200, 16, juce::Justification::centredLeft);
        g.setColour (muted);
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.0f, juce::Font::plain));
        g.drawText (juce::String (juce::roundToInt (recipe.topHz())) + " > " + juce::String (juce::roundToInt (recipe.bottomHz())) + " Hz  ·  "
                        + juce::String (juce::roundToInt (recipe.lengthSec() * 1000.0f)) + " ms",
                    200, 8, 208, 16, juce::Justification::centredRight);
        // vågformen
        auto w = wave.toFloat();
        g.setColour (line2);
        g.drawRect (w, 1.0f);
        if (! shape.empty())
        {
            juce::Path pth;
            const float mid = w.getCentreY(), hh = w.getHeight() * 0.45f;
            for (size_t i = 0; i < shape.size(); ++i)
            {
                const float x = w.getX() + w.getWidth() * (float) i / (float) (shape.size() - 1);
                const float y = mid - shape[i] * hh;
                if (i == 0) pth.startNewSubPath (x, y); else pth.lineTo (x, y);
            }
            g.setColour (text);
            g.strokePath (pth, juce::PathStrokeType (1.0f));
        }
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        for (int i = 0; i < kolv::KickRecipe::kNum; ++i)
            g.drawText (sprak::trU (kolv::KickRecipe::nameOf (i)), knobs[(size_t) i].getBounds().translated (0, 46).withHeight (12), juce::Justification::centred);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        r.removeFromTop (20);
        wave = r.removeFromTop (80);
        r.removeFromTop (8);
        auto row = r.removeFromTop (46);
        const int kw = (row.getWidth() - 70) / kolv::KickRecipe::kNum;
        for (auto& k : knobs) k.setBounds (row.removeFromLeft (kw).withSizeKeepingCentre (44, 44));
        slumpa.setBounds (row.removeFromRight (64).withSizeKeepingCentre (64, 24));
    }

private:
    void redraw()
    {
        kolv::SampleData d;
        kolv::KickWorkshop::render (recipe, d, 12000.0);   // grov förhandsvisning
        shape.assign (300, 0.0f);
        const int n = juce::jmin (d.length(), 12000);      // första sekunden
        for (int i = 0; i < n; ++i) { auto& v = shape[(size_t) (i * 300 / juce::jmax (1, n))]; v = std::abs (d.L[(size_t) i]) > std::abs (v) ? d.L[(size_t) i] : v; }
        repaint();
    }
    void apply()
    {
        if (proc.rack.isLoaded (lane)) proc.rack.unload (lane);
        proc.setLaneSource (lane, recipe.toSource());
        if (onChange) onChange();
    }

    KolvProcessor& proc;
    int lane;
    std::function<void()> onChange;
    kolv::KickRecipe recipe;
    std::array<juce::Slider, kolv::KickRecipe::kNum> knobs;
    juce::TextButton slumpa;
    juce::Rectangle<int> wave;
    std::vector<float> shape;
};

void KolvPanel::slotMenu (int lane)
{
    auto& lib = kolv::SampleLibrary::get();
    const bool loaded = proc.rack.isLoaded (lane);
    const auto src = proc.laneSource (lane);
    const auto names = lib.names();

    juce::PopupMenu m;
    m.addSectionHeader (u8 (kolv::laneName (lane)) + u8 ("  ·  kit ") + proc.currentKitName());
    m.addItem (10, u8 ("Från kitet"), true, ! loaded && src.isEmpty());
    m.addItem (11, u8 ("KOLVs synt"), true, ! loaded && src == "synt");
    {
        juce::PopupMenu old;
        for (int i = 0; i < kolv::kNumAcidRecipes; ++i)
            old.addItem (2000 + i, u8 (kolv::acidRecipes()[i].name), true,
                         ! loaded && src.startsWith ("kolv:" + juce::String (i) + ":"));
        m.addSubMenu (u8 ("Gamla KOLV-synten"), old);
    }
    m.addItem (12, u8 ("Slumpa ett nytt ljud av samma sort"));
    if (lane == kolv::Kick || lane == kolv::Perc) m.addItem (15, u8 ("KICKVERKSTAD..."), true, ! loaded && src.startsWith ("verk:"));
    m.addItem (13, u8 ("Liknande ljud"), ! loaded && ! src.startsWith ("kolv:") && src != "synt");
    const auto mine = kolv::UserLibrary::get().idsIn (lane);
    {
        juce::PopupMenu sub;
        for (int i = 0; i < juce::jmin (400, mine.size()); ++i)
            sub.addItem (5000 + i, kolv::UserLibrary::displayName (mine[i]), true, ! loaded && src == mine[i]);
        if (mine.isEmpty()) sub.addItem (14, u8 ("Läs in ditt bibliotek..."));
        sub.addSeparator();
        sub.addItem (16, u8 ("Ladda egen WAV..."));
        m.addSubMenu (u8 ("Ditt bibliotek (") + juce::String (mine.size()) + ")", sub);
    }
    m.addSeparator();
    for (const auto& cat : kolv::kSampleCategories)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < names.size(); ++i)
            if (kolv::SampleLibrary::categoryOf (names[i]) == cat.prefix)
                sub.addItem (1000 + i, kolv::SampleLibrary::displayName (names[i]), true, ! loaded && src == names[i]);
        m.addSubMenu (u8 (cat.name), sub);
    }
    m.addSeparator();
    addPluginItems (m, false);
    m.addItem (1, u8 ("Ladda VST3/AU..."));
    if (loaded)
    {
        m.addSeparator();
        m.addItem (20, u8 ("Knuffa pluggens rattar lite"));
        m.addItem (21, u8 ("Slumpa pluggens rattar vilt"));
        m.addItem (22, u8 ("Ångra slumpen"), proc.rack.canUndoRandom (lane, false));
        m.addItem (23, u8 ("Koppla M1–M4 automatiskt"));
        m.addItem (2, u8 ("Ta bort pluggen ") + proc.rack.nameOf (lane));
    }

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&slotBtn[(size_t) lane]), [this, lane, names, mine] (int r)
    {
        if (handlePluginItem (lane, false, r)) return;
        auto backToSound = [this, lane] { if (proc.rack.isLoaded (lane)) proc.rack.unload (lane); };
        if (r == 2) { proc.rack.unload (lane); refreshSlots(); return; }
        if (r == 10) { backToSound(); proc.setLaneSource (lane, {}); refreshSlots(); return; }
        if (r == 11) { backToSound(); proc.setLaneSource (lane, "synt"); refreshSlots(); return; }
        if (r >= 2000 && r < 2000 + kolv::kNumAcidRecipes)
        {
            backToSound();
            proc.setLaneSource (lane, "kolv:" + juce::String (r - 2000) + ":" + juce::String (1 + juce::Random::getSystemRandom().nextInt (999)));
            setStatus (u8 (kolv::laneName (lane)) + ": " + proc.laneSoundName (lane) + u8 (". Tärningen ger nya varianter."));
            refreshSlots();
            return;
        }
        if (r == 13) { likeBtn[(size_t) lane].triggerClick(); return; }
        if (r == 14) { chooseLibrary(); return; }
        if (r == 16) { chooseOwnSound (lane); return; }
        if (r == 15)
        {
            auto panel = std::make_unique<KickVerkPanel> (proc, lane, [this] { refreshSlots(); });
            juce::CallOutBox::launchAsynchronously (std::move (panel), slotBtn[(size_t) lane].getScreenBounds(), nullptr);
            return;
        }
        if (r >= 5000 && r - 5000 < mine.size())
        {
            backToSound();
            proc.setLaneSource (lane, mine[r - 5000]);
            setStatus (u8 (kolv::laneName (lane)) + ": " + proc.laneSoundName (lane));
            refreshSlots();
            return;
        }
        if (r == 12) { backToSound(); proc.shuffleLaneSound (lane); setStatus (u8 (kolv::laneName (lane)) + ": " + proc.laneSoundName (lane)); refreshSlots(); return; }
        if (r >= 1000 && r - 1000 < names.size())
        {
            backToSound();
            proc.setLaneSource (lane, names[r - 1000]);
            setStatus (u8 (kolv::laneName (lane)) + ": " + proc.laneSoundName (lane));
            refreshSlots();
            return;
        }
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
            if (f != juce::File()) loadPlugin (lane, false, f);
        });
    });
}

namespace
{
juce::File pluginDir()
{
   #if JUCE_MAC
    return juce::File ("~/Library/Audio/Plug-Ins/VST3");
   #else
    return juce::File ("C:\\Program Files\\Common Files\\VST3");
   #endif
}
juce::String pluginPattern()
{
   #if JUCE_MAC
    return "*.vst3;*.component";
   #else
    return "*.vst3";
   #endif
}
} // namespace

void KolvPanel::loadPlugin (int lane, bool fx, const juce::File& f)
{
    const auto err = fx ? proc.rack.loadFxFile (lane, f) : proc.rack.loadFile (lane, f);
    if (err.isNotEmpty()) { setStatus (err); refreshSlots(); return; }
    if (fx) setStatus (f.getFileNameWithoutExtension() + u8 (" ligger nu efter ") + u8 (kolv::laneName (lane)) + u8 (". FX-menyn: VISA, knuffa eller slumpa rattarna."));
    else
    {
        const int linked = proc.rack.autoLink (lane);
        setStatus (f.getFileNameWithoutExtension() + u8 (" spelar nu ") + u8 (kolv::laneName (lane))
                   + (linked > 0 ? u8 (". ") + juce::String (linked) + u8 (" rattar kopplade till M1–M4 automatiskt: dirigenten och banorna rör dem.")
                                 : u8 (". Tryck M1–M4 och vrid en ratt för att koppla dirigenten.")));
    }
    refreshSlots();
}

// Favoriter (de senast använda) och MASKINHALLENS syskon, för snabb laddning
void KolvPanel::addPluginItems (juce::PopupMenu& m, bool fx)
{
    juce::PopupMenu fav, sib;
    const auto favs = HostRack::Favorites::load (fx);
    for (int i = 0; i < favs.size(); ++i) fav.addItem (3000 + i, favs[i]->name);
    const auto sibs = HostRack::findSiblings (fx);
    for (int i = 0; i < sibs.size(); ++i) sib.addItem (4000 + i, sibs[i].getFileNameWithoutExtension());
    m.addSubMenu (u8 ("Favoriter"), fav, favs.size() > 0);
    m.addSubMenu (u8 ("MASKINHALLEN"), sib, sibs.size() > 0);
}

bool KolvPanel::handlePluginItem (int lane, bool fx, int r)
{
    if (r >= 3000 && r < 3100)
    {
        const auto favs = HostRack::Favorites::load (fx);
        if (r - 3000 >= favs.size()) return true;
        const auto err = proc.rack.loadDescription (lane, *favs[r - 3000], {}, fx);
        if (err.isEmpty() && ! fx) proc.rack.autoLink (lane);
        setStatus (err.isEmpty() ? favs[r - 3000]->name + u8 (" laddad.") : err);
        refreshSlots();
        return true;
    }
    if (r >= 4000 && r < 4100)
    {
        const auto sibs = HostRack::findSiblings (fx);
        if (r - 4000 < sibs.size()) loadPlugin (lane, fx, sibs[r - 4000]);
        return true;
    }
    if (r == 20 || r == 21)
    {
        const int c = proc.rack.randomize (lane, fx, r == 20 ? 0.25f : 1.0f);
        setStatus (juce::String (c) + u8 (" rattar ") + (r == 20 ? u8 ("knuffade") : u8 ("slumpade")) + u8 (". Ångra finns i menyn."));
        return true;
    }
    if (r == 22) { proc.rack.undoRandom (lane, fx); setStatus (u8 ("Slumpen ångrad.")); return true; }
    if (r == 23)
    {
        const int c = proc.rack.autoLink (lane);
        setStatus (c > 0 ? juce::String (c) + u8 (" rattar kopplade till M1–M4.") : u8 ("Hittade inga lediga rattar med kända namn. Koppla själv med M1–M4."));
        refreshSlots();
        return true;
    }
    return false;
}

void KolvPanel::fxMenu (int lane)
{
    const bool on = proc.rack.isFxLoaded (lane);
    juce::PopupMenu m;
    m.addSectionHeader (u8 ("EFFEKT PÅ ") + u8 (kolv::laneName (lane)) + (on ? u8 ("  ·  ") + proc.rack.fxName (lane) : juce::String()));
    addPluginItems (m, true);
    m.addItem (1, u8 ("Ladda effekt (VST3/AU)..."));
    if (on)
    {
        m.addSeparator();
        m.addItem (5, u8 ("VISA"));
        m.addItem (20, u8 ("Knuffa rattarna lite"));
        m.addItem (21, u8 ("Slumpa rattarna vilt"));
        m.addItem (22, u8 ("Ångra slumpen"), proc.rack.canUndoRandom (lane, true));
        m.addItem (2, u8 ("Ta bort effekten"));
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&fxBtn[(size_t) lane]), [this, lane] (int r)
    {
        if (handlePluginItem (lane, true, r)) return;
        if (r == 2) { proc.rack.unloadFx (lane); refreshSlots(); return; }
        if (r == 5) { proc.rack.openEditor (lane, true); return; }
        if (r != 1) return;
        chooser = std::make_unique<juce::FileChooser> (u8 ("Välj effekt för ") + u8 (kolv::laneName (lane)), pluginDir(), pluginPattern());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectDirectories,
                              [this, lane] (const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f != juce::File()) loadPlugin (lane, true, f);
        });
    });
}

void KolvPanel::macroClicked (int lane, int macro)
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

void KolvPanel::doLearnMidi()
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

void KolvPanel::doExport()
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
void KolvPanel::refreshTrial()
{
    const bool t = proc.trialActive();
    provaBtn.setButtonText (t ? (proc.morphPos() >= 0.5f ? "B > A" : "A > B") : "PROVA");
    provaBtn.setColour (juce::TextButton::buttonColourId, t ? KolvColours::coldDk : KolvColours::raised);
    keepBtn.setVisible (t);
    backBtn.setVisible (t);
    morfSlider.setVisible (t);
    if (t && ! morfSlider.isMouseButtonDown()) morfSlider.setValue (proc.morphPos(), juce::dontSendNotification);
}

void KolvPanel::chooseLibrary()
{
    auto& u = kolv::UserLibrary::get();
    const auto start = u.folder().isDirectory() ? u.folder() : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    chooser = std::make_unique<juce::FileChooser> (u8 ("Välj mappen med dina samplingar"), start);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
    {
        const auto dir = fc.getResult();
        if (! dir.isDirectory()) return;
        kolv::UserLibrary::get().scan (dir);
        wasScanning = true;
        setStatus (u8 ("Lyssnar igenom ") + dir.getFileName() + u8 ("... KOLV spelar vidare under tiden."));
    });
}

void KolvPanel::libraryMenu()
{
    auto& u = kolv::UserLibrary::get();
    juce::PopupMenu m;
    m.addSectionHeader (u.count() > 0 ? u8 ("Ditt bibliotek: ") + u.folder().getFileName() + "  ·  " + juce::String (u.count()) + u8 (" ljud")
                                      : u8 ("Inget bibliotek inläst ännu"));
    for (int l = 0; l < kolv::kLanes && u.count() > 0; ++l)
        m.addItem (100 + l, juce::String (kolv::UserLibrary::laneWord (l)) + "   " + juce::String (u.countIn (l)), false);
    m.addSeparator();
    m.addItem (1, u8 ("Välj mapp..."), ! u.scanning());
    m.addItem (2, u8 ("Läs in mappen igen"), ! u.scanning() && u.folder().isDirectory());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&bibMenuBtn), [this] (int r)
    {
        auto& lib = kolv::UserLibrary::get();
        if (r == 1) chooseLibrary();
        if (r == 2) { lib.scan (lib.folder()); wasScanning = true; }
    });
}

void KolvPanel::timerCallback()
{
    if (const int ns = proc.navStatus.load (std::memory_order_relaxed); ns != navShown) { navShown = ns; if (navBox.isVisible()) repaint(); }
    for (int l = 0; l < kolv::kLanes; ++l)
    {
        const float f = proc.live.flash[(size_t) l].exchange (0.0f, std::memory_order_relaxed);
        flash[(size_t) l] = juce::jmax (f, flash[(size_t) l] * 0.82f);
    }
    ++blink;
    bool anyLearning = false;
    for (int l = 0; l < kolv::kLanes; ++l) anyLearning |= proc.rack.learning (l) >= 0;
    const int rc = proc.rack.changeCounter.load();
    const int kn = proc.currentKit();
    if (kn != lastKit) { lastKit = kn; refreshSlots(); }
    prevBtn.setEnabled (proc.ideaPosition() > 0);
    nextBtn.setEnabled (proc.ideaPosition() + 1 < proc.ideaCount());
    if (rc != lastRackChange || anyLearning || blink % 30 == 0)
    {
        if (rc != lastRackChange && lastRackChange >= 0) setStatus (u8 ("Kopplad! Dirigenten styr nu den ratten."));
        lastRackChange = rc;
        refreshSlots();
    }
    angraBtn.setEnabled (proc.live.numPins.load() > 0);
    if (blink % 5 == 0) refreshTrial();
    {
        auto& u = kolv::UserLibrary::get();
        const bool sc = u.scanning();
        if (sc && blink % 5 == 0)
            setStatus (u8 ("Lyssnar igenom ditt bibliotek... ") + juce::String (juce::roundToInt (u.scanProgress() * 100.0f)) + " %");
        if (wasScanning && ! sc)
        {
            juce::String t = u8 ("Klart: ") + juce::String (u.count()) + u8 (" ljud. ");
            for (int l = 0; l < kolv::kLanes; ++l) t << kolv::UserLibrary::laneWord (l) << " " << u.countIn (l) << (l < kolv::kLanes - 1 ? "  " : "");
            setStatus (t);
            proc.refreshSounds();
            refreshSlots();
        }
        wasScanning = sc;
    }
    if (tab == 1) for (auto& bp : banaPanels) bp->tick();
    repaint (headerArea);
    repaint (arcArea);
    for (auto& g : gridAreas) repaint (g);
}

void KolvPanel::toggleStep (int lane, int step, bool accent)
{
    uint32_t m = proc.getUserSteps (lane);
    if (proc.apvts.getRawParameterValue ("egen" + juce::String (lane))->load() < 0.5f)
    {
        // första klicket: börja från mönstret som spelas nu (16 steg), och slå på EGEN
        const uint32_t now = proc.live.mask[(size_t) lane].load();
        const int len = juce::jlimit (1, 32, proc.live.length[(size_t) lane].load());
        m = 0;
        for (int i = 0; i < 16; ++i) if ((now >> (i % len)) & 1u) m |= (1u << i);
        if (auto* p = proc.apvts.getParameter ("egen" + juce::String (lane))) p->setValueNotifyingHost (1.0f);
    }
    const uint32_t on = 1u << step, acc = 1u << (16 + step);
    if (accent)
    {
        if (! (m & on)) m |= on | acc;
        else m ^= acc;
    }
    else
    {
        if (m & on) m &= ~(on | acc);
        else m |= on;
    }
    proc.setUserSteps (lane, m);
    repaint (gridAreas[(size_t) lane]);
}

void KolvPanel::chooseOwnSound (int lane)
{
    chooser = std::make_unique<juce::FileChooser> (u8 ("Välj ett ljud för ") + u8 (kolv::laneName (lane)),
                                                   juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this, lane] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        if (proc.rack.isLoaded (lane)) proc.rack.unload (lane);
        proc.setLaneSource (lane, "fil:" + f.getFullPathName());
        setStatus (u8 (kolv::laneName (lane)) + ": " + proc.laneSoundName (lane));
        refreshSlots();
    });
}

void KolvPanel::mouseDown (const juce::MouseEvent& e)
{
    for (int l = 0; l < kolv::kLanes; ++l)
    {
        auto grid = gridAreas[(size_t) l].reduced (0, 12);
        if (! grid.contains (e.getPosition())) continue;
        if (KolvProcessor::isDemo) return;
        const bool own = proc.apvts.getRawParameterValue ("egen" + juce::String (l))->load() > 0.5f;
        const int len = own ? 16 : juce::jlimit (1, 32, proc.live.length[(size_t) l].load());
        const float cell = (float) grid.getWidth() / (float) juce::jmax (16, len);
        const int i = (int) ((float) (e.x - grid.getX()) / cell);
        if (i < 0 || i >= 16) return;
        toggleStep (l, i, e.mods.isPopupMenu() || e.mods.isShiftDown());
        return;
    }

    if (logoArea.contains (e.getPosition()))
    {
        about.setBounds (getLocalBounds());
        about.setVisible (true);
        about.toFront (false);
    }
}

// ---------------- layout ----------------
static constexpr int kRowH = 36, kKnobW = 64;   // en bana (förut 46 hög), rattarna i RAD-läge

void KolvPanel::resized()
{
    auto r = getLocalBounds().reduced (14);
    headerArea = r.removeFromTop (56);   // kompakt (förut 64)
    logoArea = headerArea.withWidth (120);
    {
        auto ideas = headerArea.withTrimmedLeft (120 + 342).withWidth (460).withSizeKeepingCentre (460, 40);
        ideaBtn.setBounds (ideas.removeFromLeft (100));
        ideas.removeFromLeft (5);
        similarBtn.setBounds (ideas.removeFromLeft (82).reduced (0, 4));
        ideas.removeFromLeft (5);
        gnistaBtn.setBounds (ideas.removeFromLeft (68).reduced (0, 4));
        ideas.removeFromLeft (5);
        prevBtn.setBounds (ideas.removeFromLeft (30).reduced (0, 4));
        ideas.removeFromLeft (3);
        nextBtn.setBounds (ideas.removeFromLeft (30).reduced (0, 4));
        ideas.removeFromLeft (8);
        auto trialRow = ideas.removeFromLeft (124);
        auto top = trialRow.reduced (0, 4);
        provaBtn.setBounds (top.removeFromLeft (64));
        top.removeFromLeft (4);
        keepBtn.setBounds (top.removeFromLeft (26));
        top.removeFromLeft (4);
        backBtn.setBounds (top.removeFromLeft (26));
        morfSlider.setBounds (provaBtn.getX() - 4, trialRow.getBottom() - 2, 132, 14);
        buyBtn.setBounds (ideaBtn.getX(), ideaBtn.getY() + 4, similarBtn.getRight() - ideaBtn.getX(), ideaBtn.getHeight() - 8);
    }
    r.removeFromTop (6);
    arcArea = r.removeFromTop (40);
    r.removeFromTop (6);
    lanesArea = r.removeFromTop (6 * kRowH + 12 + 12);
    r.removeFromTop (6);
    controlsArea = r;

    auto lanes = lanesArea.reduced (10, 6);
    laneHead = lanes.removeFromTop (12);
    for (int i = 0; i < kolv::kLanes; ++i)
    {
        auto row = lanes.removeFromTop (kRowH);
        laneRows[(size_t) i] = row;

        auto slot = row.removeFromRight (466).reduced (0, (kRowH - 26) / 2);
        slotBtn[(size_t) i].setBounds (slot.removeFromLeft (122));
        slot.removeFromLeft (4);
        soundDice[(size_t) i].setBounds (slot.removeFromLeft (24).withSizeKeepingCentre (22, 22));
        slot.removeFromLeft (2);
        likeBtn[(size_t) i].setBounds (slot.removeFromLeft (22).withSizeKeepingCentre (22, 22));
        slot.removeFromLeft (4);
        fxBtn[(size_t) i].setBounds (slot.removeFromLeft (62));
        slot.removeFromLeft (4);
        showBtn[(size_t) i].setBounds (slot.removeFromLeft (48));
        slot.removeFromLeft (6);
        for (int m = 0; m < 4; ++m)
        {
            macroBtn[(size_t) i][(size_t) m].setBounds (slot.removeFromLeft (38));
            slot.removeFromLeft (4);
        }

        row.removeFromRight (8);
        levelKnob[(size_t) i].setBounds (row.removeFromRight (kKnobW).reduced (0, 3));
        row.removeFromRight (2);
        ekoKnob[(size_t) i].setBounds (row.removeFromRight (kKnobW).reduced (0, 3));
        row.removeFromRight (2);
        tonKnob[(size_t) i].setBounds (row.removeFromRight (kKnobW).reduced (0, 3));
        row.removeFromRight (2);
        tatKnob[(size_t) i].setBounds (row.removeFromRight (kKnobW).reduced (0, 3));
        row.removeFromRight (8);
        row.removeFromLeft (64);
        lockBtn[(size_t) i].setBounds (row.removeFromLeft (44).withSizeKeepingCentre (44, 22));
        row.removeFromLeft (4);
        egenBtn[(size_t) i].setBounds (row.removeFromLeft (46).withSizeKeepingCentre (46, 22));
        row.removeFromLeft (4);
        lenBox[(size_t) i].setBounds (row.removeFromLeft (62).withSizeKeepingCentre (62, 22));
        row.removeFromLeft (8);
        gridAreas[(size_t) i] = row;
    }

    auto c = controlsArea.reduced (12, 10);
    {
        auto tabs = c.removeFromTop (24);
        for (auto& b : tabBtn) { b.setBounds (tabs.removeFromLeft (96).reduced (0, 1)); tabs.removeFromLeft (6); }
        banorDice.setBounds (tabs.removeFromRight (130).reduced (0, 1));
    }
    c.removeFromTop (8);
    statusArea = c.removeFromBottom (18);
    {
        auto bc = c;
        const int w = bc.getWidth() / kolv::kBanor;
        for (auto& bp : banaPanels) bp->setBounds (bc.removeFromLeft (w).reduced (3, 0));
    }
    {
        auto sc = c.withTrimmedTop (10);
        auto place = [&] (juce::Component& k) { k.setBounds (sc.removeFromLeft (92).withHeight (110)); };
        place (kross); place (skev);
        sc.removeFromLeft (40);
        auto tidCol = sc.removeFromLeft (120);
        ekoTid.setBounds (tidCol.withHeight (26).translated (0, 30));
        place (ekoFb); place (ekoTon); place (ekoNiv);
        sc.removeFromLeft (40);
        place (muller); place (tryck); place (morker);
        stokArea = c;
    }
    {
        auto gc = c.withTrimmedTop (26);
        grooveArea = c;
        auto place = [&] (juce::Component& k) { k.setBounds (gc.removeFromLeft (86).withHeight (110)); };
        auto col = gc.removeFromLeft (150);
        gungBox.setBounds (col.withHeight (26).translated (0, 30));
        navBox.setBounds (col.withHeight (26).translated (0, 72).withTrimmedLeft (14));
        gc.removeFromLeft (20);
        place (luft); place (otakt);
        gc.removeFromLeft (30);
        place (troghet); place (bana);
        gc.removeFromLeft (30);
        for (auto& k : drag) place (k);
    }

    const int kw = 80;
    auto knobs = c.removeFromLeft (kw * (proc.isStandalone() ? 8 : 7));
    auto knobRow = knobs.removeFromTop (110);
    auto place = [&] (Knob& k) { k.setBounds (knobRow.removeFromLeft (kw).reduced (4, 0)); };
    {
        auto seedCol = knobRow.removeFromLeft (kw);
        seed.setBounds (seedCol.reduced (4, 0));
        dice.setBounds (seedCol.getRight() - 22, seedCol.getY(), 20, 20);
    }
    place (kaos);
    place (svaj);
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
    for (auto* b : { &stil, &kit, &fras, &langd, &rot, &kanaler })
    {
        auto line = boxes.removeFromTop (28);
        line.removeFromLeft (64);
        if (b == &kit)
        {
            kitDice.setBounds (line.removeFromRight (24).withSizeKeepingCentre (22, 22));
            line.removeFromRight (4);
        }
        b->setBounds (line.reduced (0, 2));
        boxes.removeFromTop (4);
    }

    c.removeFromLeft (16);
    auto toggles = c.removeFromLeft (140);
    {
        auto line = toggles.removeFromTop (28).reduced (0, 2);
        evighet.setBounds (line.removeFromLeft (line.getWidth() / 2 - 2));
        line.removeFromLeft (4);
        tajt.setBounds (line);
        toggles.removeFromTop (4);
    }
    for (auto* b : { &stilVandring, &tonVandring })
    {
        b->setBounds (toggles.removeFromTop (28).reduced (0, 2));
        toggles.removeFromTop (4);
    }
    {
        auto line = toggles.removeFromTop (28).reduced (0, 2);
        midiUt.setBounds (line.removeFromLeft (line.getWidth() / 2 - 2));
        line.removeFromLeft (4);
        multiUt.setBounds (line);
        toggles.removeFromTop (4);
    }
    {
        auto line = toggles.removeFromTop (28).reduced (0, 2);
        bibMenuBtn.setBounds (line.removeFromRight (26));
        line.removeFromRight (3);
        bibBtn.setBounds (line);
    }
    toggles.removeFromTop (4);
    betoning.setBounds (toggles.removeFromTop (28).reduced (0, 2));

    c.removeFromLeft (16);
    auto actions = c;
    for (auto* b : { &learnBtn, &gillaBtn, &angraBtn })
    {
        b->setBounds (actions.removeFromTop (28).reduced (0, 2));
        actions.removeFromTop (4);
    }
    {
        // EXPORT MIDI och BARA MIDI delar rad
        auto line = actions.removeFromTop (28).reduced (0, 2);
        exportBtn.setBounds (line.removeFromLeft (line.getWidth() / 2 + 8));
        line.removeFromLeft (4);
        baraMidi.setBounds (line);
        actions.removeFromTop (4);
    }
    byggsatt.setBounds (actions.removeFromTop (28).reduced (0, 2));
    actions.removeFromTop (4);
    variation.setBounds (actions.removeFromTop (28).reduced (0, 2));

    about.setBounds (getLocalBounds());
}

// ---------------- ritning ----------------
void KolvPanel::paint (juce::Graphics& g)
{
    g.fillAll (ground);
    paintHeader (g, headerArea);
    paintArc (g, arcArea);
    paintLanes (g, lanesArea);

    drawPanel (g, controlsArea, {});
    {
        auto sub = controlsArea.reduced (12, 10).removeFromTop (24).withTrimmedLeft (3 * 102 + 10).withTrimmedRight (tab == 1 ? 140 : 0);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f));
        const char* help[4] = { "en förändring per fras · KAOS ger fler · LÅS fryser · tärningen ger ny låt · GILLA fäster",
                                "åtta euklidiska banor rycker i ljudet i egen takt · M1–M4 styr även dina VST:er · tärning per bana",
                                "KROSS och SKEV på allt utom kicken · EKO: sändning per spår med EKO-ratten, eller kasta med en bana",
                                "GLAPP: mikrotiming per spår · TOMRUM: luft och perfekt otakt · allt på noll = rakt som förut" };
        g.drawText (u8 (help[tab]), sub, juce::Justification::centredRight, true);
    }
    if (tab == 2)
    {
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (u8 ("STÖK"), kross.getBounds().withY (stokArea.getY()).withHeight (10).withWidth (200), juce::Justification::centredLeft);
        g.drawText (u8 ("MÖRKERSTEGET"), muller.getBounds().withY (stokArea.getY()).withHeight (10).withWidth (240), juce::Justification::centredLeft);
        g.drawText (u8 ("DUB-EKO"), ekoTid.getBounds().withY (stokArea.getY()).withHeight (10).withWidth (300), juce::Justification::centredLeft);
        g.drawText (sprak::tr ("TID"), ekoTid.getBounds().translated (0, -14).withHeight (12), juce::Justification::centredLeft);
    }
    if (tab == 3)
    {
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (u8 ("GUNG"), gungBox.getBounds().withY (grooveArea.getY() + 10).withHeight (10), juce::Justification::centredLeft);
        g.drawText (u8 ("TOMRUM"), luft.getBounds().withY (grooveArea.getY() + 10).withHeight (10).withWidth (200), juce::Justification::centredLeft);
        g.drawText (u8 ("GLAPP"), troghet.getBounds().withY (grooveArea.getY() + 10).withHeight (10).withWidth (200), juce::Justification::centredLeft);
        g.drawText (u8 ("DRAG PER SPÅR (ms)"), drag[0].getBounds().withY (grooveArea.getY() + 10).withHeight (10).withWidth (300), juce::Justification::centredLeft);
        g.setColour (navShown == 2 ? juce::Colour (0xff5fd36a) : (navShown == 1 ? juce::Colour (0xff7a6a3a) : juce::Colour (0xff2c2c2c)));
        g.fillEllipse ((float) gungBox.getX(), (float) navBox.getBounds().getCentreY() - 4.0f, 8.0f, 8.0f);
    }

    g.setColour (muted);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    auto lbl = [&] (juce::ComboBox& b, const char* t)
    {
        if (! b.isVisible()) return;
        g.drawText (u8 (t), b.getBounds().withX (b.getX() - 64).withWidth (58), juce::Justification::centredRight);
    };
    lbl (stil, "STIL");
    lbl (kit, "KIT");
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

void KolvPanel::paintHeader (juce::Graphics& g, juce::Rectangle<int> r)
{
    auto left = r;
    g.setColour (sodium);
    g.setFont (juce::FontOptions (44.0f, juce::Font::bold).withHorizontalScale (0.85f));
    g.drawText (sprak::tr ("KOLV"), left.removeFromLeft (120), juce::Justification::centredLeft);

    {
        auto sub = left.removeFromLeft (340);
        g.setColour (muted);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (KolvProcessor::isDemo ? sodium : muted);
        g.drawText (u8 (KolvProcessor::isDemo ? "DEMO · TECHNO-DIRIGENT · MASKINHALLEN" : "TECHNO-DIRIGENT · MASKINHALLEN"), sub.removeFromTop (22).withTrimmedTop (6), juce::Justification::bottomLeft);
        const int si = proc.live.style.load();
        g.setColour (cold);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        auto styleLine = sub.removeFromTop (18);
        const juce::String styleName = u8 (styleNameOf (si, proc.learnedName()));
        g.drawText (sprak::tr (styleName), styleLine, juce::Justification::centredLeft);
        const int sw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), styleName);
        g.setColour (sodium);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (u8 ("KIT ") + proc.currentKitName().toUpperCase(), styleLine.withTrimmedLeft (sw + 12), juce::Justification::centredLeft, true);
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
    g.drawText (sprak::tr ("ENERGI"), meter.translated (0, -14), juce::Justification::centredLeft);

    const float cpu = proc.live.cpu.load();
    auto cpuBar = meter.translated (0, 24).withHeight (6);
    g.setColour (raised);
    g.fillRoundedRectangle (cpuBar.toFloat(), 2.0f);
    g.setColour (cpu > 0.7f ? sodium : coldDk);
    g.fillRoundedRectangle (cpuBar.toFloat().withWidth (cpuBar.getWidth() * juce::jlimit (0.0f, 1.0f, cpu)), 2.0f);
    g.setColour (muted);
    g.drawText (sprak::tr ("CPU ") + juce::String (juce::roundToInt (cpu * 100.0f)) + "%", cpuBar.translated (0, 8).withHeight (12), juce::Justification::centredLeft);

    right.removeFromRight (16);
    g.setColour (playing ? phaseColour (phase) : muted);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold).withHorizontalScale (0.9f));
    g.drawText (playing ? u8 (kolv::phaseName ((kolv::Phase) phase)) : u8 ("VÄNTAR PÅ PLAY"),
                right.removeFromTop (38), juce::Justification::bottomRight);
    g.setColour (text);
    g.setFont (juce::FontOptions (11.0f));
    static const char* notes[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    g.drawText (sprak::tr ("TAKT ") + juce::String (bar + 1) + "   ROT " + notes[((proc.live.root.load() % 12) + 12) % 12] + "m",
                right, juce::Justification::topRight);
    // VILLKOR: visar när en fill eller virvelrulle spelas
    if (playing)
    {
        const int f = proc.live.fill.load();
        if (f > 0)
        {
            g.setColour (f == 2 ? phaseColour ((int) kolv::Phase::Drop) : sodium);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText (f == 2 ? u8 ("VIRVEL FÖRE DROPP") : u8 ("FILL"), right.translated (0, 14), juce::Justification::topRight);
        }
    }
}

void KolvPanel::paintArc (juce::Graphics& g, juce::Rectangle<int> r)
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

void KolvPanel::paintLanes (juce::Graphics& g, juce::Rectangle<int> r)
{
    drawPanel (g, r, {});
    // kolumnnamnen, en gång överst (i stället för under varje ratt)
    {
        g.setColour (muted);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        const char* names[4] = { "TÄTHET", "TON", "EKO", "NIV" };
        Knob* ks[4] = { &tatKnob[0], &tonKnob[0], &ekoKnob[0], &levelKnob[0] };
        for (int k = 0; k < 4; ++k)
            g.drawText (sprak::tr (u8 (names[k])), juce::Rectangle<int> (ks[k]->getX(), laneHead.getY(), kKnobW, laneHead.getHeight()), juce::Justification::centredLeft);
    }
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

        const uint32_t cmask = proc.live.condMask[(size_t) l].load (std::memory_order_relaxed);
        const uint32_t rmask = proc.live.rollMask[(size_t) l].load (std::memory_order_relaxed);
        const uint32_t lmask = proc.live.lockMask[(size_t) l].load (std::memory_order_relaxed);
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
                const bool cnd = (cmask >> i) & 1u, rl = (rmask >> i) & 1u;
                auto in = c.reduced (2.0f, 3.0f);
                // villkor: bara nedre halvan fylld (spelar bara ibland)
                if (cnd) { g.drawRoundedRectangle (in, 2.0f, 1.2f); g.fillRoundedRectangle (in.withTrimmedTop (in.getHeight() * 0.5f), 2.0f); }
                else g.fillRoundedRectangle (in, 2.0f);
                // EGEN accent: ett ljust streck överst
                if ((proc.live.accMask[(size_t) l].load (std::memory_order_relaxed) >> i) & 1u)
                {
                    g.setColour (text);
                    g.fillRect (in.getX() + 2.0f, in.getY() + 1.0f, in.getWidth() - 4.0f, 2.0f);
                }
                // steglås: en liten prick i hörnet (egen ton, längd eller ljud)
                if ((lmask >> i) & 1u)
                {
                    g.setColour (text);
                    g.fillEllipse (in.getRight() - 6.0f, in.getY() + 2.0f, 4.0f, 4.0f);
                }
                // rulle: tunna streck över steget
                if (rl)
                {
                    g.setColour (ground.withAlpha (0.8f));
                    for (int q = 1; q <= 2; ++q) g.fillRect (in.getX() + in.getWidth() * q / 3.0f - 0.6f, in.getY() + 2.0f, 1.2f, in.getHeight() - 4.0f);
                }
            }
            if (i == cur)
            {
                g.setColour (text.withAlpha (0.8f));
                g.drawRoundedRectangle (c, 2.5f, 1.2f);
            }
        }
    }
}

//==============================================================================
KolvEditor::KolvEditor (KolvProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    sprak::laddaOm();
    byggPanel();
    sprakKnapp.accent = sodium;
    sprakKnapp.onClick = [this]
    {
        sprak::sattEngelska (! sprak::engelska());
        // bygg om panelen efter klicket, aldrig mitt i det
        juce::Component::SafePointer<KolvEditor> self (this);
        juce::MessageManager::callAsync ([self] { if (self != nullptr) self->byggPanel(); });
    };
    addAndMakeVisible (sprakKnapp);
    if (! KolvProcessor::isDemo) addChildComponent (licensRuta);
    setSize (1260, 640);   // kompakt (förut 740)
}

KolvEditor::~KolvEditor() = default;

void KolvEditor::byggPanel()
{
    panel.reset();
    panel = std::make_unique<KolvPanel> (proc);
    sprak::oversattAllt (*panel);
    addAndMakeVisible (*panel);
    sprakKnapp.toFront (false);
    licensRuta.texter();
    licensRuta.toFront (false);
    sprakKnapp.repaint();
    if (getWidth() > 0) resized();
}

void KolvEditor::resized()
{
    if (panel != nullptr) panel->setBounds (getLocalBounds());
    sprakKnapp.setBounds (14 + 120 + 296, 14 + 8, 38, 14);
    licensRuta.setBounds (getLocalBounds());
    licensRuta.toFront (false);
}
