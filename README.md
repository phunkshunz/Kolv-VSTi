# KOLV

**Techno-dirigent.** KOLV bygger en hel technolåt medan den spelar: grundmönstret snubblar, muterar och växer över tid, och låten får en båge (intro, groove, spänning, dropp, släpp) utan en enda vers eller refräng.

VST3 och AU för macOS, VST3 för Windows. Syskon till [BETONG](https://github.com/phunkshunz/Betong-VSTi), [ARMERING](https://github.com/phunkshunz/Armering-VSTi) och FUKT. Ett plugin från **MASKINHALLEN** / Phunkshunz AUDIO. Klicka på loggan för att läsa om båtvarvet Docklands.

> **Version 0.5 — tio stilar.**  Dirigenten följer nu tio rytmgrammatiker byggda på dokumenterade produktionsgenomgångar av minimal-technons stora namn. Nästa steg: tidshistorik (spola tillbaka), GILLA-knapp och MIDI-export av hela låten.

## Ladda ner

- Mac: https://github.com/phunkshunz/Kolv-VSTi/releases/latest/download/KOLV-macOS.zip
- Windows: https://github.com/phunkshunz/Kolv-VSTi/releases/latest/download/KOLV-Windows.zip

Ladda inte ner via den gröna knappen **Code**. Den ger bara källkoden.

## Installera på Mac

Dubbelklicka på zip-filen i Hämtade filer. Öppna Terminal och kör:

```
bash ~/Downloads/KOLV/installera.command
```

Starta om Bitwig, eller tryck **Rescan** under Settings › Locations › Plug-ins. Sök på KOLV.

## Så funkar den

Tryck **play i Bitwig**. KOLV följer Bitwigs tempo och position sampelexakt. Hoppar du i tidslinjen räknar KOLV fram exakt hur låten ser ut där, så takt 40 låter alltid likadant för samma SEED. I den fristående appen startar du med **SPELA** och väljer **TEMPO**.

Grundmönstret (126 BPM, Gm7, från *less is more*):

```
          1 . . . 5 . . . 9 . . . 13. . .
KICK      X . . . X . . . X . . . X . . .
HAT       . . X . . . X . . . X . . X O .
CLICK     . . . X . . . X . . X . . . . .
BAS       . X . . . . X . . . . X . . . .
STAB      . . . . . . X . . . . . . . . .
PERC      X . . . .   (5 steg mot 16 — polyrytm)
```

### STIL — rytmgrammatiken

Varje stil har ett grundmönster per spår, en lista över **vilka steg som får fyllas i** när dirigenten muterar, tillåtna polymeter-längder, swing, hur sent saker får snubbla, vilka spår som ändras oftast och vilka bastoner som är tillåtna. Mönstret vandrar bort från grunden och **dras tillbaka** ju längre bort det kommit. Saker försvinner och kommer igen, det är hypnos och inte drift. **AUTO** låter seeden välja stil.

| Stil | Byggd på | Kännetecken |
|---|---|---|
| LESS IS MORE | *less is more*-reelen | luft runt varje click, en stab per takt |
| HYPNOS | Plastikman, *Consumed* | rimshot-cykler på 5 och 12 steg, lätt 909-shuffle, spår som klipps bort en fras och kommer tillbaka |
| SPASTIK | Hawtin perkussivt | 909-hats på varje 16-del med var fjärde sen, tät virvel, tyst öppen hat före halvtakten |
| MINIMAL NATION | Robert Hood | bara trummor, bas och funk; tickande hats, funkig bas |
| PURPOSE MAKER | Jeff Mills-loopen | offbeat öppen hat + ride, rullande 3-stegs toms, ingen swing |
| BASIC CHANNEL | dub-techno | ingen swing, clap på 2 och 4, synkoperad stab i punkterad åttondelsdelay |
| PERLON SKEV | Villalobos-hållet | slagverket spelar melodi med basen, tung shuffle, oregelbundet |
| FASFÖRSKJUTNING | Reich-tekniken (Voigt, Surgeon) | slingor på 15, 12 och 7 steg som glider isär |
| SVENSK LOOP | Stockholm 90-tal | tighta loopade hats, 3-stegs perc, rullande oktavbas |
| INDUSTRI | Birken, Mord, Surgeon | hamrande offbeat-bas, tät metall-click, distad kick |

Underlag: [Sound On Sound om *Consumed*](https://www.soundonsound.com/techniques/classic-tracks-plastikman-consumed), [Attack Magazine: Spastik-stil](https://www.attackmagazine.com/technique/beat-dissected/spastik-style-percussive-techno/), [Attack Magazine: Basic Channel-stil](https://www.attackmagazine.com/technique/beat-dissected/basic-channel-style-dub-techno/), [RBMA: Minimal Nation](https://daily.redbullmusicacademy.com/2019/05/robert-hood-minimal-nation-track-by-track), [MusicRadar: Jeff Mills-909](https://www.musicradar.com/how-to/how-to-program-jeff-mills-style-rolling-tr-909-drums), [FACT om *Alcachofa*](https://factmag.com/2013/10/01/alcachofa-at-10-in-praise-of-ricardo-villalobos-minimal-techno-masterwork), [Wikipedia: Minimal techno](https://en.wikipedia.org/wiki/Minimal_techno). SVENSK LOOP och INDUSTRI bygger på genrens allmänt kända drag, inte på en specifik genomgång. Inget är ljudanalys av låtar, och inga mönster är kopierade från enskilda låtar.

### Reglerna dirigenten följer

- **Kicken är lagen.** Den muteras aldrig. Den tystnar bara i DROPP.
- **En förändring per fras.** FRAS väljer 4, 8, 16 eller 32 takter mellan mutationerna. Det är det som ger hypnosen.
- **Klang ofta, toner sällan.** Klangen vandrar varje takt, basen byter ton högst var fjärde fras och bara inom moll-skalan.
- **Basen hamnar aldrig på kicken.**
- **Polyrytm.** PERC kan bli 3, 5, 7, 9, 11 eller 13 steg lång, CLICK 7, 10, 12 eller 16 och HAT 15 eller 16. Mönstret upprepar sig aldrig exakt.
- **Allt snubblar efter, inget kommer före.** Mikrotajmingen är alltid sen, så allt landar ändå på ettan.

### Rattar

| | |
|---|---|
| **STIL** | Rytmgrammatiken. AUTO = seeden väljer. |
| **SEED** + tärning | Låtens DNA. Samma seed + stil = samma låt. Tärningen ger en ny. |
| **KAOS** | Fler och större mutationer per fras, och snabbare klangvandring. |
| **FRAS** | Takter mellan mutationerna. |
| **LÄNGD** | Låtbågens längd i takter. Efter slutet loopar den från första GROOVE, så den kan gå hela natten. |
| **ENERGI** + AUTO | AUTO: bågen styr. Av: du styr energin själv, live. |
| **SVÄNG** | Swing på udda 16-delar (inte kicken). |
| **PUMP** | Inbyggd sidechain: kicken trycker ner allt annat. |
| **ROT** | Grundton. Eller spela en tangent, så flyttar allt dit. |
| **VOLYM** | Mjuk mättning på mastern. |
| **LÅS** (per spår) | Fryser spåret: inga mutationer, ingen klangvandring. |
| **NIV** (per spår) | Nivå. Dra till noll för att muta. |
| **MIDI UT** | Skickar noterna vidare: trummor kanal 10, bas 1, stab 2. Lägg ARMERING, VALV eller vad som helst efter KOLV i Bitwig. |

## Plugga in egna motorer

Varje spår spelas av en motor som följer `kolv::IEngine` (`src/core/Engines.h`):

```cpp
class MinBas final : public kolv::IEngine { /* prepare, reset, trigger, setMacro, render */ };
rack.setEngine (kolv::Bass, std::make_unique<MinBas>());
```

Makro 0 är alltid "öppenhet" och följer låtens energi. Makro 1–3 är motorspecifika och vandrar långsamt. Det är så basen byggs om lagom över tid.

## Kodens delar

| Fil | Gör |
|---|---|
| `src/core/Styles.h` | De tio stilarna. Lägg till en egen: en rad i tabellen. |
| `src/core/Conductor.h` | Dirigenten: genom, mutationer med gravitation, låtbåge, energi. Ren C++. |
| `src/core/Sequencer.h` | Host-PPQ till sampelexakta händelser. |
| `src/core/Engines.h` | Kick, hat, click, perc, bas, dub-stab med ping-pong-delay. |
| `src/core/Rack.h` | Motorerna, sidechain-pump och master. |
| `tests/render_demo.cpp` | Testar synk, hopp och ljud, och renderar en demo-WAV utan JUCE. |

## Bygga själv

GitHub Actions bygger automatiskt för Mac (Intel och Apple Silicon, macOS 11 Big Sur eller nyare) och Windows.

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Testa kärnan utan JUCE:

```
c++ -std=c++17 -O2 -Isrc tests/render_demo.cpp -o render_demo && ./render_demo demo.wav 7
```
