# KOLV

Techno-maskin som VST3 och AU för macOS. Windows-versionen kommer senare. Syskon till [BETONG](https://github.com/phunkshunz/Betong-VSTi), [ARMERING](https://github.com/phunkshunz/Armering-VSTi) och FUKT.

Hypnotisk, loopad och mörk techno, i gränslandet mellan Plastikman, den svenska loop-techno-vågen och Dubfire. En kolv gör samma slag om och om igen, och kraften bygger på trycket.

Ett plugin från **MASKINHALLEN**. Klicka på loggan uppe till vänster för att läsa om båtvarvet Docklands.

> **Status: steg 2 av 8 klart.** Motorn, sekvensern och de euklidiska banorna är klara. Rörelsen, idémotorn, live-funktionerna och den riktiga layouten byggs i nästa steg.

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

**Starta:** tryck **SPELA** uppe till höger. Sekvensern följer DAW:ens tempo och position, annars ratten TEMPO.

**Transponera:** när sekvensern går flyttar en tangent hela mönstret. C3 = ingen ändring.

**Spela själv:** stäng av SPELA och skicka MIDI. Monofonisk, senaste tangenten vinner.
- **Överlappande noter** glider (slide), precis som på en 303.
- **Hård anslag** (velocity 100 eller mer) ger **accent**.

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
Fyra rader, och **varje rad har sin egen längd**. Ändra längden med ◀ ▶, eller klicka på ett grått steg för att förlänga raden dit. När raderna har olika längd glider de mot varandra, så mönstret upprepar sig nästan aldrig. Grundmönstret har till exempel toner på 16 steg, accenter på 13 och slides på 7.

- **TON:** klicka för av/på. Dra upp eller ner för att byta ton (-12 till +24 halvtoner). Högerklick ger grundtonen igen.
- **ACCENT:** klicka för av/på. Dra i sidled för att måla.
- **SLIDE:** tonen glider in i nästa steg.
- **FILTER-LÅS:** dra upp eller ner för att öppna eller stänga filtret på just det steget. Högerklick nollar.
- **GRUNDTON, GATE** (hur länge tonerna ligger) och **SWING**.
- **NOLLSTÄLL:** tillbaka till grundmönstret.

### EUKLIDISKA BANOR (flik)
Fyra banor som modulerar ljudet i sin egen rytm, helt oberoende av tonerna. Noterna går i en rytm, banorna i andra, och tillsammans blir det något nytt.

- **MÅL:** Cutoff, Resonans, ROST, Decay eller Accent.
- **STEG:** banans längd, 1–32.
- **SLAG:** hur många slag som sprids ut så jämnt som möjligt. 5 av 16 eller 4 av 13 är klassiska techno-rytmer.
- **ROTERA:** flyttar mönstret.
- **DJUP:** hur mycket. Minus vänder riktningen, till exempel stänger filtret i stället för att öppna.
- **DECAY:** hur länge varje puls ringer.

Cirkeln visar rytmen och var banan är just nu.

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
3. Rörelsen: VARVTAL, SLAG, LFO:er, A/B-MORF, FASDRIFT, GLAPP och euklidiskt eko
4. Idémotorn: KASTA, tärningar, LÅS, GNISTA, RIKTNING, GRAVITATION och UTMATTNING
5. Minnet och live: SPÅR, FÅNGA, SCENER, AUTOPILOT, TÄNDNING och DRAMATURGI
6. Lyssna och reagera: ÖRAT (sidechain) och GROOVE-TJUVEN
7. Layouten: kolven, varvräknaren och glöden
8. 50 presets, demo till hemsidan och MASKINHALLEN-NÄTET

## Bygga själv

GitHub Actions bygger pluginet automatiskt och lägger upp det som release: en universell Mac-version för Intel och Apple Silicon, macOS 11 Big Sur eller nyare.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```
