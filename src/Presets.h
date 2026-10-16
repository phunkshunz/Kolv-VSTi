#pragma once

#include "Sequencer.h"
#include <vector>

// KOLV: 100 presets i tio grupper. Varje grupp har ett recept (ljud, rytmstil, banor och stök),
// och varje preset har en egen frö-siffra, så att alla blir olika men håller sig i gruppens anda.
// Allt räknas fram vid start, så presets tar ingen plats och kan aldrig gå sönder.
namespace kolv
{
struct Preset
{
    juce::String name, group;
    std::vector<std::pair<juce::String, float>> params; // parameter-id -> verkligt värde
    SeqPattern pattern;
};

namespace presetdetail
{
// takt-index: 0 1/32, 1 1/16, 2 1/8, 3 1/4, 4 1/16T, 5 1/8T, 6 3/16, 7 5/16, 8 5-del
// eko-tid:    0 1/16, 1 1/8, 2 3/16, 3 1/8T, 4 5/16, 5 1/4, 6 3/8, 7 1/2

struct Style
{
    const char* group;
    const char* names[10];
    // ljud
    float cutLo, cutHi, resoLo, resoHi, envLo, envHi, fdecLo, fdecHi;
    float adecLo, adecHi;          // 2000 = håll
    int filter;                    // 0 ladder 24, 1 acid 18, 2 mjuk 12
    float subLo, subHi, osc2Lo, osc2Hi, rostLo, rostHi, oljaLo, oljaHi;
    // stök
    float veckHi, skevHi, fmHi, bitsHi, decimHi;
    float ekoSendLo, ekoSendHi, ekoFbLo, ekoFbHi;
    float slagLo, slagHi, swingLo, swingHi, glappHi, gateLo, gateHi;
    // rytm
    float density, rootBias, octJump, accentDensity, slideDensity, ratchetProb, chanceAmt;
    bool oddRates;                 // rader i skeva takter
    bool wildDirs;                 // pendel och slump
    int  laneCountLo, laneCountHi;
    std::vector<int> laneTargets;  // mål att välja bland
};

inline const std::vector<Style>& styles()
{
    static const std::vector<Style> s = {
        { "HYPNOS", { "TOMGÅNG", "VAKUUM", "SPIRAL", "GLÖDTRÅD", "NATTSKIFT", "EKORUM", "FÖRSKJUTNING", "KALLSTART", "TRANS", "SPÄNNING" },
          260, 700, 0.35f, 0.65f, 0.25f, 0.5f, 250, 700, 2000, 2000, 0, 0.3f, 0.6f, 0.0f, 0.4f, 0.05f, 0.25f, 0.3f, 0.6f,
          0.1f, 0.1f, 0.05f, 0.0f, 0.0f, 0.15f, 0.35f, 0.55f, 0.75f, 0.0f, 0.2f, 0.0f, 0.3f, 0.0f, 0.4f, 0.65f,
          0.55f, 0.75f, 0.05f, 0.2f, 0.12f, 0.0f, 0.15f, false, false, 2, 3, { 1, 2, 4, 7 } },
        { "MINUS-KYLA", { "FRYSPUNKT", "METALLTAKT", "KRISTALL", "STÄMPELKLOCKA", "LIVE-RIGG", "ORGANISK", "FINMEKANIK", "SKIFTNYCKEL", "GLAS", "DRÖJ" },
          700, 2200, 0.2f, 0.45f, 0.2f, 0.45f, 60, 180, 90, 260, 2, 0.1f, 0.35f, 0.0f, 0.3f, 0.0f, 0.2f, 0.1f, 0.3f,
          0.15f, 0.2f, 0.15f, 0.12f, 0.1f, 0.0f, 0.25f, 0.4f, 0.6f, 0.0f, 0.25f, 0.05f, 0.25f, 0.15f, 0.25f, 0.45f,
          0.6f, 0.5f, 0.2f, 0.3f, 0.05f, 0.1f, 0.3f, false, false, 2, 4, { 4, 5, 10, 8, 1 } },
        { "SVENSK LOOP", { "DOCKLANDS 95", "VARVET", "SÖDER 96", "KOLGRUVA", "HAMNKRAN", "SMEDJA", "SLINGA", "FRIHAMNEN", "LAGERLOKAL", "BÅTVARV" },
          350, 1100, 0.3f, 0.6f, 0.35f, 0.65f, 120, 350, 160, 600, 0, 0.3f, 0.55f, 0.25f, 0.6f, 0.2f, 0.45f, 0.25f, 0.5f,
          0.15f, 0.15f, 0.1f, 0.0f, 0.05f, 0.0f, 0.2f, 0.4f, 0.6f, 0.1f, 0.35f, 0.35f, 0.65f, 0.25f, 0.35f, 0.6f,
          0.75f, 0.45f, 0.35f, 0.35f, 0.25f, 0.12f, 0.2f, false, false, 2, 3, { 1, 5, 3, 10 } },
        { "MÖRKER", { "SVART HÅL", "NEON", "RULLBAND", "TUNNEL", "BUNKER", "RADAR", "KÄRNA", "SKUGGSPEL", "ORBIT", "NATTVAKT" },
          110, 380, 0.2f, 0.5f, 0.2f, 0.5f, 150, 500, 2000, 2000, 0, 0.6f, 0.9f, 0.0f, 0.5f, 0.3f, 0.6f, 0.15f, 0.4f,
          0.25f, 0.2f, 0.1f, 0.05f, 0.05f, 0.05f, 0.3f, 0.5f, 0.75f, 0.3f, 0.6f, 0.0f, 0.2f, 0.1f, 0.5f, 0.85f,
          0.8f, 0.7f, 0.1f, 0.2f, 0.15f, 0.05f, 0.15f, false, false, 2, 4, { 1, 3, 10, 7, 9 } },
        { "ACID", { "SYRABAD", "FRÄTANDE", "ETSNING", "SURT REGN", "KORROSION", "LÖSNING", "SVAVEL", "PIPETT", "REAKTOR", "FULLGAS" },
          220, 550, 0.7f, 0.92f, 0.55f, 0.9f, 180, 450, 2000, 2000, 1, 0.15f, 0.4f, 0.0f, 0.25f, 0.2f, 0.55f, 0.15f, 0.35f,
          0.1f, 0.1f, 0.05f, 0.0f, 0.0f, 0.0f, 0.3f, 0.45f, 0.65f, 0.0f, 0.25f, 0.0f, 0.3f, 0.1f, 0.45f, 0.65f,
          0.8f, 0.4f, 0.4f, 0.4f, 0.3f, 0.1f, 0.15f, false, false, 1, 3, { 2, 1, 5, 4, 6 } },
        { "SKEV", { "KUGGHJUL", "SNEDSTEG", "PENDELTÅG", "VEVAXEL", "OLIKA BEN", "TRASSEL", "SPIRALTRAPPA", "KASTVIND", "URVERK", "KNUFF" },
          300, 1200, 0.3f, 0.7f, 0.3f, 0.7f, 100, 400, 150, 2000, 1, 0.2f, 0.5f, 0.0f, 0.5f, 0.15f, 0.45f, 0.2f, 0.5f,
          0.3f, 0.35f, 0.25f, 0.1f, 0.1f, 0.1f, 0.35f, 0.4f, 0.65f, 0.0f, 0.3f, 0.0f, 0.4f, 0.4f, 0.3f, 0.6f,
          0.7f, 0.5f, 0.3f, 0.35f, 0.25f, 0.2f, 0.35f, true, true, 4, 7, { 1, 2, 4, 5, 6, 7, 10, 11 } },
        { "KROSS & GRUS", { "GRUSTAG", "SKROT", "BETONGBLANDARE", "SLIPMASKIN", "SANDBLÄSTER", "PLÅTSAX", "RIVNING", "DAMM", "KRANBIL", "MALMKROSS" },
          250, 900, 0.3f, 0.6f, 0.3f, 0.6f, 100, 350, 120, 2000, 0, 0.3f, 0.6f, 0.0f, 0.5f, 0.5f, 0.85f, 0.2f, 0.5f,
          0.45f, 0.2f, 0.2f, 0.75f, 0.7f, 0.0f, 0.25f, 0.4f, 0.6f, 0.2f, 0.5f, 0.0f, 0.3f, 0.2f, 0.3f, 0.6f,
          0.7f, 0.55f, 0.2f, 0.35f, 0.15f, 0.15f, 0.25f, false, true, 3, 5, { 8, 10, 9, 3, 1 } },
        { "DUB & EKO", { "DIMBANK", "FYRSKEPP", "SKÄRGÅRD", "DJUPVATTEN", "EKOLOD", "MISTLUR", "TIDVATTEN", "HAMNBASSÄNG", "SJÖRÖK", "UNDERVATTEN" },
          280, 850, 0.3f, 0.55f, 0.2f, 0.5f, 200, 700, 250, 900, 2, 0.2f, 0.5f, 0.2f, 0.6f, 0.05f, 0.3f, 0.3f, 0.6f,
          0.1f, 0.1f, 0.05f, 0.0f, 0.05f, 0.35f, 0.65f, 0.6f, 0.82f, 0.1f, 0.35f, 0.05f, 0.3f, 0.15f, 0.3f, 0.6f,
          0.45f, 0.65f, 0.15f, 0.25f, 0.1f, 0.0f, 0.25f, false, false, 2, 3, { 7, 1, 4, 10 } },
        { "HARDGROOVE", { "HÅRDGROOVE", "STANSMASKIN", "NITPISTOL", "SLÄGGA", "TRYCKLUFT", "HYDRAULIK", "KOLVSLAG", "MOTORVARV", "SVETSLÅGA", "STÅLVERK" },
          450, 1600, 0.25f, 0.55f, 0.35f, 0.7f, 70, 200, 80, 220, 0, 0.25f, 0.5f, 0.0f, 0.4f, 0.35f, 0.65f, 0.15f, 0.35f,
          0.2f, 0.15f, 0.2f, 0.15f, 0.1f, 0.0f, 0.2f, 0.3f, 0.5f, 0.35f, 0.65f, 0.25f, 0.55f, 0.2f, 0.2f, 0.4f,
          0.85f, 0.5f, 0.25f, 0.55f, 0.1f, 0.35f, 0.15f, false, false, 2, 4, { 5, 10, 3, 4, 1 } },
        { "KNAS", { "SPRITT GALEN", "KORTSLUTNING", "ROBOTGRÄL", "ZAPFABRIK", "TOKFM", "BUGGIG", "KNÄPPGÖK", "ELSTÖT", "LÖSA SKRUVAR", "VILDVÄXT" },
          350, 2000, 0.4f, 0.85f, 0.3f, 0.8f, 80, 400, 100, 2000, 1, 0.1f, 0.4f, 0.2f, 0.7f, 0.2f, 0.6f, 0.3f, 0.7f,
          0.6f, 0.7f, 0.7f, 0.35f, 0.35f, 0.1f, 0.4f, 0.45f, 0.7f, 0.0f, 0.3f, 0.0f, 0.4f, 0.5f, 0.25f, 0.6f,
          0.7f, 0.35f, 0.45f, 0.4f, 0.3f, 0.25f, 0.4f, true, true, 4, 8, { 6, 9, 11, 10, 8, 2, 7 } },
    };
    return s;
}

// Skalor: moll, frygisk, dorisk, moll-pentaton. Techno lever i mörka skalor.
inline const std::vector<std::vector<int>>& scales()
{
    static const std::vector<std::vector<int>> s = { { 0, 2, 3, 5, 7, 8, 10 }, { 0, 1, 3, 5, 7, 8, 10 },
                                                     { 0, 2, 3, 5, 7, 9, 10 }, { 0, 3, 5, 7, 10 } };
    return s;
}

// seed < 0: fast frö (fabriks-presets). Annars ett eget frö, för tärningarna.
inline Preset make (int groupIndex, int i, juce::int64 seed = -1)
{
    const auto& st = styles()[(size_t) groupIndex];
    juce::Random r (seed >= 0 ? seed : (juce::int64) (groupIndex * 1009 + i * 7919 + 4242));
    auto rng = [&r] (float lo, float hi) { return lo + (hi - lo) * r.nextFloat(); };
    auto logRng = [&r] (float lo, float hi) { return lo * std::pow (hi / lo, r.nextFloat()); };

    Preset p;
    p.group = juce::String::fromUTF8 (st.group);
    p.name = juce::String::fromUTF8 (st.names[i]);
    auto set = [&p] (const char* id, float v) { p.params.push_back ({ id, v }); };

    // RÖST
    set ("morph", r.nextFloat() < 0.6f ? rng (0.0f, 0.25f) : rng (0.75f, 1.0f));
    set ("oct", st.cutHi < 400 ? -1.0f : (r.nextFloat() < 0.15f ? -1.0f : 0.0f));
    set ("osc2", rng (st.osc2Lo, st.osc2Hi));
    static const float semis[] = { 0, 7, 12, -12, 5, -5, 3 };
    set ("osc2semi", semis[r.nextInt (7)]);
    set ("osc2fine", rng (3.0f, 18.0f));
    set ("sub", rng (st.subLo, st.subHi));
    // FILTER
    set ("filter", (float) (r.nextFloat() < 0.8f ? st.filter : r.nextInt (3)));
    set ("cut", logRng (st.cutLo, st.cutHi));
    set ("reso", rng (st.resoLo, st.resoHi));
    set ("env", rng (st.envLo, st.envHi));
    set ("fdec", logRng (st.fdecLo, st.fdecHi));
    set ("acc", rng (0.45f, 0.9f));
    set ("key", rng (0.2f, 0.6f));
    set ("fdrv", rng (0.15f, 0.55f));
    // KOLV
    set ("adec", st.adecLo >= 1999.0f ? 2000.0f : (st.adecHi >= 1999.0f && r.nextBool() ? 2000.0f : logRng (st.adecLo, juce::jmin (st.adecHi, 1500.0f))));
    set ("rel", logRng (20.0f, 120.0f));
    set ("glide", logRng (40.0f, 140.0f));
    // MASKIN
    set ("olja", rng (st.oljaLo, st.oljaHi));
    set ("rost", rng (st.rostLo, st.rostHi));
    // STÖK
    auto maybe = [&] (float hi) { return r.nextFloat() < 0.55f ? rng (0.0f, hi) : 0.0f; };
    set ("veck", maybe (st.veckHi));
    set ("skev", maybe (st.skevHi));
    set ("fm", maybe (st.fmHi));
    set ("bits", st.bitsHi > 0.3f ? rng (st.bitsHi * 0.4f, st.bitsHi) : maybe (st.bitsHi));
    set ("decim", st.decimHi > 0.3f ? rng (st.decimHi * 0.3f, st.decimHi) : maybe (st.decimHi));
    // EKO
    static const int ekoTimes[] = { 2, 2, 3, 1, 4, 6 };
    set ("ekotid", (float) ekoTimes[r.nextInt (6)]);
    set ("ekosend", rng (st.ekoSendLo, st.ekoSendHi));
    set ("ekofb", rng (st.ekoFbLo, st.ekoFbHi));
    set ("ekoton", rng (0.25f, 0.6f));
    set ("ekowob", rng (0.1f, 0.5f));
    set ("ekolvl", rng (0.45f, 0.75f));
    // SLAG
    set ("slag", rng (st.slagLo, st.slagHi));
    set ("slagrel", logRng (90.0f, 260.0f));
    // SEKVENSER
    static const int roots[] = { 9, 9, 9, 7, 5, 2, 0, 10, 4 };  // mest A, ibland G, F, D, C, A#, E
    set ("root", (float) roots[r.nextInt (9)]);
    set ("gate", rng (st.gateLo, st.gateHi));
    set ("swing", rng (st.swingLo, st.swingHi));
    set ("glapp", r.nextFloat() < 0.5f ? rng (0.0f, st.glappHi) : 0.0f);

    // MÖNSTER
    SeqPattern& pat = p.pattern;
    const auto& scale = scales()[(size_t) r.nextInt ((int) scales().size())];
    static const int noteLens[] = { 16, 16, 16, 8, 12, 32, 16, 14 };
    static const int oddLens[] = { 3, 5, 7, 9, 11, 13, 15, 6, 10, 12 };
    pat.len[RowNote] = noteLens[r.nextInt (8)];
    for (int row = 1; row < kRows; ++row)
        pat.len[(size_t) row] = r.nextFloat() < 0.75f ? oddLens[r.nextInt (10)] : 16;

    for (int s = 0; s < kMaxSteps; ++s)
    {
        const auto k = (size_t) s;
        const bool downbeat = s % 4 == 0;
        pat.on[k] = r.nextFloat() < (downbeat ? juce::jmin (1.0f, st.density + 0.2f) : st.density);
        int semi = 0;
        if (r.nextFloat() > st.rootBias) semi = scale[(size_t) r.nextInt ((int) scale.size())];
        if (r.nextFloat() < st.octJump) semi += r.nextBool() ? 12 : -12;
        pat.semi[k] = juce::jlimit (-12, 24, semi);
        pat.accent[k] = r.nextFloat() < st.accentDensity;
        pat.slide[k] = r.nextFloat() < st.slideDensity;
        pat.lock[k] = r.nextFloat() < 0.25f ? rng (-0.5f, 0.6f) : 0.0f;
        pat.chance[k] = r.nextFloat() < st.chanceAmt ? rng (0.35f, 0.85f) : 1.0f;
        pat.ratchet[k] = r.nextFloat() < st.ratchetProb ? 2 + r.nextInt (r.nextFloat() < 0.7f ? 1 : 3) : 1;
    }
    pat.on[0] = true;            // ettan spelar alltid
    pat.semi[0] = 0;
    pat.chance[0] = 1.0f;

    if (st.oddRates)
    {
        static const int odd[] = { 1, 1, 4, 5, 6, 7, 2, 8, 0 };
        for (int row = 1; row < kRows; ++row) if (r.nextFloat() < 0.5f) pat.rate[(size_t) row] = odd[r.nextInt (9)];
        if (r.nextFloat() < 0.3f) pat.rate[RowNote] = r.nextBool() ? 4 : 6;
    }
    if (st.wildDirs)
        for (int row = 0; row < kRows; ++row) if (r.nextFloat() < 0.35f) pat.dir[(size_t) row] = 1 + r.nextInt (3);

    // BANOR: börja med alla av, slå på några
    for (int l = 0; l < kEuclid; ++l)
    {
        const juce::String id = "e" + juce::String (l + 1) + "_";
        p.params.push_back ({ id + "tgt", 0.0f });
    }
    const int lanes = st.laneCountLo + r.nextInt (st.laneCountHi - st.laneCountLo + 1);
    static const int laneRatesStraight[] = { 1, 1, 1, 2, 0 };
    static const int laneRatesOdd[] = { 1, 4, 5, 6, 7, 8, 2, 0 };
    static const int laneSteps[] = { 16, 13, 11, 9, 7, 5, 12, 10, 15, 3 };
    for (int l = 0; l < lanes && l < kEuclid; ++l)
    {
        const juce::String id = "e" + juce::String (l + 1) + "_";
        const int target = st.laneTargets[(size_t) r.nextInt ((int) st.laneTargets.size())];
        const int steps = laneSteps[r.nextInt (10)];
        const int hits = juce::jlimit (1, steps, 1 + r.nextInt (juce::jmax (1, steps / 2)));
        p.params.push_back ({ id + "tgt", (float) target });
        p.params.push_back ({ id + "rate", (float) (st.oddRates ? laneRatesOdd[r.nextInt (8)] : laneRatesStraight[r.nextInt (5)]) });
        p.params.push_back ({ id + "steps", (float) steps });
        p.params.push_back ({ id + "hits", (float) hits });
        p.params.push_back ({ id + "rot", (float) r.nextInt (steps) });
        float depth = rng (0.25f, 0.7f);
        if (target == 1 && r.nextFloat() < 0.35f) depth = -depth;  // ibland stänger filtret i stället
        if (target == 6) depth = (r.nextBool() ? 1.0f : -1.0f) * rng (0.15f, 0.5f);
        if (target == 10) depth = rng (0.5f, 0.9f);
        p.params.push_back ({ id + "depth", depth });
        p.params.push_back ({ id + "dec", logRng (40.0f, 450.0f) });
    }
    return p;
}
} // namespace presetdetail

// Volym per preset (dB), uppmätt så att alla presets låter ungefär lika starkt.
// Räknas om med testprogrammet när recepten ändras.
inline float presetTrimDb (int index)
{
    static const float trim[100] = { 1.7f, -3.7f, -6.1f, 1.3f, 0.2f, -1.1f, -4.9f, 0.5f, 3.2f, -3.0f, 6.0f, 6.0f, 5.5f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 5.6f, 5.7f, 3.4f, -0.9f, -1.8f, 6.0f, 5.5f, -3.2f, -1.7f, 5.5f, -1.9f, -8.2f, -10.0f, -4.9f, -8.4f, -9.3f, -8.6f, -9.4f, -7.9f, -10.7f, -5.8f, -10.4f, -2.9f, -6.7f, -11.0f, -5.4f, -4.3f, -9.0f, -9.9f, -7.7f, -3.8f, -3.1f, -0.6f, -5.6f, 1.0f, -5.1f, 6.0f, -5.2f, -3.3f, 2.5f, -0.3f, -8.8f, -2.2f, -6.4f, -7.5f, -4.9f, -1.4f, -7.1f, -3.4f, -7.3f, 0.1f, 6.0f, 5.0f, 6.0f, 6.0f, 6.0f, 6.0f, 6.0f, 1.0f, 6.0f, 6.0f, 0.3f, -2.3f, -0.6f, 0.5f, -2.7f, -6.8f, 6.0f, 2.6f, -4.2f, 1.2f, -2.1f, -3.5f, -1.8f, -1.7f, 6.0f, -10.8f, 6.0f, -3.6f, -6.6f, -3.0f };
    return juce::isPositiveAndBelow (index, 100) ? trim[index] : 0.0f;
}

inline int numPresetGroups() { return (int) presetdetail::styles().size(); }

// Ett nytt, slumpat ljud i en grupps anda (för tärningarna).
inline Preset randomPreset (int group, juce::Random& r)
{
    return presetdetail::make (juce::jlimit (0, numPresetGroups() - 1, group), r.nextInt (10), r.nextInt64() & 0x7fffffffffffLL);
}

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> list = []
    {
        std::vector<Preset> v;
        const int groups = (int) presetdetail::styles().size();
        for (int g = 0; g < groups; ++g)
            for (int i = 0; i < 10; ++i)
                v.push_back (presetdetail::make (g, i));
        return v;
    }();
    return list;
}
} // namespace kolv
