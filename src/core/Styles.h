#pragma once
// KOLV — STILAR
// Varje stil är en rytmgrammatik: ett grundmönster per spår, VILKA steg som får fyllas i när
// dirigenten muterar, vilka polymeter-längder som är tillåtna, swing, hur sent saker får snubbla,
// vilka spår som muteras oftast och vilka klangtendenser som gäller.
//
// Underlag (dokumenterade produktionsgenomgångar, intervjuer och analyser, inte ljudanalys):
//  * Plastikman/Hawtin "Consumed" (Sound On Sound): 909 med lätt shuffle, 909 som triggar rimshots,
//    cykliska 5- och 12-stegsmönster som öppnar filter, effekter som klipps bort och kommer tillbaka
//    8 takter senare, en tom/conga-"melodi" som öppnas långsamt.
//  * Spastik-stil (Attack Magazine): 909-hats på varje 16-del där var fjärde skjuts sent, tät
//    32-dels-virvel, tyst öppen hat strax före varje halvtakt.
//  * Robert Hood "Minimal Nation" (RBMA) + Wikipedia: "bara trummor, basgångar och funkiga grooves",
//    hitta en groove och stanna i den, inget onödigt.
//  * Jeff Mills-stil (MusicRadar): offbeat öppen hat + ride på samma offbeats, ingen shuffle, variation
//    genom live-ändrad release/tonhöjd.
//  * Basic Channel-stil (Attack Magazine): ingen swing (groovet kommer från delayn), offbeat öppen hat,
//    virvel/clap på 2 och 4, synkoperade ackordstabbar genom punkterad åttondelsdelay, perc på
//    offbeat-16-delar, sidechain-sub.
//  * Villalobos/Perlon (FACT om Alcachofa): slagverket spelar melodi som flätas med basen,
//    oregelbunden placering, groovet etableras långsamt.
//  * Fasförskjutning (Wikipedia: Voigt, Surgeon, Reich-teknik): slingor med olika längd som glider isär.
//  * Daniel Bell "Losing Control" (RA): så spartanskt som dansmusik blir, en filtrerad röst som sub.
//  * Gas (Wikipedia): ständig 4/4-kick under loopar och drönare utan början eller slut.
//  * Dettmann/Klock "Dawning" (RA): 125 BPM, mjuk kick, svängigt rullande, dubackord, hats som byggs på.
//  * Regis (6AM-intervju): loopdriven industritechno, Mills/Clarke-påverkan.
//  * Brinkmann (Wikipedia): modifierade skivor på skivspelare med extra tonarm.
//  * Svensk loop-techno och industri (Lekebusch, Birken, Mord): mindre väldokumenterat — byggt på
//    genrens allmänt kända drag (tighta loopade hats, korta perc-slingor, hamrande offbeat-bas).

#include <cstdint>

