# KOLV

Techno-maskin som VST3 och AU för macOS, i stereo. Windows-versionen kommer senare. Syskon till [BETONG](https://github.com/phunkshunz/Betong-VSTi), [ARMERING](https://github.com/phunkshunz/Armering-VSTi) och FUKT.

Hypnotisk, loopad och mörk techno, i gränslandet mellan Plastikman, den svenska loop-techno-vågen och Dubfire. En kolv gör samma slag om och om igen, och kraften bygger på trycket.

Ett plugin från **MASKINHALLEN**. Klicka på loggan uppe till vänster för att läsa om båtvarvet Docklands.

> **Status: steg 3 av 8 klart, plus 100 presets.** Motorn, sekvensern, åtta euklidiska banor, STÖK och presets är klara. KOLV startar och stoppar med Bitwig. Idémotorn, live-funktionerna och den riktiga layouten byggs i nästa steg.

## Ladda ner

https://github.com/phunkshunz/Kolv-VSTi/releases/latest/download/KOLV-macOS.zip

Ladda inte ner via den gröna knappen **Code**. Den ger bara källkoden, inte pluginet.

## Installera på Mac

Dubbelklicka på zip-filen i Hämtade filer. Öppna sedan Terminal och kör:

```
bash ~/Downloads/KOLV/installera.command
```

Starta om Bitwig, eller tryck **Rescan** under Settings › Locations › Plug-ins. Sök på KOLV.

## Så funkar den

**Starta:** tryck **play i Bitwig**. KOLV startar och stoppar med DAW:en och följer dess tempo och position. Det finns ingen egen startknapp. Under preset-rutan står det om KOLV spelar eller väntar på play.

I den fristående appen (KOLV.app) heter knappen **SPELA** och startar KOLV på egen klocka, med ratten TEMPO.

**Presets:** 100 stycken i tio grupper. Välj i rutan uppe i mitten, eller bläddra med ◀ ▶. De syns också i Bitwigs preset-lista. Alla är volymjusterade så att de låter ungefär lika starkt.

| Grupp | Stil |
|---|---|
| HYPNOS | utdraget, minimalt, Plastikman-andning |
| MINUS-KYLA | krispigt, kort och kallt |
| SVENSK LOOP | funkiga loopar, swing och oktavhopp |
| MÖRKER | tunga, rullande, mörka basar |
| ACID | resonans, slides och accenter |
| SKEV | skeva takter, pendel och slump, polyrytm |
| KROSS & GRUS | lo-fi, distat och industriellt |
| DUB & EKO | dub-techno med långa ekon |
| HARDGROOVE | korta, hårda stabs med ratchets |
| KNAS | FM, veck och banor som knuffar på varandra |

**Transponera:** när sekvensern går flyttar en tangent hela mönstret. C3 = ingen ändring.

**Spela själv:** när Bitwig står still kan du spela KOLV med MIDI. Monofonisk, senaste tangenten vinner.
- **Överlappande noter** glider (slide), precis som på en 303.
- **Hård anslag** (velocity 100 eller mer) ger **accent**.

### TÄRNINGAR
Tärningarna slumpar inom presetgruppernas recept, så det blir techno och inte brus. Oftast håller de sig i samma stil som ljudet du har.

- **Stora tärningen** uppe i mitten: SLUMPA ALLT, alltså ett helt nytt ljud och mönster.
- **Vid varje panelrubrik** (RÖST, KOLV, MASKIN och FILTER): slumpar bara den panelen.
- **Vid SEKVENSER:** slumpar hela mönstret, plus gate, swing och glapp.
- **Vid varje sekvenser-rad:** en liten tärning efter radens namn slumpar bara den raden, till exempel bara accenterna eller bara ratchets.
- **På varje bana:** slumpar mål, takt och rytm för just den banan.
- **På STÖK-panelerna:** SKEV, KROSS, EKO och SLAG.
- **ÅNGRA:** backar senaste slaget eller preset-bytet, upp till 30 steg.

### RÖST
- **VÅGFORM:** glider från såg till fyrkant.
- **OKTAV:** -2 till +1.
- **OSC 2, OSC 2 TON och OSC 2 FIN:** en andra oscillator. Lite FIN ger fetare, svävande ljud. TON +7 ger en kvint.
- **SUB:** fyrkant en oktav under.

### FILTER
- **Ladder 24:** fet och rund. **Acid 18:** skrikigare, 303-likt. **Mjuk 12:** öppnare.
- **CUTOFF, RESONANS** och **ENV-MOD** (hur mycket filtret öppnas vid varje ton).
- **DECAY:** hur snabbt filtret stängs igen.
- **ACCENT:** hur mycket accentnoterna sticker ut. Flera accenter i rad laddar upp och skriker mer.
- **TANGENT:** filtret följer tonhöjden.
- **DRIV:** mättnad in i filtret.

### KOLV
- **AMP-DECAY:** hur snabbt tonen dör ut. Längst till höger = **Håll**.
- **SLÄPP:** hur länge tonen ringer efter att du släppt.
- **GLID:** hur lång sliden är.

### MASKIN
- **OLJA:** analog drift. Tonhöjd och filter vandrar lite, så det aldrig blir stelt.
- **ROST:** distorsion. Blir mörkare ju mer du vrider, och botten hålls kvar.
- **VOLYM.**

### SEKVENSER (flik)
Sex rader, och **varje rad har egen längd, egen takt och egen riktning**. Raderna glider mot varandra, så mönstret upprepar sig nästan aldrig. Grundmönstret går på 16, 13, 7, 16, 11 och 9 steg.

Till vänster om varje rad:
- **◀ längd ▶:** 1–32 steg. Du kan också klicka på ett grått steg för att förlänga raden dit.
- **Takt:** klicka för att byta: 1/32, 1/16, 1/8, 1/4, 1/16T, 1/8T, 3/16, 5/16 och 5-del. Högerklick ger 1/16 igen.
- **Riktning:** klicka för att byta: → framåt, ← bakåt, ↔ pendel och ? slump. Högerklick ger framåt igen.

Raderna:
- **TON:** klicka för av/på. Dra upp eller ner för att byta ton (-12 till +24). Högerklick ger grundtonen.
- **ACCENT:** klicka för av/på. Dra i sidled för att måla.
- **SLIDE:** tonen glider in i nästa steg.
- **FILTER-LÅS:** dra upp eller ner för att öppna eller stänga filtret på just det steget. Högerklick nollar.
- **CHANS:** dra upp eller ner för hur ofta steget spelar. Högerklick = alltid.
- **RATCHET:** klicka för 1, 2, 3 eller 4 snabba slag på steget.

Tre rattar till vänster:
- **GATE:** hur länge tonerna ligger.
- **SWING.**
- **GLAPP:** mekaniskt glapp. Tonerna hamnar lite sent, olika mycket varje gång, men aldrig före takten.

**NOLLSTÄLL** ger grundmönstret igen.

### BANOR 1–4 och BANOR 5–8 (flikar)
Åtta euklidiska banor som modulerar ljudet i sin egen rytm, helt oberoende av tonerna.

- **MÅL:**
  - **Cutoff, Resonans, ROST, Decay och Accent.**
  - **Ton:** tonhöjden hoppar, som en zap.
  - **Eko:** kastar enstaka slag in i ekot.
  - **Kross:** lo-fi på slagen.
  - **Veck:** viker vågen på slagen.
  - **Hacka:** hackar volymen.
  - **Rotera nästa:** varje slag vrider nästa banas mönster ett steg. Banorna knuffar på varandra, så rytmen förändras hela tiden.
- **Takt:** egen takt per bana, till exempel 1/16T mot 5/16. Det ger polyrytm på riktigt.
- **STEG, SLAG och ROTERA:** själva rytmen. 5 av 16 eller 4 av 13 är klassiska techno-rytmer.
- **DJUP:** hur mycket. Minus vänder riktningen.
- **DECAY:** hur länge varje puls ringer.

Cirkeln visar rytmen och var banan är just nu.

### STÖK (flik)
- **SKEV:**
  - **VECK** viker vågen, som en wavefolder.
  - **SKEV** böjer fasen, som en gammal Casio CZ.
  - **FM** låter osc 2 skaka osc 1.
- **KROSS:** **BITAR** tar bort upplösning och **DECIMERA** sänker samplerate. Det ger grus som en gammal sampler.
- **EKO:** ping-pong dub-eko i takt. Rattarna är tid, SÄNDNING, ÅTERKOPPLING, TON, WOBBLE och NIVÅ.
- **SLAG:** pumpar ner ljudet på varje fjärdedel, som en kick som trycker undan basen.

### SÄKERHETSVENTIL
Alltid på. En limiter i slutet som gör att KOLV aldrig kan skena eller skära sönder öronen, hur hårt du än kör. Lampan lyser när den tar i.

## Ljudkvalitet
- Oscillatorer med PolyBLEP, i 4x oversampling.
- Zero-delay-feedback ladder-filter som självsvänger snyggt.
- Alla rattar glider mjukt, så det aldrig knastrar när du vrider live.
- Uppmätt: vikta övertoner (aliasing) minst 54 dB under grundtonen, även på höga toner med full ROST.

## Byggplan
1. **Motorn** ✔
2. **Sekvensern och euklidiska banor** ✔
3. **STÖK:** takt och riktning per rad, CHANS, RATCHET, GLAPP, 8 banor med nya mål, SKEV, KROSS, EKO och SLAG ✔
3b. Rörelsen: VARVTAL, LFO:er, A/B-MORF och FASDRIFT
4. Idémotorn: KASTA, tärningar, LÅS, GNISTA, RIKTNING, GRAVITATION och UTMATTNING
5. Minnet och live: SPÅR, FÅNGA, SCENER, AUTOPILOT, TÄNDNING och DRAMATURGI
6. Lyssna och reagera: ÖRAT (sidechain) och GROOVE-TJUVEN
7. Layouten: kolven, varvräknaren och glöden
8. Demo till hemsidan och MASKINHALLEN-NÄTET (100 presets ✔ klart redan)

## Bygga själv

GitHub Actions bygger pluginet automatiskt och lägger upp det som release: en universell Mac-version för Intel och Apple Silicon, macOS 11 Big Sur eller nyare.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```
