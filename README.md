# KOLV

Techno-maskin som VST3 och AU för macOS, och VST3 för Windows. Syskon till [BETONG](https://github.com/phunkshunz/Betong-VSTi), [ARMERING](https://github.com/phunkshunz/Armering-VSTi) och FUKT.

Hypnotisk, loopad och mörk techno, i gränslandet mellan Plastikman, den svenska loop-techno-vågen och Dubfire. En kolv gör samma slag om och om igen, och kraften bygger på trycket.

Ett plugin från **MASKINHALLEN**. Klicka på loggan uppe till vänster för att läsa om båtvarvet Docklands.

> **Status: steg 1 av 7 – motorn.** Ljudet är klart. Sekvensern, idémotorn, live-funktionerna och den riktiga layouten byggs i nästa steg.

## Ladda ner

Mac: https://github.com/phunkshunz/Kolv-VSTi/releases/latest/download/KOLV-macOS.zip

Windows: https://github.com/phunkshunz/Kolv-VSTi/releases/latest/download/KOLV-Windows.zip

Ladda inte ner via den gröna knappen **Code**. Den ger bara källkoden, inte pluginet.

## Installera på Mac

Dubbelklicka på zip-filen i Hämtade filer. Öppna sedan Terminal och kör:

```
bash ~/Downloads/KOLV/installera.command
```

Starta om Bitwig, eller tryck **Rescan** under Settings › Locations › Plug-ins. Sök på KOLV.

## Installera på Windows

1. Högerklicka på zip-filen och välj **Extrahera alla**.
2. Dubbelklicka på **installera.bat**. Svara **Ja** när Windows frågar om administratör.
3. Säger Windows "Windows skyddade datorn": klicka **Mer info** och sedan **Kör ändå**.
4. Starta om din DAW.

## Så funkar den (steg 1)

**Höra den direkt:** tryck **PROVKÖR** uppe till höger. Då spelar en acid-loop på 16 steg. Den följer DAW:ens tempo, annars ratten TEMPO.

**Spela själv:** skicka MIDI. Monofonisk, senaste tangenten vinner.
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

### SÄKERHETSVENTIL
Alltid på. En limiter i slutet som gör att KOLV aldrig kan skena eller skära sönder öronen, hur hårt du än kör. Lampan lyser när den tar i.

## Ljudkvalitet
- Oscillatorer med PolyBLEP, i 4x oversampling.
- Zero-delay-feedback ladder-filter som självsvänger snyggt.
- Alla rattar glider mjukt, så det aldrig knastrar när du vrider live.
- Uppmätt: vikta övertoner (aliasing) minst 54 dB under grundtonen, även på höga toner med full ROST.

## Byggplan
1. **Motorn** ✔
2. Sekvensern: polymeter, slides, accenter och steg-lås
3. Rörelsen: VARVTAL, SLAG, LFO:er och A/B-MORF
4. Idémotorn: KASTA, tärningar, LÅS, GNISTA och RIKTNING
5. Minnet och live: SPÅR, FÅNGA, SCENER, AUTOPILOT och TÄNDNING
6. Layouten: kolven, varvräknaren och glöden
7. 50 presets och demo till hemsidan

## Bygga själv

GitHub Actions bygger pluginet automatiskt och lägger upp det som release: en universell Mac-version (Intel och Apple Silicon, macOS 11 eller nyare) och en 64-bitars Windows-version.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```
