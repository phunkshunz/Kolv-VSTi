#pragma once
// KOLV — KITEN FRÅN BETONG
// Mörkare sedan 2026-11: inga glada ljud (koskälla 808, konga, tamburin, agogo, marimba, house-orgel,
// detroitstråkar, ljusa klockor och blipp) – de är utbytta mot mörka, metalliska och dämpade varianter.
// 44 kit. Varje spår i KOLV hämtar sitt ljud från en pad i kitet:
//   KICK = pad 1   HAT = pad 3 (stängd) + pad 4 (öppen på accent)   CLICK = pad 11 (rim)
//   PERC = pad 9 + pad 10 (på accent)   BAS = pad 13   STAB = pad 14

namespace kolv
{

struct Kit
{
    const char* name;
    const char* group;
    const char* kick; const char* hat; const char* hatOpen; const char* click;
    const char* perc; const char* percAlt; const char* bass; const char* stab;
};

inline constexpr Kit kKits[] = {
    { "Smedjan", "Smedja", "K29_Stad_Kick_F", "H23_Smideshat", "H24_Smide_Open", "P48_Hammarknack", "F01_Stad_F", "F02_Stad_Ab", "B21_Techno_Bas_F", "F12_Gjutklocka_F" },
    { "Järnverket", "Smedja", "K25_Hardgroove_Tight", "H23_Smideshat", "H24_Smide_Open", "C19_Rim_909", "F05_Hammare_Stal", "F15_Skrot", "B13_Growl_Bass_F", "S12_Industrial_Stab_Fm" },
    { "Klockgjuteriet", "Smedja", "K24_Berlin_Deep_F", "H18_Closed_Tight", "H24_Smide_Open", "P47_Clave_Clean", "F12_Gjutklocka_F", "F03_Stad_C", "B20_Sub_Sine_F", "S08_Minor_Ring_Fm" },
    { "Valsverk Euklid", "Smedja", "K22_Grund_Techno_F", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "F01_Stad_F", "F14_Rorslag_Kort", "B21_Techno_Bas_F", "F02_Stad_Ab" },
    { "Rost och Gnistor", "Smedja", "K27_909_Classic", "H23_Smideshat", "H24_Smide_Open", "P48_Hammarknack", "F16_Gnista", "F08_Kedja", "B22_Offbeat_Ren_F", "S06_Crushed_Noise_Chord" },
    { "Kall Härdning", "Smedja", "K26_Rund_Minimal", "H18_Closed_Tight", "H21_Hat_Pedal", "P48_Hammarknack", "F03_Stad_C", "F02_Stad_Ab", "B18_Tech_Pluck_F", "F12_Gjutklocka_F" },
    { "Betong Grund", "Rena grundkit", "K22_Grund_Techno_F", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P41_Woodblock_Tribal", "P47_Clave_Clean", "B21_Techno_Bas_F", "S01_Dub_Fm7_Dry" },
    { "Peak Time Ren", "Rena grundkit", "K23_Peak_Punch", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P50_Ror_Mork", "P27_Conga_Mute", "B22_Offbeat_Ren_F", "S12_Industrial_Stab_Fm" },
    { "Berlin Djup", "Rena grundkit", "K24_Berlin_Deep_F", "H18_Closed_Tight", "H19_Open_Clean", "C19_Rim_909", "P11_Conga_Low", "P47_Clave_Clean", "B20_Sub_Sine_F", "S02_Dub_Fm7_Echo" },
    { "Hardgroove 909", "Rena grundkit", "K25_Hardgroove_Tight", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P50_Ror_Mork", "P27_Conga_Mute", "B22_Offbeat_Ren_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Tech House Ren", "Rena grundkit", "K25_Hardgroove_Tight", "H14_Hat_Closed_Crisp", "H19_Open_Clean", "C19_Rim_909", "P27_Conga_Mute", "P22_Rim_Crack", "B13_Growl_Bass_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Tribal Ren", "Rena grundkit", "K21_Tribal_Tom_Kick", "H18_Closed_Tight", "H19_Open_Clean", "P41_Woodblock_Tribal", "P11_Conga_Low", "P22_Rim_Crack", "B21_Techno_Bas_F", "S10_Skew_Detuned_Fm" },
    { "Detroit 909", "Rena grundkit", "K27_909_Classic", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P04_Metal_FM", "P47_Clave_Clean", "B01_Sub_Roll_F", "S02_Dub_Fm7_Echo" },
    { "Minimal Ren", "Rena grundkit", "K26_Rund_Minimal", "H18_Closed_Tight", "H21_Hat_Pedal", "C19_Rim_909", "P10_Blip_Low", "P47_Clave_Clean", "B18_Tech_Pluck_F", "S08_Minor_Ring_Fm" },
    { "Dub Ren", "Rena grundkit", "K24_Berlin_Deep_F", "H17_Closed_Clean", "H21_Hat_Pedal", "C19_Rim_909", "P27_Conga_Mute", "P47_Clave_Clean", "B20_Sub_Sine_F", "S02_Dub_Fm7_Echo" },
    { "Afro Ren", "Rena grundkit", "K25_Hardgroove_Tight", "H14_Hat_Closed_Crisp", "H19_Open_Clean", "P20_Hammer_Clank", "P15_Metal_Hit", "P17_Metal_Pipe", "B19_Rubber_Bass_F", "S08_Minor_Ring_Fm" },
    { "Acid Ren", "Rena grundkit", "K23_Peak_Punch", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P50_Ror_Mork", "P47_Clave_Clean", "B03_Acid_Squelch_F", "B04_Acid_Soft_F" },
    { "Industri Ren", "Rena grundkit", "K25_Hardgroove_Tight", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P17_Metal_Pipe", "P20_Hammer_Clank", "B13_Growl_Bass_F", "S12_Industrial_Stab_Fm" },
    { "Industriell 909", "Klassiska kit", "K06_Industrial_Crushed", "H06_Industrial_6bit", "H03_Open", "C05_Rim", "P07_Woodblock_6bit", "P04_Metal_FM", "B05_Reese_Dist_F", "S06_Crushed_Noise_Chord" },
    { "Detroit Morgon", "Klassiska kit", "K01_909_Punch", "H01_Closed", "H03_Open", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B01_Sub_Roll_F", "S02_Dub_Fm7_Echo" },
    { "Plastik Minimal", "Klassiska kit", "K04_Minimal_Tight", "H02_Closed_Short", "H03_Open", "P14_Clave", "P10_Blip_Low", "P10_Blip_Low", "B03_Acid_Squelch_F", "S08_Minor_Ring_Fm" },
    { "Svensk Loop", "Klassiska kit", "K01_909_Punch", "H01_Closed", "H03_Open", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B02_Offbeat_F", "S04_Organ_Fm" },
    { "Dub Kanal", "Klassiska kit", "K02_Deep_Long", "H01_Closed", "H05_Closed_12bit", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B01_Sub_Roll_F", "S02_Dub_Fm7_Echo" },
    { "Acid Lager", "Klassiska kit", "K03_Distorted", "H01_Closed", "H03_Open", "C05_Rim", "P10_Blip_Low", "P04_Metal_FM", "B03_Acid_Squelch_F", "B04_Acid_Soft_F" },
    { "Rave 93", "Klassiska kit", "K07_Hard_Clipped", "H01_Closed", "H03_Open", "C05_Rim", "P50_Ror_Mork", "P04_Metal_FM", "B08_Saw_Stab_Bass_F", "S05_Rave_Stab_Fm" },
    { "Tribal Mörker", "Klassiska kit", "K02_Deep_Long", "H02_Closed_Short", "H08_Open_Long_Metal", "P14_Clave", "P11_Conga_Low", "P12_Conga_High", "B10_Square_Sub_F", "S10_Skew_Detuned_Fm" },
    { "Betongbunker", "Klassiska kit", "K07_Hard_Clipped", "H05_Closed_12bit", "H03_Open", "C05_Rim", "P07_Woodblock_6bit", "P04_Metal_FM", "B05_Reese_Dist_F", "S06_Crushed_Noise_Chord" },
    { "Röstmaskin", "Klassiska kit", "K01_909_Punch", "H01_Closed", "H03_Open", "C05_Rim", "P06_Wood", "P10_Blip_Low", "B06_FM_Bass_F", "V01_Ah_F" },
    { "Glitch Labb", "Klassiska kit", "K05_Lofi_12bit", "H05_Closed_12bit", "H06_Industrial_6bit", "P14_Clave", "P10_Blip_Low", "P15_Metal_Hit", "B09_Pluck_Bass_F", "S10_Skew_Detuned_Fm" },
    { "Maskinrummet", "Klassiska kit", "K06_Industrial_Crushed", "H06_Industrial_6bit", "H08_Open_Long_Metal", "C05_Rim", "P07_Woodblock_6bit", "P04_Metal_FM", "B07_Rumble_Tone_F", "S01_Dub_Fm7_Dry" },
    { "Rullande Tunnel", "Techno: hypnotiskt, industriellt och dub", "K02_Deep_Long", "H02_Closed_Short", "H04_Ride", "C05_Rim", "P11_Conga_Low", "P06_Wood", "B01_Sub_Roll_F", "S08_Minor_Ring_Fm" },
    { "Hypnos Minimal", "Techno: hypnotiskt, industriellt och dub", "K04_Minimal_Tight", "H02_Closed_Short", "H03_Open", "P14_Clave", "P10_Blip_Low", "P10_Blip_Low", "B10_Square_Sub_F", "S10_Skew_Detuned_Fm" },
    { "Varvet", "Techno: hypnotiskt, industriellt och dub", "K15_Hardgroove_909", "H12_Hat_Tape_909", "H11_Ride_Crunch", "P22_Rim_Crack", "P17_Metal_Pipe", "P50_Ror_Mork", "B16_Hoover_Bass_F", "S13_Hoover_Stab_Fm" },
    { "Stålverk", "Techno: hypnotiskt, industriellt och dub", "K16_Anghammare", "H09_Hard_Closed_Dist", "H08_Open_Long_Metal", "P22_Rim_Crack", "P17_Metal_Pipe", "P04_Metal_FM", "B15_Grind_FM_Bass_F", "S12_Industrial_Stab_Fm" },
    { "Bunker 140", "Techno: hypnotiskt, industriellt och dub", "K13_Stampen", "H09_Hard_Closed_Dist", "H10_Open_Trash", "P22_Rim_Crack", "P50_Ror_Mork", "P04_Metal_FM", "B14_Dist_Saw_Bass_F", "S11_Rave_Stab_Dist_Fm" },
    { "Ångvalsen", "Techno: hypnotiskt, industriellt och dub", "K11_Angvalt", "H13_Hat_Shuffle_Fat", "H10_Open_Trash", "P22_Rim_Crack", "P20_Hammer_Clank", "P18_Anvil", "B13_Growl_Bass_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Dimhamn", "Techno: hypnotiskt, industriellt och dub", "K02_Deep_Long", "H05_Closed_12bit", "H07_Ride_Pitched_Verb", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B10_Square_Sub_F", "S02_Dub_Fm7_Echo" },
    { "Djuphavet", "Techno: hypnotiskt, industriellt och dub", "K09_Sub_Boom_F", "H02_Closed_Short", "H07_Ride_Pitched_Verb", "P14_Clave", "P06_Wood", "P10_Blip_Low", "B01_Sub_Roll_F", "S03_Dub_Bbm7_Echo" },
    { "Ångvälten", "Rå och hård: ångvälts-techno", "K11_Angvalt", "H13_Hat_Shuffle_Fat", "H10_Open_Trash", "P22_Rim_Crack", "P17_Metal_Pipe", "P20_Hammer_Clank", "B13_Growl_Bass_F", "S11_Rave_Stab_Dist_Fm" },
    { "Hardgroove 97", "Rå och hård: ångvälts-techno", "K15_Hardgroove_909", "H12_Hat_Tape_909", "H10_Open_Trash", "P22_Rim_Crack", "P50_Ror_Mork", "P17_Metal_Pipe", "B14_Dist_Saw_Bass_F", "S13_Hoover_Stab_Fm" },
    { "Rostfabriken", "Rå och hård: ångvälts-techno", "K14_Rost_Kick_F", "H09_Hard_Closed_Dist", "H10_Open_Trash", "P22_Rim_Crack", "P20_Hammer_Clank", "P18_Anvil", "B15_Grind_FM_Bass_F", "S12_Industrial_Stab_Fm" },
    { "Valsverk 140", "Rå och hård: ångvälts-techno", "K18_Tunga_Vals", "H09_Hard_Closed_Dist", "H11_Ride_Crunch", "P22_Rim_Crack", "P17_Metal_Pipe", "P04_Metal_FM", "B16_Hoover_Bass_F", "S13_Hoover_Stab_Fm" },
    { "Lagerlokal", "Rå och hård: ångvälts-techno", "K17_Bunker_Long_F", "H12_Hat_Tape_909", "H11_Ride_Crunch", "P22_Rim_Crack", "P18_Anvil", "P50_Ror_Mork", "B13_Growl_Bass_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Stålpressen", "Rå och hård: ångvälts-techno", "K13_Stampen", "H09_Hard_Closed_Dist", "H10_Open_Trash", "P22_Rim_Crack", "P18_Anvil", "P15_Metal_Hit", "B14_Dist_Saw_Bass_F", "S12_Industrial_Stab_Fm" },
    // Mörkt och vasst (KOLV 1.3): tighta metallhats, vassa claps och djupa toms, mörka rör och plåtslag, syntade i 96 kHz
    { "Precisionsverk", "Mörkt och vasst", "K25_Hardgroove_Tight", "H25_Tight_Stal", "H33_Open_Vass", "C20_Clap_Vass", "P49_Tom_Djup", "P52_Plat_Kort", "B21_Techno_Bas_F", "S12_Industrial_Stab_Fm" },
    { "Svart Rör", "Mörkt och vasst", "K24_Berlin_Deep_F", "H27_Tight_Mork", "H34_Open_Mork", "C21_Clap_Mork", "P50_Ror_Mork", "P51_Rim_Djup", "B20_Sub_Sine_F", "S08_Minor_Ring_Fm" },
    { "Vass Klapp", "Mörkt och vasst", "K23_Peak_Punch", "H26_Tight_Nal", "H33_Open_Vass", "C22_Clap_Hard", "P52_Plat_Kort", "P49_Tom_Djup", "B22_Offbeat_Ren_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Nattskift", "Mörkt och vasst", "K29_Stad_Kick_F", "H29_Tight_Kross", "H35_Open_Stal", "C23_Clap_Kort", "P49_Tom_Djup", "F01_Stad_F", "B13_Growl_Bass_F", "F12_Gjutklocka_F" },
    { "Tunga Hattar", "Mörkt och vasst", "K15_Hardgroove_909", "H30_Tight_Lang", "H34_Open_Mork", "C20_Clap_Vass", "P51_Rim_Djup", "P17_Metal_Pipe", "B14_Dist_Saw_Bass_F", "S13_Hoover_Stab_Fm" },
    { "Kall Precision", "Mörkt och vasst", "K26_Rund_Minimal", "H31_Tight_Kall", "H33_Open_Vass", "C21_Clap_Mork", "P52_Plat_Kort", "P47_Clave_Clean", "B18_Tech_Pluck_F", "S08_Minor_Ring_Fm" },
    { "Mörk Skiftgång", "Mörkt och vasst", "K22_Grund_Techno_F", "H28_Tight_Tick", "H35_Open_Stal", "C22_Clap_Hard", "P50_Ror_Mork", "P22_Rim_Crack", "B21_Techno_Bas_F", "S02_Dub_Fm7_Echo" },
    { "Stålhatt", "Mörkt och vasst", "K13_Stampen", "H32_Tight_Fet", "H34_Open_Mork", "C23_Clap_Kort", "P49_Tom_Djup", "P18_Anvil", "B15_Grind_FM_Bass_F", "S12_Industrial_Stab_Fm" },
    // ---- RELEASE-kit (v1.9): de bästa kombinationerna för raka, färdiga spår ----
    { "Hardgroove Tape", "Release", "K15_Hardgroove_909", "H12_Hat_Tape_909", "H10_Open_Trash", "C22_Clap_Hard", "P43_Tom_909_Low", "P44_Tom_909_Mid", "B21_Techno_Bas_F", "S02_Dub_Fm7_Echo" },
    { "Drumcode Rull", "Release", "K23_Peak_Punch", "H14_Hat_Closed_Crisp", "H33_Open_Vass", "C10_Clap_Stack_Hard", "P22_Rim_Crack", "C19_Rim_909", "B01_Sub_Roll_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Peak Ride", "Release", "K27_909_Classic", "H17_Closed_Clean", "H16_Ride_Tech", "C08_Clap_Warehouse", "H16_Ride_Tech", "H20_Ride_Clean", "B22_Offbeat_Ren_F", "S09_Fifths_Stab_F" },
    { "Dub Djup", "Release", "K24_Berlin_Deep_F", "H18_Closed_Tight", "H34_Open_Mork", "C21_Clap_Mork", "P51_Rim_Djup", "P49_Tom_Djup", "B20_Sub_Sine_F", "S02_Dub_Fm7_Echo" },
};
inline constexpr int kNumKits = (int) (sizeof (kKits) / sizeof (kKits[0]));

// Vilka kit som passar varje stil (samma ordning som kStyles). AUTO väljer bland dessa med seeden.
inline constexpr const char* kStyleKits[][5] = {
    { "Minimal Ren", "Plastik Minimal", "Kall Härdning", "Hypnos Minimal", nullptr },          // LESS IS MORE
    { "Hypnos Minimal", "Plastik Minimal", "Minimal Ren", "Rullande Tunnel", nullptr },        // HYPNOS
    { "Plastik Minimal", "Glitch Labb", "Minimal Ren", "Hypnos Minimal", nullptr },            // SPASM
    { "Detroit 909", "Detroit Morgon", "Hardgroove 909", "Betong Grund", nullptr },            // BARA GROOVE
    { "Detroit 909", "Peak Time Ren", "Hardgroove 909", "Betong Grund", nullptr },             // LOOPVERKSTAD
    { "Dub Ren", "Dub Kanal", "Dimhamn", "Djuphavet", nullptr },                               // DUBKANAL
    { "Afro Ren", "Tribal Ren", "Minimal Ren", "Tech House Ren", nullptr },                    // SKEV SHUFFLE
    { "Valsverk Euklid", "Klockgjuteriet", "Smedjan", "Kall Härdning", nullptr },              // FASFÖRSKJUTNING
    { "Svensk Loop", "Hardgroove 97", "Varvet", "Hardgroove 909", nullptr },                   // SVENSK LOOP
    { "Industri Ren", "Industriell 909", "Betongbunker", "Stålverk", "Rostfabriken" },         // INDUSTRI
    { "Minimal Ren", "Kall Härdning", "Plastik Minimal", nullptr, nullptr },                   // SPARTANSK
    { "Dimhamn", "Djuphavet", "Dub Ren", "Berlin Djup", nullptr },                             // DIMMA
    { "Berlin Djup", "Rullande Tunnel", "Dub Kanal", "Lagerlokal", nullptr },                  // BETONGDUB
    { "Bunker 140", "Ångvälten", "Stålpressen", "Valsverk 140", "Järnverket" },                // HÅRD LOOP
    { "Klockgjuteriet", "Valsverk Euklid", "Minimal Ren", nullptr, nullptr },                  // SKIVSPELARE
    { "Acid Ren", "Acid Lager", "Rave 93", nullptr, nullptr },                                 // ACID MINIMAL
    { "Precisionsverk", "Mörk Skiftgång", "Kall Precision", "Stålhatt", nullptr },            // TVÅNG
    { "Stålhatt", "Tunga Hattar", "Nattskift", "Precisionsverk", nullptr },                   // PARANOIA
    { "Svart Rör", "Vass Klapp", "Mörk Skiftgång", "Berlin Djup", nullptr },              // SLÄPET
    { "Vass Klapp", "Svart Rör", "Precisionsverk", "Hardgroove 909", nullptr },           // STAMP
    { "Tunga Hattar", "Nattskift", "Stålhatt", "Bunker 140", nullptr },                        // FEBER
    { "Kall Precision", "Svart Rör", "Acid Ren", "Mörk Skiftgång", nullptr },             // SKRUV
    { "Hardgroove Tape", "Hardgroove 909", "Hardgroove 97", "Svensk Loop", nullptr },     // HARDGROOVE
    { "Drumcode Rull", "Svensk Loop", "Hardgroove Tape", "Mörk Skiftgång", nullptr },      // DRUMCODE RULL
    { "Peak Ride", "Peak Time Ren", "Drumcode Rull", "Dub Djup", nullptr },                // PEAK RIDE
};
inline constexpr int kNumStyleKitRows = (int) (sizeof (kStyleKits) / sizeof (kStyleKits[0]));

inline int kitIndexOf (const char* name) noexcept
{
    if (name == nullptr) return -1;
    for (int i = 0; i < kNumKits; ++i)
    {
        const char* a = kKits[i].name; const char* b = name;
        while (*a && *a == *b) { ++a; ++b; }
        if (*a == 0 && *b == 0) return i;
    }
    return -1;
}

// Kitet som AUTO väljer för en stil. variant = valfritt tal (seed), samma tal ger samma kit.
inline int autoKitFor (int style, unsigned variant) noexcept
{
    if (style < 0 || style >= kNumStyleKitRows) return kitIndexOf ("Betong Grund");
    int n = 0;
    while (n < 5 && kStyleKits[style][n] != nullptr) ++n;
    const int k = kitIndexOf (kStyleKits[style][variant % (unsigned) n]);
    return k >= 0 ? k : 0;
}

} // namespace kolv
