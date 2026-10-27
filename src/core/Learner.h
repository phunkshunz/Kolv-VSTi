#pragma once
// KOLV — LÄR
// Analyserar MIDI-loopar (dina egna beats, köpta MIDI-paket) och räknar fram en stil:
//  * sannolikhet per steg och spår  -> grundmönster (ofta = fast, ibland = spöknot)
//  * alla steg som någonsin spelats  -> tillåtna steg för mutationer
//  * hur sent udda 16-delar ligger   -> swing
//  * hur mycket timingen glider      -> mikrotajming
//  * hur mycket varje spår varierar  -> hur ofta dirigenten muterar det
//  * vilka bastoner som används       -> stilens skala
// Ren C++, ingen JUCE: testas i tests/render_demo.cpp.

#include "Styles.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace kolv
{

struct LearnNote
{
    double ppq = 0.0;   // position i fjärdedelar från filens början
    int note = 60;
    int vel = 100;
    int channel = 1;    // 1..16
};

struct LearnedStyle
{
    char pat[6][34] = {};
    char slot[6][34] = {};
    char name[40] = "LÄRD";
    char origin[160] = {};
    Style style {};

    // Pekarna i style måste peka in i denna instans (anropas efter kopiering/fyllning)
    void bind() noexcept
    {
        style.name = name;
        style.origin = origin;
        for (int l = 0; l < 6; ++l) { style.pattern[l] = pat[l]; style.slots[l] = slot[l]; }
    }
};

namespace learn_detail
{
// 0 kick, 1 hat, 2 click, 3 perc, -1 okänt
inline int drumLane (int n) noexcept
{
    if (n == 35 || n == 36) return 0;
    if (n == 42 || n == 44 || n == 46 || n == 49 || n == 51 || n == 52 || n == 53 || n == 55 || n == 57 || n == 59) return 1;
    if (n == 37 || n == 38 || n == 39 || n == 40) return 2;
    if (n >= 41 && n <= 81) return 3;
    return -1;
}

inline char intervalChar (int semis) noexcept
{
    switch (((semis % 12) + 12) % 12)
    {
        case 0:  return semis >= 12 ? 'o' : 'x';
        case 3:  return '3';
        case 7:  return '5';
        case 10: return semis < 0 ? 'b' : '7';
        default: return 'x';
    }
}
} // namespace learn_detail

// Returnerar true om en stil kunde skapas. 'report' får en kort text om vad som hittades.
inline bool learnStyle (const LearnNote* notes, int numNotes, double totalPpq, int bpmHint,
                        LearnedStyle& out, char* report, int reportLen)
{
    using namespace learn_detail;
    auto say = [&] (const char* msg) { if (report && reportLen > 0) std::snprintf (report, (size_t) reportLen, "%s", msg); };

    if (notes == nullptr || numNotes < 8) { say ("För få noter (minst 8)."); return false; }
    const int bars = std::max (1, (int) std::ceil (totalPpq / 4.0 - 1.0e-6));

    // Vilka kanaler är trummor? Kanal 10, eller kanaler där GM-trumnoter dominerar.
    int chTotal[17] = {}, chDrum[17] = {};
    for (int i = 0; i < numNotes; ++i)
    {
        const int c = std::clamp (notes[i].channel, 1, 16);
        ++chTotal[c];
        const int n = notes[i].note;
        if (n == 35 || n == 36 || n == 38 || n == 40 || n == 42 || n == 44 || n == 46) ++chDrum[c];
    }
    bool isDrum[17] = {};
    for (int c = 1; c <= 16; ++c) isDrum[c] = c == 10 || (chTotal[c] > 0 && chDrum[c] * 10 >= chTotal[c] * 4);

    float hits[6][16] = {}, velSum[6][16] = {}, openHat[16] = {};
    float lateOdd = 0, lateEven = 0, lateAbs = 0; int nOdd = 0, nEven = 0, nAll = 0;
    int bassHist[25] = {}; // intervall -12..+12 relativt vanligaste bastonen
    int bassPc[12] = {};
    int lanesSeen[6] = {};

    // pass 1: bastonernas grundton
    for (int i = 0; i < numNotes; ++i)
    {
        const auto& x = notes[i];
        if (isDrum[std::clamp (x.channel, 1, 16)] || x.note >= 55) continue;
        ++bassPc[x.note % 12];
    }
    const int rootPc = (int) (std::max_element (bassPc, bassPc + 12) - bassPc);
    int rootNote = -1;
    for (int i = 0; i < numNotes; ++i)
        if (! isDrum[std::clamp (notes[i].channel, 1, 16)] && notes[i].note < 55 && notes[i].note % 12 == rootPc)
            rootNote = rootNote < 0 ? notes[i].note : std::min (rootNote, notes[i].note);

    // pass 2: räkna
    double lastStabPpq = -1.0;
    for (int i = 0; i < numNotes; ++i)
    {
        const auto& x = notes[i];
        int lane;
        if (isDrum[std::clamp (x.channel, 1, 16)]) lane = drumLane (x.note);
        else if (x.note < 55) lane = 4;
        else
        {
            if (std::fabs (x.ppq - lastStabPpq) < 0.05) continue; // ackord: räkna en gång
            lastStabPpq = x.ppq;
            lane = 5;
        }
        if (lane < 0) continue;

        const double stepPos = x.ppq * 4.0;
        double nearest = std::floor (stepPos + 0.5);
        double late = stepPos - nearest;          // -0.5..0.5
        if (late < -0.2) { nearest -= 1.0; late += 1.0; } // tidig not räknas inte som sen på nästa
        const long k = (long) nearest;
        const int step = (int) (((k % 16) + 16) % 16);
        const float lateClamped = (float) std::clamp (late, 0.0, 0.45);

        hits[lane][step] += 1.0f;
        velSum[lane][step] += (float) x.vel;
        if (lane == 1 && x.note == 46) openHat[step] += 1.0f;
        ++lanesSeen[lane];

        if (lane != 0)
        {
            if (step & 1) { lateOdd += lateClamped; ++nOdd; } else { lateEven += lateClamped; ++nEven; }
            lateAbs += lateClamped; ++nAll;
        }
        if (lane == 4 && rootNote >= 0)
            ++bassHist[std::clamp (x.note - rootNote, -12, 12) + 12];
    }

    // Bygg mönster och tillåtna steg
    auto& L = out;
    float variability[6] = {};
    for (int l = 0; l < 6; ++l)
    {
        for (int i = 0; i < 16; ++i)
        {
            const float p = std::min (1.0f, hits[l][i] / (float) bars);
            const float v = hits[l][i] > 0 ? velSum[l][i] / hits[l][i] : 0.0f;
            char c = '.';
            if (p >= 0.5f) c = v >= 112.0f ? 'X' : (v < 76.0f ? 'g' : 'x');
            else if (p >= 0.22f) c = 'g';
            if (l == 1 && c != '.' && openHat[i] * 2.0f >= hits[l][i]) c = 'O';
            L.pat[l][i] = c;
            L.slot[l][i] = p >= 0.06f ? 'x' : '.';
            variability[l] += p * (1.0f - p);
        }
        L.pat[l][16] = 0;
        L.slot[l][16] = 0;
    }

    // Bastoner per steg (vanligaste intervallet på det steget)
    if (rootNote >= 0)
    {
        int stepInt[16][25] = {};
        for (int i = 0; i < numNotes; ++i)
        {
            const auto& x = notes[i];
            if (isDrum[std::clamp (x.channel, 1, 16)] || x.note >= 55) continue;
            const long k = (long) std::floor (x.ppq * 4.0 + 0.5);
            ++stepInt[((k % 16) + 16) % 16][std::clamp (x.note - rootNote, -12, 12) + 12];
        }
        for (int s = 0; s < 16; ++s)
            if (L.pat[4][s] != '.' && L.pat[4][s] != 'g')
            {
                const int best = (int) (std::max_element (stepInt[s], stepInt[s] + 25) - stepInt[s]) - 12;
                L.pat[4][s] = intervalChar (best);
            }
    }

    // KOLVs lagar: kicken är fast, basen aldrig på kicken
    std::strcpy (L.pat[0], "X...x...x...x...");
    L.slot[0][0] = 0;
    for (int i = 0; i < 16; i += 4) { L.pat[4][i] = '.'; L.slot[4][i] = '.'; }
    // Tomma spår behöver minst ett tillåtet steg för att kunna växa
    for (int l = 1; l < 6; ++l)
        if (std::strchr (L.slot[l], 'x') == nullptr) std::strcpy (L.slot[l], l == 4 ? ".x.x..x..x.x.x.x" : "..x...x...x...x.");

    auto& S = L.style;
    S.bpmHint = bpmHint > 0 ? bpmHint : 128;
    const float oddAvg = nOdd ? lateOdd / (float) nOdd : 0.0f;
    const float evenAvg = nEven ? lateEven / (float) nEven : 0.0f;
    S.swing = std::clamp ((oddAvg - evenAvg) / 0.25f, 0.0f, 0.7f);
    // mikrotajming = hur sent de raka 16-delarna ligger (swingen räknas separat)
    S.microMax = std::clamp (evenAvg * 2.5f + 0.05f, 0.05f, 0.35f);
    (void) lateAbs; (void) nAll;

    const int lensDefault[3][4] = { { 16, 15, 0, 0 }, { 16, 12, 0, 0 }, { 16, 5, 7, 0 } };
    std::memcpy (S.lens, lensDefault, sizeof (S.lens));
    S.laneWeight[0] = 0.0f;
    for (int l = 1; l < 6; ++l) S.laneWeight[l] = lanesSeen[l] > 0 ? 0.4f + 0.9f * variability[l] : 0.3f;
    const float ops[6] = { 0.6f, 1.5f, 1.0f, 0.6f, 1.2f, 1.0f };
    std::memcpy (S.opWeight, ops, sizeof (ops));
    S.cutChance = 0.1f; S.drive = 0.4f; S.dub = 0.5f; S.bright = 0.5f; S.reso = 0.4f;

    // Skala: de vanligaste intervallen
    int8_t scale[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    {
        int h[25]; std::memcpy (h, bassHist, sizeof (h));
        for (int k = 0; k < 8; ++k)
        {
            const int best = (int) (std::max_element (h, h + 25) - h);
            if (h[best] == 0) break;
            scale[k] = (int8_t) (best - 12);
            h[best] = h[best] / 2; // vanliga får förekomma flera gånger
        }
    }
    std::memcpy (S.scale, scale, sizeof (scale));
    const int nearDefault[4] = { 0, 1, 3, 5 };
    std::memcpy (S.near, nearDefault, sizeof (S.near));

    std::snprintf (L.origin, sizeof (L.origin), "Lärd ur %d noter / %d takter · swing %d%% · %s%s%s%s%s",
                   numNotes, bars, (int) std::lround (S.swing * 100.0f),
                   lanesSeen[1] ? "hats " : "", lanesSeen[2] ? "click " : "", lanesSeen[3] ? "perc " : "",
                   lanesSeen[4] ? "bas " : "", lanesSeen[5] ? "ackord" : "");
    L.bind();
    say (L.origin);
    return true;
}

} // namespace kolv
