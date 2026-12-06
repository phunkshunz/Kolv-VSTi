# KOLV

**Techno-dirigent.** KOLV bygger en hel technolåt medan den spelar: grundmönstret snubblar, muterar och växer över tid, och låten får en båge (intro, groove, spänning, dropp, släpp) utan en enda vers eller refräng.

VST3 och AU för macOS, VST3 för Windows. Syskon till [BETONG](https://github.com/phunkshunz/Betong-VSTi), [ARMERING](https://github.com/phunkshunz/Armering-VSTi) och FUKT. Ett plugin från **MASKINHALLEN** / Phunkshunz AUDIO. Klicka på loggan för att läsa om båtvarvet Docklands.

> **Version 1.10 — EGNA STEG + BARA MIDI.** Knappa in egna mönster: klicka i ett spårs rutnät (eller slå på **EGEN**) så spelar spåret dina 16 steg, högerklick eller shift ger accent. Perfekt för en kick som inte går 4/4. **BARA MIDI** gör KOLV till en ren sekvenser: ljudet tystas och noterna går ut som MIDI. **Ladda egen WAV...** i ljudmenyn lägger vilken fil som helst på ett spår. **TAJT** tar nu också bort alla trumrullar på HAT och PERC, och tre slag i ett steg (trioler) blir aldrig av.

> **Version 1.9 — TAJT + RELEASE-ljud.** Ny knapp **TAJT** (på från början): allt slår rakt på rutnätet, bara SVÄNG-ratten svänger, och HAT, CLICK och PERC går i 16 steg (ingen "triolkänsla" av polymeter). Stutter-banan på PERC är av från början. Tre nya stilar: **HARDGROOVE**, **DRUMCODE RULL** och **PEAK RIDE**, plus fyra nya kit (Hardgroove Tape, Drumcode Rull, Peak Ride, Dub Djup). Alla 252 ljud är omputsade (`scripts/polish_library.py`): kickarna har fått anslag och kropp, toms och subbasar övertoner, och inga ljud slutar tvärt. Nivåerna är desamma, så kiten är i balans som förut.

> **Version 1.0 — BETONGS ljud inbyggda.** KOLV låter bra direkt: alla 235 ljud och 44 kit från [BETONG](https://github.com/phunkshunz/Betong-VSTi) ligger i pluginet, och kitet väljs efter stilen. **NY IDÉ** ger en helt ny låt med ett klick, **◀ ▶** bläddrar bland idéerna. Plus allt från 0.9: EVIGHET, 16 stilar, LÄR, racket, GILLA/ÅNGRA och MIDI-export.

> **Version 1.5 — GROOVE (GLAPP + TOMRUM inbyggda).** Ny flik **GROOVE**: **DRAG** per spår (−15 till +40 ms, före eller efter rutnätet), **TRÖGHET** (slag efter slag kommer allt senare), **BANA** (timingen kretsar över åtta takter), **LUFT** (tomrum: tar bort slag men behåller kicken och taktslagen) och **PERFEKT OTAKT** (samma lilla fel på samma plats varje takt). Sex färdiga **GUNG**: RAK, KÖLNSKOLAN, MIKROFUNK, PERFEKT OTAKT, DRAGSPEL och STUDIODUB. Allt på noll = exakt som 1.4 (testat slag för slag).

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

### Snabbstart: NY IDÉ

1. Tryck play i Bitwig.
2. Tryck **NY IDÉ** tills något fastnar. Varje tryck ger ny seed, stil, kit och grundton.
3. Gillar du stilen och ljuden men inte mönstret? Tryck **LIKNANDE**.
4. Ångrar du dig: **◀** går tillbaka till förra idén, **▶** framåt igen. KOLV minns de senaste 64.
5. Byt ett enskilt ljud med **tärningen** bredvid spåret, eller välj ett eget i menyn.
6. **GNISTA** slänger in en oväntad förändring medan låten går: nytt ljud på ett spår, en ny bana, eko, nytt kit, KAOS, SKEV/KROSS eller SVÄNG. Statusraden säger vad som hände.

### LJUD — BETONGS bibliotek

Varje spår spelar ett ljud från BETONGS kit:

| Spår | Ljud från kitet |
|---|---|
| KICK | kicken |
| HAT | stängd hat, öppen hat på accent |
| CLICK | rim |
| PERC | perc A, perc B på accent |
| BAS | basljudet, stämt efter grundtonen |
| STAB | stabben, stämd efter grundtonen, med dub-delay |

- **KIT: AUTO** väljer ett kit som passar stilen (dub-kit till BASIC CHANNEL, smideskit till FASFÖRSKJUTNING osv.) och byter när stilen vandrar. Välj ett eget kit i listan, eller slumpa med tärningen.
- **Knappen på spåret** öppnar menyn: *Från kitet*, *KOLVs synt* (de gamla syntmotorerna), alla ljud sorterade i kategorier, eller *Ladda VST3/AU...*.
- **Tärningen** bredvid spåret ger ett nytt ljud av samma sort.
- **Gamla KOLV-synten** (i ljudmenyn): första KOLVs monofona acid-röst med ladder-filter, accent, 303-slide, ROST och VECK. Tio recept: HYPNOS, MINUS-KYLA, SVENSK LOOP, MÖRKER, ACID, SKEV, KROSS & GRUS, DUB & EKO, HARDGROOVE och KNAS. Bäst på BAS och STAB. Tärningen ger nya varianter av receptet, och M1–M4 vrider filter, resonans, envelope och ROST.
- Dirigentens rattar styr ljuden som vanligt: M1 öppenhet (hur länge ljudet ringer, följer energin), M2 klang, M3 tonhöjd på trummor, M4 drive.

### BANOR — från gamla KOLV

Åtta euklidiska banor som rycker i ljudet i sin egen takt, helt oberoende av mönstret. Fliken **BANOR**.

- **MÅL:** Filter (plus stänger, minus öppnar ett högpass), Ton (tonhopp, zap), Eko-kast (kastar slaget in i dub-ekot), Kross, Hacka, Stutter (2–4 snabba upprepningar av spårets senaste slag), M1–M4 och Rotera nästa.
- **M1–M4** styr spårets makron. Har spåret en inladdad VST med kopplade rattar, så rycker banan i **pluggens rattar**.
- **SPÅR:** vilket spår, eller ALLA.
- **TAKT:** 1/32, 1/16, 1/8, 1/4, 1/16T, 1/8T, 3/16, 5/16 eller 5-del. Olika takter mot varandra ger riktig polyrytm.
- **STEG, SLAG, ROT:** själva rytmen, till exempel 5 slag av 16. **DJUP** (minus vänder) och **DECAY** (hur länge pulsen klingar).
- **Rotera nästa:** varje slag vrider nästa banas rytm ett steg, så banorna knuffar på varandra.
- Tärning per bana, **SLUMPA BANOR** för nya, och **NY IDÉ** slumpar banorna också. Stutter och tonhopp går även ut som MIDI.

### STÖK och EKO

- **KROSS:** lo-fi (bitar och samplerate) på allt utom kicken.
- **SKEV:** bandvobbel, wow och flutter, på allt utom kicken.
- **DUB-EKO:** tempo-synkat ping-pong med TID, ÅTERKOPPLING, TON och NIVÅ. Varje spår har en **EKO**-ratt för sändning, och banorna kan kasta enstaka slag in i ekot.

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
| LOSING CONTROL | Daniel Bell (DBX) | så spartanskt det går: kick, några ticks och en studsande sub |
| GAS | Wolfgang Voigt | stadig kick under dub-svall, nästan inget annat |
| BERGHAIN DUB | Dettmann/Klock-eran | mjuk kick, svängigt rullande, dubackord, hats som byggs på |
| BIRMINGHAM | Regis/Downwards | loopdriven industritechno, hårda offbeats, rullande toms |
| SKIVSPELARE | Brinkmann-idén | samma mönster under två "tonarmar" som glider ur fas |
| ACID MINIMAL | Plastikman/Hood-acid | rullande basgång med oktavsprång, hög resonans |

Underlag: [Sound On Sound om *Consumed*](https://www.soundonsound.com/techniques/classic-tracks-plastikman-consumed), [Attack Magazine: Spastik-stil](https://www.attackmagazine.com/technique/beat-dissected/spastik-style-percussive-techno/), [Attack Magazine: Basic Channel-stil](https://www.attackmagazine.com/technique/beat-dissected/basic-channel-style-dub-techno/), [RBMA: Minimal Nation](https://daily.redbullmusicacademy.com/2019/05/robert-hood-minimal-nation-track-by-track), [MusicRadar: Jeff Mills-909](https://www.musicradar.com/how-to/how-to-program-jeff-mills-style-rolling-tr-909-drums), [FACT om *Alcachofa*](https://factmag.com/2013/10/01/alcachofa-at-10-in-praise-of-ricardo-villalobos-minimal-techno-masterwork), [Wikipedia: Minimal techno](https://en.wikipedia.org/wiki/Minimal_techno), [RA om DBX *Losing Control*](https://ra.co/reviews/24402), [Wikipedia: Gas](https://en.wikipedia.org/wiki/Gas_(musician)), [RA om Dettmann/Klock *Dawning*](https://ra.co/reviews/23588), [6AM-intervju med Regis](https://6amgroup.com/articles/all/in-interview-with-regis), [Wikipedia: Thomas Brinkmann](https://en.wikipedia.org/wiki/Thomas_Brinkmann). SVENSK LOOP och INDUSTRI bygger på genrens allmänt kända drag, inte på en specifik genomgång. Inget är ljudanalys av låtar, och inga mönster är kopierade från enskilda låtar.

### EVIGHET — timmar utan upprepning

Med **EVIGHET** på loopar låten aldrig. När en båge tar slut föds en ny ur seed + varvnummer.

- **STILVANDRING** (med STIL = AUTO): stilen glider över i en granne, ett spår per fras som en DJ-mix. Kicken först, basen sist.
- **TONVANDRING**: grundtonen flyttar en kvart eller kvint mellan bågarna.
- **Primtalscykler** på 7–73 takter vrider klang och sväng. Tillsammans upprepas de först efter tiotusentals takter.
- **Densitetsbudget**: varje fras har ett tak för antal slag (TÄTHET i bågen). Tar ett spår plats måste ett annat lämna.
- **Antirepetition**: har exakt samma fras låtit nyligen tvingas den vidare.

Testat: två timmar ger 94–96 % unika fraser och inget enda upprepat 32-taktsblock.

### LÄR — KOLV analyserar dina loopar

Tryck **LÄR MIDI...** och välj en eller flera MIDI-filer (egna beats, köpta MIDI-paket). KOLV räknar ut hur ofta varje steg spelas per spår, vilka steg som någonsin används, swing, mikrotajming, hur mycket varje spår varierar och vilka bastoner som används. Resultatet blir stilen **LÄRD**, som dirigenten sedan muterar och utvecklar i evigheter. Trummor känns igen på kanal 10 eller på GM-trumnoter; toner under E3 blir bas, över blir ackord. Den lärda stilen sparas med låten.

### RACKET — ladda dina pluggar

Varje spår har en plats till höger. Klicka på ljudknappen (till exempel **RUND MINIMAL ▾**) → **Ladda VST3/AU...** och välj till exempel BETONG för trummorna, ARMERING för basen och VALV för stabben. KOLV spelar då pluggen i stället för ljudet. Välj ett ljud i samma meny för att gå tillbaka. Sidechain-pumpen och nivåerna gäller som vanligt.

- **VISA** öppnar pluggens fönster.
- **M1–M4**: klicka, vrid sedan en ratt i pluggen. Dirigenten tar över den ratten. M1 följer låtens energi (öppnar i SPÄNNING, stänger i DROPP), M2–M4 vandrar långsamt med primtalscykler. Så byggs basen om lagom över tid.
- Pluggarna, deras inställningar och kopplingarna sparas med låten.
- **CPU** visas uppe till höger. Tunga pluggar kostar, så på en äldre Mac räcker det oftast till två eller tre.
- Kraschar en inladdad plugg tar den med sig KOLV (och Bitwig). Alternativet är MIDI UT med **KANALER: ETT PER SPÅR** och pluggarna på egna spår i Bitwig.

### VST per spår: fler möjligheter

- **Effektplats per spår:** knappen **FX ▾** lägger en effekt efter spårets ljud, till exempel FUKT på basen, KULVERT på perc eller FRÄS på hatten. Fungerar både på BETONG-ljuden och på inladdade pluggar.
- **MASKINHALLEN** i menyerna: syskonen som finns installerade laddas med ett klick.
- **Favoriter:** de senaste tolv pluggarna och effekterna du använt.
- **Automatisk koppling:** när du laddar en plugg kopplar KOLV M1–M4 till rattar med lovande namn (cutoff, resonans, decay, mix ...). Dirigenten och banorna rör pluggen direkt.
- **Knuffa** (lite) eller **slumpa** (vilt) pluggens rattar, i menyn eller med tärningen på spåret. Volym, mix och bypass lämnas i fred. **Ångra slumpen** finns i menyn.

### GILLA, ÅNGRA och EXPORT

- **GILLA** fäster det som spelas nu. Från nästa takt kretsar allt kring just detta mönster. Fästena sparas med låten.
- **ÅNGRA** tar bort det senaste fästet.
- **Spola tillbaka**: flytta spelhuvudet i Bitwig. KOLV räknar fram exakt samma takt på samma ställe.
- **EXPORT MIDI...** sparar 64–2048 takter som en MIDI-fil, ett spår per instrument, med tempo.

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
| **MIDI UT** + **KANALER** | Skickar noterna vidare. GM: trummor kanal 10, bas 1, stab 2. ETT PER SPÅR: KICK 1, HAT 2, CLICK 3, PERC 4, BAS 5, STAB 6. |
| **EVIGHET / STILVANDRING / TONVANDRING** | Se ovan. |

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
| `src/core/Styles.h` | De 16 stilarna. Lägg till en egen: en rad i tabellen. |
| `src/core/Learner.h` | LÄR: MIDI-analys till stil. |
| `src/HostRack.h` | Racket: VST3/AU-värd, makrokopplingar. |
| `src/core/Conductor.h` | Dirigenten: genom, mutationer med gravitation, låtbåge, energi. Ren C++. |
| `src/core/Sequencer.h` | Host-PPQ till sampelexakta händelser. |
| `src/core/Engines.h` | Syntmotorerna: kick, hat, click, perc, bas, dub-stab med ping-pong-delay. |
| `src/core/AcidEngine.h` | Gamla KOLV-synten som motor på ett spår. |
| `src/core/SampleEngine.h` | Spelar BETONG-ljud på ett spår, stämmer bas och stab efter tonarten. |
| `src/core/Banor.h` | De åtta euklidiska banorna. |
| `src/core/Kits.h` | De 44 kiten och vilka kit som hör till vilken stil. |
| `src/SampleLib.cpp` | Ljudbiblioteket: avkodar FLAC-filerna i `assets/library`. |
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