namespace kolv
{

struct Style
{
    const char* name;
    const char* origin;
    int bpmHint;
    float swing;       // läggs till användarens SVÄNG
    float microMax;    // hur sent mikrotajmingen får dra (steg)
    // Mönstersträngar, ett tecken per steg. Längden = spårets längd (polymeter).
    //  .  tyst   x  normal   X  stark   g  spöknot   O  öppen hat / accent   l  normal men sen
    //  Bas och perc kan också ha toner: o = oktav, 3 = moll-ters, 5 = kvint, 7 = septima, b = två under
    const char* pattern[6];
    // Var dirigenten FÅR lägga till noter (16 tecken, x = tillåtet). Kick: tomt = rör aldrig.
    const char* slots[6];
    int lens[3][4];         // tillåtna längder för HAT, CLICK, PERC (0 = oanvänd)
    float laneWeight[6];    // hur ofta varje spår muteras
    float opWeight[6];      // rotera, spöknot, mikro, längd, sannolikhet, ton/flytt
    float cutChance;        // chans per fras att ett spår klipps bort en fras (Hawtin-mutes)
    float drive;            // 0..1 kick/bas-distorsion
    float dub;              // 0..1 delay-mängd på stabben
    float bright;           // 0..1 hats ljushet
    float reso;             // 0..1 basens resonans (acid)
    int8_t scale[8];        // bastoner som stilen använder vid tonbyte
    int near[4];            // grannstilar som EVIGHET kan glida över i
};

// Lanes: KICK, HAT, CLICK, PERC, BAS, STAB
inline const Style kStyles[] = {
    { "LESS IS MORE", "126 BPM-reelen: luft mellan varje click", 126, 0.10f, 0.20f,
      { "X...x...x...x...", "..x...x...x..xO.", "...x...x..x.....", "x....", ".x....x....x....", "......x........." },
      { "", "..x.x.x.x.x.xxx.", "...x...x..x.x..x", "x.x.x.x.x.x.x.x.", ".x.x..x..x.x.x.x", "...x..x...x...x." },
      { { 16, 15, 0, 0 }, { 16, 12, 0, 0 }, { 5, 7, 3, 9 } },
      { 0, 3, 2.5f, 2.5f, 1.2f, 0.6f }, { 1, 2, 1.5f, 1, 1, 0.7f },
      0.0f, 0.35f, 0.5f, 0.5f, 0.4f, { 0, 0, 0, 3, 7, 10, 12, -2 }, { 1, 5, 10, 3 } },

    { "HYPNOS", "Plastikman: rimshot-cykler på 5 och 12, lätt shuffle, effekter som klipps", 128, 0.30f, 0.15f,
      { "X...x...x...x...", "..g...g...g...g.", "x....x...x..", "x.x..", "...x......x.....", "..........g....." },
      { "", "..x...x...x...x.", "x.xx.x.x.xx.x.x.", "xxxxxxxxxxxxxxxx", ".x.x..x..x.x.x.x", "..........x....." },
      { { 16, 0, 0, 0 }, { 12, 16, 10, 0 }, { 5, 12, 7, 0 } },
      { 0, 1.5f, 3, 3, 0.8f, 0.3f }, { 0.6f, 1.2f, 1.5f, 1.2f, 0.8f, 0.6f },
      0.5f, 0.2f, 0.7f, 0.35f, 0.4f, { 0, 0, 0, 7, 12, 3, 0, 10 }, { 0, 15, 2, 14 } },

    { "SPASTIK", "Hawtin perkussivt: 16-dels 909-hats, var fjärde sen, tät virvel", 127, 0.0f, 0.15f,
      { "X...x...x...x...", "xxxlxxxOxxxlxxxO", "x.xx..x.xx.x.xxx", "x..x...", ".......x........", "................" },
      { "", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "x.x.x.x.x.x.x.x.", ".x....x....x....", "................" },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 7, 5, 3, 0 } },
      { 0, 2, 3.5f, 2, 0.4f, 0.0f }, { 0.8f, 2, 1.5f, 0.5f, 1.5f, 0.3f },
      0.25f, 0.45f, 0.2f, 0.7f, 0.4f, { 0, 0, 0, 0, 12, 0, 0, 0 }, { 1, 4, 9, 8 } },

    { "MINIMAL NATION", "Robert Hood: bara trummor, bas och funk. Hitta groovet och stanna", 132, 0.20f, 0.10f,
      { "X...x...x...x...", "g.Og.gO.g.Og.gO.", "....x.......x...", "x..x.x", ".x.o..x..5.x..x.", "......g........." },
      { "", "xxx.xxx.xxx.xxx.", "....x...x...x..x", "x.x.x.x.x.x.x.x.", ".xxx.xxx.xxx.xxx", "......x.....x..." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 6, 3, 5, 0 } },
      { 0, 2.5f, 1.5f, 2, 2, 0.4f }, { 0.4f, 1.5f, 1, 0.6f, 1, 1.5f },
      0.1f, 0.4f, 0.3f, 0.55f, 0.4f, { 0, 0, 12, 3, 7, 10, 0, -2 }, { 0, 4, 8, 6 } },

    { "PURPOSE MAKER", "Jeff Mills-loop: offbeat öppen hat + ride, rullande toms, ingen swing", 136, 0.0f, 0.05f,
      { "X...x...x...x...", "..O...O...O...O.", "..g...g...g...g.", "xx.", ".x...x...x...x..", "................" },
      { "", "..x...x...x...x.", "x.x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", ".x.x.x.x.x.x.x.x", "................" },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 3, 6, 5, 0 } },
      { 0, 1, 1.5f, 3.5f, 1, 0.0f }, { 1.5f, 1.5f, 0.3f, 1, 1.2f, 0.5f },
      0.15f, 0.6f, 0.2f, 0.75f, 0.4f, { 0, 0, 0, 0, 12, 7, 0, 0 }, { 3, 8, 9, 2 } },

    { "BASIC CHANNEL", "Dub: ingen swing, offbeat hat, clap 2 och 4, synkoperad stab i punkterad delay", 125, 0.0f, 0.05f,
      { "X...x...x...x...", "..O...O...O...O.", "....x.......x...", ".x.....x.x.....x", "..x.......x.....", "...x......x....." },
      { "", "..x...x...x...x.", "....x.......x...", ".x.x.x.x.x.x.x.x", ".xx..xx..xx..xx.", "..xx..x...xx..x." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 16, 0, 0, 0 } },
      { 0, 0.5f, 0.5f, 2, 1, 2.5f }, { 0.3f, 1, 0.8f, 0, 0.8f, 2.5f },
      0.0f, 0.25f, 0.85f, 0.35f, 0.4f, { 0, 0, 0, 3, 7, 10, 0, 0 }, { 12, 1, 6, 11 } },

    { "PERLON SKEV", "Villalobos-hållet: slagverket spelar melodi med basen, tung shuffle", 124, 0.50f, 0.30f,
      { "X...x...x...x...", "..g..g.g..g...g.", "...x.....x....x.", "x.3x..5.7", ".x.3...x.5...x..", "...........g...." },
      { "", "xxxxxxxxxxxxxxxx", "x.xx.xx.xx.xx.xx", "xxxxxxxxxxxxxxxx", ".xxx.xxx.xxx.xxx", "...x.......x...x" },
      { { 16, 15, 0, 0 }, { 16, 10, 12, 0 }, { 9, 7, 11, 13 } },
      { 0, 2, 2, 3, 1.5f, 0.3f }, { 0.8f, 1.5f, 2, 1, 1, 1.5f },
      0.1f, 0.15f, 0.5f, 0.4f, 0.4f, { 0, 0, 3, 5, 7, 10, 12, -2 }, { 5, 0, 3, 7 } },

    { "FASFÖRSKJUTNING", "Reich-teknik (Voigt, Surgeon): slingor av olika längd glider isär", 130, 0.0f, 0.05f,
      { "X...x...x...x...", "..x...x...x...x", "x..x.x..x...", "x..x.x.", ".x.....x..x.....", "......x........." },
      { "", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".x.x.x.x.x.x.x.x", "...x..x...x...x." },
      { { 15, 16, 17, 0 }, { 12, 10, 14, 0 }, { 7, 5, 9, 11 } },
      { 0, 2, 2, 2.5f, 1, 0.5f }, { 0.5f, 1, 0.5f, 2.5f, 0.5f, 0.5f },
      0.0f, 0.3f, 0.5f, 0.5f, 0.4f, { 0, 0, 0, 7, 3, 12, 0, 0 }, { 1, 0, 5, 2 } },

    { "SVENSK LOOP", "Stockholm 90-tal: tighta loopade hats, 3-stegs perc, rullande oktavbas", 133, 0.15f, 0.10f,
      { "X...x...x...x...", "x.O.x.O.x.O.x.Ox", "....x.......x.x.", "x..", ".xo..xo..xo..xo.", "......x.....x..." },
      { "", "xxxxxxxxxxxxxxxx", "....x...x...x.xx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xx.", "...x..x...x.x..." },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 3, 6, 5, 0 } },
      { 0, 2, 2, 2.5f, 1.5f, 0.8f }, { 1.2f, 1.5f, 0.8f, 0.8f, 1, 1 },
      0.15f, 0.55f, 0.4f, 0.6f, 0.4f, { 0, 0, 12, 0, 7, 10, 3, 0 }, { 4, 3, 9, 2 } },

    { "INDUSTRI", "Birken, Mord, Surgeon: hamrande offbeat-bas, tät metall-click, 3-stegs perc", 138, 0.0f, 0.08f,
      { "X...x...x...x...", "..X...X...X...X.", "x.x.xxx.x.x.xx.x", "x.x", "..x...x...x...x.", "................" },
      { "", "..x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xx.", "..x.......x....." },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 3, 5, 7, 0 } },
      { 0, 1.5f, 3, 3, 1, 0.2f }, { 1.5f, 1.5f, 1, 1, 1.5f, 0.5f },
      0.2f, 0.95f, 0.3f, 0.8f, 0.4f, { 0, 0, 0, 0, 12, 0, 1, 0 }, { 4, 13, 2, 7 } },

    { "LOSING CONTROL", "Daniel Bell (DBX): spartanskt, nästan bara kick och en studsande sub", 128, 0.10f, 0.10f,
      { "X...x...x...x...", "..g.......g.....", "................", "x......", ".......x.x....x.", "................" },
      { "", "..x...x...x...x.", "....x.......x...", "x.x.x.x.x.x.x.x.", ".x.x..xx.x.x..xx", "......x........." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 7, 5, 9, 0 } },
      { 0, 1.5f, 1, 1.5f, 2.5f, 0.3f }, { 0.4f, 1.5f, 1, 0.5f, 0.8f, 1.5f },
      0.05f, 0.15f, 0.3f, 0.3f, 0.8f, { 0, 0, 0, 3, 7, -2, 12, 0 }, { 0, 3, 1, 15 } },

    { "GAS", "Wolfgang Voigt: stadig kick under drönande dub-svall, nästan inget annat", 122, 0.0f, 0.05f,
      { "X...x...x...x...", "................", "................", "................", "................", "x.......x......." },
      { "", "..x...x...x...x.", "", "x...x...x...x...", ".x....x....x....", "x...x...x...x..." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 16, 0, 0, 0 } },
      { 0, 0.5f, 0, 0.5f, 0.3f, 3 }, { 0, 1, 0.5f, 0, 0.5f, 2.5f },
      0.0f, 0.1f, 0.95f, 0.2f, 0.3f, { 0, 0, 0, 0, 7, 0, 0, 0 }, { 12, 5, 1, 0 } },

    { "BERGHAIN DUB", "Dettmann/Klock-tidens dub: mjuk kick, svängigt rullande, dubackord, hats som tillkommer", 125, 0.30f, 0.12f,
      { "X...x...x...x...", "..x...x...x...x.", "......x.......x.", ".x..x.x.", "..x...x...x.....", "...x.......x...." },
      { "", "x.xxx.xxx.xxx.xx", "..x...x...x...xx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xx.", "..xx..x...xx..x." },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 8, 6, 10, 0 } },
      { 0, 3, 1, 1.5f, 1, 2 }, { 0.4f, 2, 1, 0.6f, 0.8f, 2 },
      0.05f, 0.2f, 0.75f, 0.45f, 0.4f, { 0, 0, 0, 3, 7, 10, 0, 0 }, { 5, 11, 3, 6 } },

    { "BIRMINGHAM", "Regis/Downwards: loopdriven industritechno, hårda offbeats, rullande toms", 136, 0.0f, 0.06f,
      { "X...x...x...x...", "..X...X...X...X.", "x.gx.gx.x.gx.gx.", "x.xx.x", "..x...x...x...x.", "................" },
      { "", "..x...x...x...x.", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "..x...x...x...x.", "" },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 6, 3, 5, 0 } },
      { 0, 0.8f, 2.5f, 3, 0.6f, 0 }, { 1.5f, 1.5f, 0.8f, 1, 1.5f, 0.2f },
      0.25f, 0.9f, 0.2f, 0.8f, 0.3f, { 0, 0, 0, 0, 12, 1, 0, 0 }, { 9, 4, 8, 2 } },

    { "SKIVSPELARE", "Brinkmann-idén: samma skiva under två tonarmar som glider ur fas", 128, 0.0f, 0.20f,
      { "X...x...x...x...", "..x...x.x.x...x.", "..l...l.l.l...l.", "x..x..x..x..x..x.", ".x.....x.x......", "......x........." },
      { "", "..x.x.x.x.x.x.x.", "..x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", ".x.x..x..x.x.x.x", "...x..x...x...x." },
      { { 16, 15, 0, 0 }, { 16, 17, 15, 0 }, { 17, 15, 16, 0 } },
      { 0, 1.5f, 2, 2, 1, 0.5f }, { 0.5f, 1, 2, 2, 0.5f, 0.5f },
      0.1f, 0.3f, 0.4f, 0.5f, 0.4f, { 0, 0, 0, 7, 3, 12, 0, 0 }, { 7, 1, 0, 10 } },

    { "ACID MINIMAL", "Plastikman/Hood-acid: rullande basgång med oktavsprång och accenter, resonans", 130, 0.15f, 0.08f,
      { "X...x...x...x...", "..x...x...x...x.", "....x.......x...", "x....", ".xo..xox.ox..xo.", "................" },
      { "", "..x.x.x.x.x.x.x.", "....x...x...x..x", "x.x.x.x.x.x.x.x.", ".xxx.xxx.xxx.xxx", "" },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 5, 7, 3, 0 } },
      { 0, 1, 1, 1.5f, 3.5f, 0 }, { 0.2f, 2, 1, 0.5f, 0.5f, 3 },
      0.1f, 0.55f, 0.2f, 0.5f, 0.9f, { 0, 0, 12, 3, 7, 10, -2, 12 }, { 1, 10, 3, 13 } },
};

constexpr int kNumStyles = (int) (sizeof (kStyles) / sizeof (kStyles[0]));

inline const Style& styleAt (int i) noexcept
{
    return kStyles[(i % kNumStyles + kNumStyles) % kNumStyles];
}

inline int strLen (const char* s) noexcept
{
    int n = 0;
    while (s && s[n] != 0) ++n;
    return n;
}

inline int8_t noteOfChar (char c) noexcept
{
    switch (c)
    {
        case 'o': return 12;
        case '3': return 3;
        case '5': return 7;
        case '7': return 10;
        case 'b': return -2;
        default:  return 0;
    }
}

inline bool slotAllowed (const Style& s, int lane, int idx) noexcept
{
    const char* p = s.slots[lane];
    const int n = strLen (p);
    if (n == 0) return false;
    return p[idx % n] == 'x';
}

} // namespace kolv
