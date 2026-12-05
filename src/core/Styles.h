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
    //  r  rulle 2 slag   R  rulle 3 slag   T  rulle 4 slag (inom ett steg)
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
    float rolls = 0.0f;     // chans att dirigenten gör en trumrulle (2–4 slag i ett steg)
};

// Lanes: KICK, HAT, CLICK, PERC, BAS, STAB
inline const Style kStyles[] = {
    { "LESS IS MORE", "126 BPM-reelen: luft mellan varje click", 126, 0.10f, 0.20f,
      { "X...x...x...x...", "..x...x...x..xO.", "...x...x..x.....", "x....", ".x....x....x....", "......x........." },
      { "", "..x.x.x.x.x.xxx.", "...x...x..x.x..x", "x.x.x.x.x.x.x.x.", ".x.x..x..x.x.x.x", "...x..x...x...x." },
      { { 16, 15, 0, 0 }, { 16, 12, 0, 0 }, { 5, 7, 3, 9 } },
      { 0, 3, 2.5f, 2.5f, 1.2f, 0.6f }, { 1, 2, 1.5f, 1, 1, 0.7f },
      0.0f, 0.35f, 0.5f, 0.5f, 0.4f, { 0, 0, 0, 3, 7, 10, 12, -2 }, { 1, 5, 10, 3 } },

    { "HYPNOS", "Rimshot-cykler på 5 och 12, lätt shuffle, effekter som klipps", 128, 0.30f, 0.15f,
      { "X...x...x...x...", "..g...g...g...g.", "x....x...x..", "x.x..", "...x......x.....", "..........g....." },
      { "", "..x...x...x...x.", "x.xx.x.x.xx.x.x.", "xxxxxxxxxxxxxxxx", ".x.x..x..x.x.x.x", "..........x....." },
      { { 16, 0, 0, 0 }, { 12, 16, 10, 0 }, { 5, 12, 7, 0 } },
      { 0, 1.5f, 3, 3, 0.8f, 0.3f }, { 0.6f, 1.2f, 1.5f, 1.2f, 0.8f, 0.6f },
      0.5f, 0.2f, 0.7f, 0.35f, 0.4f, { 0, 0, 0, 7, 12, 3, 0, 10 }, { 0, 15, 2, 14 } },

    { "SPASM", "Perkussivt: 16-dels hats, var fjärde sen, tät virvel", 127, 0.0f, 0.15f,
      { "X...x...x...x...", "xxxlxxxOxxxlxxxO", "x.xx..x.xx.x.xxx", "x..x...", ".......x........", "................" },
      { "", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "x.x.x.x.x.x.x.x.", ".x....x....x....", "................" },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 7, 5, 3, 0 } },
      { 0, 2, 3.5f, 2, 0.4f, 0.0f }, { 0.8f, 2, 1.5f, 0.5f, 1.5f, 0.3f },
      0.25f, 0.45f, 0.2f, 0.7f, 0.4f, { 0, 0, 0, 0, 12, 0, 0, 0 }, { 1, 4, 9, 8 } },

    { "BARA GROOVE", "Bara trummor, bas och funk. Hitta groovet och stanna", 132, 0.20f, 0.10f,
      { "X...x...x...x...", "g.Og.gO.g.Og.gO.", "....x.......x...", "x..x.x", ".x.o..x..5.x..x.", "......g........." },
      { "", "xxx.xxx.xxx.xxx.", "....x...x...x..x", "x.x.x.x.x.x.x.x.", ".xxx.xxx.xxx.xxx", "......x.....x..." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 6, 3, 5, 0 } },
      { 0, 2.5f, 1.5f, 2, 2, 0.4f }, { 0.4f, 1.5f, 1, 0.6f, 1, 1.5f },
      0.1f, 0.4f, 0.3f, 0.55f, 0.4f, { 0, 0, 12, 3, 7, 10, 0, -2 }, { 0, 4, 8, 6 } },

    { "LOOPVERKSTAD", "Offbeat öppen hat + ride, rullande toms, ingen swing", 136, 0.0f, 0.05f,
      { "X...x...x...x...", "..O...O...O...O.", "..g...g...g...g.", "xx.", ".x...x...x...x..", "................" },
      { "", "..x...x...x...x.", "x.x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", ".x.x.x.x.x.x.x.x", "................" },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 3, 6, 5, 0 } },
      { 0, 1, 1.5f, 3.5f, 1, 0.0f }, { 1.5f, 1.5f, 0.3f, 1, 1.2f, 0.5f },
      0.15f, 0.6f, 0.2f, 0.75f, 0.4f, { 0, 0, 0, 0, 12, 7, 0, 0 }, { 3, 8, 9, 2 } },

    { "DUBKANAL", "Dub: ingen swing, offbeat hat, clap 2 och 4, synkoperad stab i punkterad delay", 125, 0.0f, 0.05f,
      { "X...x...x...x...", "..O...O...O...O.", "....x.......x...", ".x.....x.x.....x", "..x.......x.....", "...x......x....." },
      { "", "..x...x...x...x.", "....x.......x...", ".x.x.x.x.x.x.x.x", ".xx..xx..xx..xx.", "..xx..x...xx..x." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 16, 0, 0, 0 } },
      { 0, 0.5f, 0.5f, 2, 1, 2.5f }, { 0.3f, 1, 0.8f, 0, 0.8f, 2.5f },
      0.0f, 0.25f, 0.85f, 0.35f, 0.4f, { 0, 0, 0, 3, 7, 10, 0, 0 }, { 12, 1, 6, 11 } },

    { "SKEV SHUFFLE", "Slagverket spelar melodi med basen, tung shuffle", 124, 0.50f, 0.30f,
      { "X...x...x...x...", "..g..g.g..g...g.", "...x.....x....x.", "x.3x..5.7", ".x.3...x.5...x..", "...........g...." },
      { "", "xxxxxxxxxxxxxxxx", "x.xx.xx.xx.xx.xx", "xxxxxxxxxxxxxxxx", ".xxx.xxx.xxx.xxx", "...x.......x...x" },
      { { 16, 15, 0, 0 }, { 16, 10, 12, 0 }, { 9, 7, 11, 13 } },
      { 0, 2, 2, 3, 1.5f, 0.3f }, { 0.8f, 1.5f, 2, 1, 1, 1.5f },
      0.1f, 0.15f, 0.5f, 0.4f, 0.4f, { 0, 0, 3, 5, 7, 10, 12, -2 }, { 5, 0, 3, 7 } },

    { "FASFÖRSKJUTNING", "Slingor av olika längd glider isär", 130, 0.0f, 0.05f,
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

    { "INDUSTRI", "Hamrande offbeat-bas, tät metall-click, 3-stegs perc", 138, 0.0f, 0.08f,
      { "X...x...x...x...", "..X...X...X...X.", "x.x.xxx.x.x.xx.x", "x.x", "..x...x...x...x.", "................" },
      { "", "..x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xx.", "..x.......x....." },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 3, 5, 7, 0 } },
      { 0, 1.5f, 3, 3, 1, 0.2f }, { 1.5f, 1.5f, 1, 1, 1.5f, 0.5f },
      0.2f, 0.95f, 0.3f, 0.8f, 0.4f, { 0, 0, 0, 0, 12, 0, 1, 0 }, { 4, 13, 2, 7 } },

    { "SPARTANSK", "Nästan bara kick och en studsande sub", 128, 0.10f, 0.10f,
      { "X...x...x...x...", "..g.......g.....", "................", "x......", ".......x.x....x.", "................" },
      { "", "..x...x...x...x.", "....x.......x...", "x.x.x.x.x.x.x.x.", ".x.x..xx.x.x..xx", "......x........." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 7, 5, 9, 0 } },
      { 0, 1.5f, 1, 1.5f, 2.5f, 0.3f }, { 0.4f, 1.5f, 1, 0.5f, 0.8f, 1.5f },
      0.05f, 0.15f, 0.3f, 0.3f, 0.8f, { 0, 0, 0, 3, 7, -2, 12, 0 }, { 0, 3, 1, 15 } },

    { "DIMMA", "Stadig kick under drönande dub-svall, nästan inget annat", 122, 0.0f, 0.05f,
      { "X...x...x...x...", "................", "................", "................", "................", "x.......x......." },
      { "", "..x...x...x...x.", "", "x...x...x...x...", ".x....x....x....", "x...x...x...x..." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 16, 0, 0, 0 } },
      { 0, 0.5f, 0, 0.5f, 0.3f, 3 }, { 0, 1, 0.5f, 0, 0.5f, 2.5f },
      0.0f, 0.1f, 0.95f, 0.2f, 0.3f, { 0, 0, 0, 0, 7, 0, 0, 0 }, { 12, 5, 1, 0 } },

    { "BETONGDUB", "Mjuk kick, svängigt rullande, dubackord, hats som tillkommer", 125, 0.30f, 0.12f,
      { "X...x...x...x...", "..x...x...x...x.", "......x.......x.", ".x..x.x.", "..x...x...x.....", "...x.......x...." },
      { "", "x.xxx.xxx.xxx.xx", "..x...x...x...xx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xx.", "..xx..x...xx..x." },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 8, 6, 10, 0 } },
      { 0, 3, 1, 1.5f, 1, 2 }, { 0.4f, 2, 1, 0.6f, 0.8f, 2 },
      0.05f, 0.2f, 0.75f, 0.45f, 0.4f, { 0, 0, 0, 3, 7, 10, 0, 0 }, { 5, 11, 3, 6 } },

    { "HÅRD LOOP", "Loopdriven industritechno, hårda offbeats, rullande toms", 136, 0.0f, 0.06f,
      { "X...x...x...x...", "..X...X...X...X.", "x.gx.gx.x.gx.gx.", "x.xx.x", "..x...x...x...x.", "................" },
      { "", "..x...x...x...x.", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "..x...x...x...x.", "" },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 6, 3, 5, 0 } },
      { 0, 0.8f, 2.5f, 3, 0.6f, 0 }, { 1.5f, 1.5f, 0.8f, 1, 1.5f, 0.2f },
      0.25f, 0.9f, 0.2f, 0.8f, 0.3f, { 0, 0, 0, 0, 12, 1, 0, 0 }, { 9, 4, 8, 2 } },

    { "SKIVSPELARE", "Samma skiva under två tonarmar som glider ur fas", 128, 0.0f, 0.20f,
      { "X...x...x...x...", "..x...x.x.x...x.", "..l...l.l.l...l.", "x..x..x..x..x..x.", ".x.....x.x......", "......x........." },
      { "", "..x.x.x.x.x.x.x.", "..x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", ".x.x..x..x.x.x.x", "...x..x...x...x." },
      { { 16, 15, 0, 0 }, { 16, 17, 15, 0 }, { 17, 15, 16, 0 } },
      { 0, 1.5f, 2, 2, 1, 0.5f }, { 0.5f, 1, 2, 2, 0.5f, 0.5f },
      0.1f, 0.3f, 0.4f, 0.5f, 0.4f, { 0, 0, 0, 7, 3, 12, 0, 0 }, { 7, 1, 0, 10 } },

    { "ACID MINIMAL", "Rullande basgång med oktavsprång och accenter, resonans", 130, 0.15f, 0.08f,
      { "X...x...x...x...", "..x...x...x...x.", "....x.......x...", "x....", ".xo..xox.ox..xo.", "................" },
      { "", "..x.x.x.x.x.x.x.", "....x...x...x..x", "x.x.x.x.x.x.x.x.", ".xxx.xxx.xxx.xxx", "" },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 5, 7, 3, 0 } },
      { 0, 1, 1, 1.5f, 3.5f, 0 }, { 0.2f, 2, 1, 0.5f, 0.5f, 3 },
      0.1f, 0.55f, 0.2f, 0.5f, 0.9f, { 0, 0, 12, 3, 7, 10, -2, 12 }, { 1, 10, 3, 13 } },

    // ---- Hårda, psykotiska stilar (KOLV 1.3). Rullar, tvångsslingor och släpande funk.
    { "TVÅNG", "Tvångsslingor: 3-, 5- och 7-stegsloopar som aldrig möts, korta rullar", 134, 0.05f, 0.08f,
      { "X...x...x...x...", "x.r", "x.gx.", "x..r.x.", "..x...x...x..xx.", "......x........." },
      { "", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xx.", "......x.....x..." },
      { { 3, 5, 6, 0 }, { 5, 7, 9, 0 }, { 7, 9, 11, 13 } },
      { 0, 2, 2.5f, 3, 1, 0.4f }, { 1.5f, 1, 0.5f, 1.5f, 1, 0.5f },
      0.2f, 0.8f, 0.2f, 0.7f, 0.5f, { 0, 0, 0, 1, 0, 12, 0, -2 }, { 20, 17, 7, 9 }, 0.5f },

    { "PARANOIA", "Hats som rullar och tvärtystnar, perc på nio steg, inget får vila", 137, 0.0f, 0.10f,
      { "X...x...x...x...", "x.xrx.x.x.xrx.xT", "....x..g....x.r.", "x..x..x..", ".x.x..x..x.x..x.", "................" },
      { "", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".x.x..x..x.x..x.", "" },
      { { 16, 12, 0, 0 }, { 16, 12, 0, 0 }, { 9, 7, 11, 0 } },
      { 0, 3, 2.5f, 2.5f, 1, 0 }, { 0.8f, 1.5f, 1, 1, 1.5f, 0.3f },
      0.45f, 0.85f, 0.15f, 0.8f, 0.5f, { 0, 0, 0, 1, 0, 12, 6, 0 }, { 16, 20, 9, 2 }, 0.7f },

    { "SLÄPET", "Funk som släpar: allt kommer sent, tung shuffle, basen hänger efter", 124, 0.45f, 0.35f,
      { "X...x...x...x...", "g.xlg.xlg.xlg.Ol", "..l...x...l..x..", "x.l..x.l.x", ".x.3..x..5l..x.o", "...l.......l...." },
      { "", "xxxxxxxxxxxxxxxx", "x.xx.xx.xx.xx.xx", "xxxxxxxxxxxxxxxx", ".xxx.xxx.xxx.xxx", "...x..x....x...x" },
      { { 16, 0, 0, 0 }, { 16, 12, 10, 0 }, { 10, 7, 9, 0 } },
      { 0, 2.5f, 2, 2.5f, 2, 0.6f }, { 0.4f, 1.5f, 2.5f, 0.5f, 1, 1.5f },
      0.1f, 0.5f, 0.45f, 0.45f, 0.4f, { 0, 0, 3, 5, 7, 10, 12, -2 }, { 6, 19, 3, 12 }, 0.15f },

    { "STAMP", "Hård funk tre mot fyra: click och bas i tretakt över raka kickar", 132, 0.20f, 0.15f,
      { "X...x...x...x...", "..O...O...O...O.", "x..x..x..x..x..x", "x.x..x.x..x.", "..x..x...x.x..x.", "..x.....x......." },
      { "", "..x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xx.", "..x.....x...x..." },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 12, 9, 6, 0 } },
      { 0, 1, 2.5f, 2.5f, 2, 0.8f }, { 0.8f, 1.2f, 1.5f, 0.8f, 1, 1.2f },
      0.15f, 0.9f, 0.25f, 0.6f, 0.5f, { 0, 0, 0, 3, 7, 0, 12, -2 }, { 18, 8, 9, 3 }, 0.25f },

    { "FEBER", "Rullar som bygger upp mot varje takt, hamrande 16-dels hats, ingen nåd", 140, 0.0f, 0.06f,
      { "X...x...x...x...", "xxxxxxxxxxxxxxRT", "x...x...x..rx.RT", "x.r..", ".xo..xo..xo..xoo", "................" },
      { "", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".xx..xx..xx..xxx", "" },
      { { 16, 0, 0, 0 }, { 16, 12, 0, 0 }, { 5, 3, 7, 0 } },
      { 0, 2, 3, 2.5f, 1, 0 }, { 1, 1.5f, 0.8f, 0.8f, 1.5f, 0.2f },
      0.25f, 0.95f, 0.1f, 0.85f, 0.5f, { 0, 0, 0, 0, 12, 1, 0, 0 }, { 17, 16, 9, 13 }, 0.6f },

    { "SKRUV", "Hypnotisk acidpsykos: basen vrider sig runt kicken, perc i tre mot click i fjorton", 131, 0.10f, 0.08f,
      { "X...x...x...x...", "..x...x...x...x.", "x....x....x...", "x..", ".x3..5o..x3..5o.", "................" },
      { "", "..x.x.x.x.x.x.x.", "xxxxxxxxxxxxxxxx", "xxxxxxxxxxxxxxxx", ".xxx.xxx.xxx.xxx", "" },
      { { 16, 0, 0, 0 }, { 14, 16, 10, 0 }, { 3, 5, 7, 0 } },
      { 0, 1, 1.5f, 1.5f, 3.5f, 0 }, { 0.5f, 1.5f, 1, 1, 0.8f, 3 },
      0.1f, 0.6f, 0.2f, 0.55f, 0.95f, { 0, 0, 12, 3, 7, 10, 1, 12 }, { 15, 16, 7, 1 }, 0.3f },
    // ---- RELEASE-stilar (v1.9): raka, tajta, färdiga att släppa. Clap på 2 och 4, rullande bas ----
    { "HARDGROOVE", "909-hardgroove: tape-hats, rullande toms, rullande bas, clap 2 och 4", 132, 0.04f, 0.03f,
      { "X...x...x...x...", "gxOxgxOxgxOxgxOx", "....X.......X...", "..x..x.x..x..xx.", "..xx..xo..xx..x5", "................" },
      { "", "xxxxxxxxxxxxxxxx", "....x..x....x.xx", "xxxxxxxxxxxxxxxx", "..xx..xx..xx..xx", "..x.......x....." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 16, 0, 0, 0 } },
      { 0, 1.5f, 1, 3, 1.5f, 0.3f }, { 1.2f, 1.5f, 0.2f, 0.2f, 1.2f, 0.8f },
      0.15f, 0.5f, 0.2f, 0.75f, 0.35f, { 0, 0, 0, 12, 7, 0, 3, 0 }, { 4, 13, 23, 24 }, 0.12f },

    { "DRUMCODE RULL", "Svensk 90-tals loop: offbeat hat, rim-slinga, clap 2 och 4, bas som rullar efter kicken", 130, 0.0f, 0.02f,
      { "X...x...x...x...", "..O...O...O...O.", "....X.......X...", "..x..x...x..x.x.", ".xxx.xxx.xxx.xxo", "................" },
      { "", "x.x.x.x.x.x.x.x.", "....x.......x..x", "xxxxxxxxxxxxxxxx", ".xxx.xxx.xxx.xxx", "......x.......x." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 16, 0, 0, 0 } },
      { 0, 1, 0.8f, 3, 1.5f, 0.3f }, { 1.5f, 1.2f, 0.2f, 0.2f, 1.2f, 0.8f },
      0.15f, 0.6f, 0.2f, 0.65f, 0.3f, { 0, 0, 0, 0, 12, 7, 0, 0 }, { 8, 22, 24, 13 }, 0.08f },

    { "PEAK RIDE", "Peak-time: ride på offbeats, 16-dels hats, offbeat-bas med oktavsprång", 134, 0.0f, 0.02f,
      { "X...x...x...x...", "xxxxxxxxxxxxxxxx", "....X.......X..x", "..x...x...x...x.", "..x...o...x...5.", "................" },
      { "", "xxxxxxxxxxxxxxxx", "....x..x....x.xx", "..x...x...x...x.", "..x..xx...x..xx.", "..x.......x....." },
      { { 16, 0, 0, 0 }, { 16, 0, 0, 0 }, { 16, 0, 0, 0 } },
      { 0, 1.2f, 1, 1.5f, 2, 0.4f }, { 1, 1.5f, 0.2f, 0.2f, 1.2f, 1 },
      0.15f, 0.7f, 0.2f, 0.8f, 0.35f, { 0, 0, 0, 12, 7, 0, 0, 3 }, { 22, 23, 13, 20 }, 0.15f },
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
