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
    { "Peak Time Ren", "Rena grundkit", "K23_Peak_Punch", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P13_Cowbell_Dark", "P27_Conga_Mute", "B22_Offbeat_Ren_F", "S12_Industrial_Stab_Fm" },
    { "Berlin Djup", "Rena grundkit", "K24_Berlin_Deep_F", "H18_Closed_Tight", "H19_Open_Clean", "C19_Rim_909", "P11_Conga_Low", "P47_Clave_Clean", "B20_Sub_Sine_F", "S02_Dub_Fm7_Echo" },
    { "Hardgroove 909", "Rena grundkit", "K25_Hardgroove_Tight", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P13_Cowbell_Dark", "P27_Conga_Mute", "B22_Offbeat_Ren_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Tech House Ren", "Rena grundkit", "K25_Hardgroove_Tight", "H14_Hat_Closed_Crisp", "H19_Open_Clean", "C19_Rim_909", "P27_Conga_Mute", "P22_Rim_Crack", "B13_Growl_Bass_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Tribal Ren", "Rena grundkit", "K21_Tribal_Tom_Kick", "H18_Closed_Tight", "H19_Open_Clean", "P41_Woodblock_Tribal", "P11_Conga_Low", "P22_Rim_Crack", "B21_Techno_Bas_F", "S10_Skew_Detuned_Fm" },
    { "Detroit 909", "Rena grundkit", "K27_909_Classic", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P04_Metal_FM", "P47_Clave_Clean", "B01_Sub_Roll_F", "S02_Dub_Fm7_Echo" },
    { "Minimal Ren", "Rena grundkit", "K26_Rund_Minimal", "H18_Closed_Tight", "H21_Hat_Pedal", "C19_Rim_909", "P10_Blip_Low", "P47_Clave_Clean", "B18_Tech_Pluck_F", "S08_Minor_Ring_Fm" },
    { "Dub Ren", "Rena grundkit", "K24_Berlin_Deep_F", "H17_Closed_Clean", "H21_Hat_Pedal", "C19_Rim_909", "P27_Conga_Mute", "P47_Clave_Clean", "B20_Sub_Sine_F", "S02_Dub_Fm7_Echo" },
    { "Afro Ren", "Rena grundkit", "K25_Hardgroove_Tight", "H14_Hat_Closed_Crisp", "H19_Open_Clean", "P20_Hammer_Clank", "P15_Metal_Hit", "P17_Metal_Pipe", "B19_Rubber_Bass_F", "S08_Minor_Ring_Fm" },
    { "Acid Ren", "Rena grundkit", "K23_Peak_Punch", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P13_Cowbell_Dark", "P47_Clave_Clean", "B03_Acid_Squelch_F", "B04_Acid_Soft_F" },
    { "Industri Ren", "Rena grundkit", "K25_Hardgroove_Tight", "H17_Closed_Clean", "H19_Open_Clean", "C19_Rim_909", "P17_Metal_Pipe", "P20_Hammer_Clank", "B13_Growl_Bass_F", "S12_Industrial_Stab_Fm" },
    { "Industriell 909", "Klassiska kit", "K06_Industrial_Crushed", "H06_Industrial_6bit", "H03_Open", "C05_Rim", "P07_Woodblock_6bit", "P04_Metal_FM", "B05_Reese_Dist_F", "S06_Crushed_Noise_Chord" },
    { "Detroit Morgon", "Klassiska kit", "K01_909_Punch", "H01_Closed", "H03_Open", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B01_Sub_Roll_F", "S02_Dub_Fm7_Echo" },
    { "Plastik Minimal", "Klassiska kit", "K04_Minimal_Tight", "H02_Closed_Short", "H03_Open", "P14_Clave", "P10_Blip_Low", "P10_Blip_Low", "B03_Acid_Squelch_F", "S08_Minor_Ring_Fm" },
    { "Svensk Loop", "Klassiska kit", "K01_909_Punch", "H01_Closed", "H03_Open", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B02_Offbeat_F", "S04_Organ_Fm" },
    { "Dub Kanal", "Klassiska kit", "K02_Deep_Long", "H01_Closed", "H05_Closed_12bit", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B01_Sub_Roll_F", "S02_Dub_Fm7_Echo" },
    { "Acid Lager", "Klassiska kit", "K03_Distorted", "H01_Closed", "H03_Open", "C05_Rim", "P10_Blip_Low", "P04_Metal_FM", "B03_Acid_Squelch_F", "B04_Acid_Soft_F" },
    { "Rave 93", "Klassiska kit", "K07_Hard_Clipped", "H01_Closed", "H03_Open", "C05_Rim", "P13_Cowbell_Dark", "P04_Metal_FM", "B08_Saw_Stab_Bass_F", "S05_Rave_Stab_Fm" },
    { "Tribal Mörker", "Klassiska kit", "K02_Deep_Long", "H02_Closed_Short", "H08_Open_Long_Metal", "P14_Clave", "P11_Conga_Low", "P12_Conga_High", "B10_Square_Sub_F", "S10_Skew_Detuned_Fm" },
    { "Betongbunker", "Klassiska kit", "K07_Hard_Clipped", "H05_Closed_12bit", "H03_Open", "C05_Rim", "P07_Woodblock_6bit", "P04_Metal_FM", "B05_Reese_Dist_F", "S06_Crushed_Noise_Chord" },
    { "Röstmaskin", "Klassiska kit", "K01_909_Punch", "H01_Closed", "H03_Open", "C05_Rim", "P06_Wood", "P10_Blip_Low", "B06_FM_Bass_F", "V01_Ah_F" },
    { "Glitch Labb", "Klassiska kit", "K05_Lofi_12bit", "H05_Closed_12bit", "H06_Industrial_6bit", "P14_Clave", "P10_Blip_Low", "P15_Metal_Hit", "B09_Pluck_Bass_F", "S10_Skew_Detuned_Fm" },
    { "Maskinrummet", "Klassiska kit", "K06_Industrial_Crushed", "H06_Industrial_6bit", "H08_Open_Long_Metal", "C05_Rim", "P07_Woodblock_6bit", "P04_Metal_FM", "B07_Rumble_Tone_F", "S01_Dub_Fm7_Dry" },
    { "Rullande Tunnel", "Techno: hypnotiskt, industriellt och dub", "K02_Deep_Long", "H02_Closed_Short", "H04_Ride", "C05_Rim", "P11_Conga_Low", "P06_Wood", "B01_Sub_Roll_F", "S08_Minor_Ring_Fm" },
    { "Hypnos Minimal", "Techno: hypnotiskt, industriellt och dub", "K04_Minimal_Tight", "H02_Closed_Short", "H03_Open", "P14_Clave", "P10_Blip_Low", "P10_Blip_Low", "B10_Square_Sub_F", "S10_Skew_Detuned_Fm" },
    { "Varvet", "Techno: hypnotiskt, industriellt och dub", "K15_Hardgroove_909", "H12_Hat_Tape_909", "H11_Ride_Crunch", "P22_Rim_Crack", "P17_Metal_Pipe", "P13_Cowbell_Dark", "B16_Hoover_Bass_F", "S13_Hoover_Stab_Fm" },
    { "Stålverk", "Techno: hypnotiskt, industriellt och dub", "K16_Anghammare", "H09_Hard_Closed_Dist", "H08_Open_Long_Metal", "P22_Rim_Crack", "P17_Metal_Pipe", "P04_Metal_FM", "B15_Grind_FM_Bass_F", "S12_Industrial_Stab_Fm" },
    { "Bunker 140", "Techno: hypnotiskt, industriellt och dub", "K13_Stampen", "H09_Hard_Closed_Dist", "H10_Open_Trash", "P22_Rim_Crack", "P13_Cowbell_Dark", "P04_Metal_FM", "B14_Dist_Saw_Bass_F", "S11_Rave_Stab_Dist_Fm" },
    { "Ångvalsen", "Techno: hypnotiskt, industriellt och dub", "K11_Angvalt", "H13_Hat_Shuffle_Fat", "H10_Open_Trash", "P22_Rim_Crack", "P20_Hammer_Clank", "P18_Anvil", "B13_Growl_Bass_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Dimhamn", "Techno: hypnotiskt, industriellt och dub", "K02_Deep_Long", "H05_Closed_12bit", "H07_Ride_Pitched_Verb", "C05_Rim", "P06_Wood", "P04_Metal_FM", "B10_Square_Sub_F", "S02_Dub_Fm7_Echo" },
    { "Djuphavet", "Techno: hypnotiskt, industriellt och dub", "K09_Sub_Boom_F", "H02_Closed_Short", "H07_Ride_Pitched_Verb", "P14_Clave", "P06_Wood", "P10_Blip_Low", "B01_Sub_Roll_F", "S03_Dub_Bbm7_Echo" },
    { "Ångvälten", "Rå och hård: ångvälts-techno", "K11_Angvalt", "H13_Hat_Shuffle_Fat", "H10_Open_Trash", "P22_Rim_Crack", "P17_Metal_Pipe", "P20_Hammer_Clank", "B13_Growl_Bass_F", "S11_Rave_Stab_Dist_Fm" },
    { "Hardgroove 97", "Rå och hård: ångvälts-techno", "K15_Hardgroove_909", "H12_Hat_Tape_909", "H10_Open_Trash", "P22_Rim_Crack", "P13_Cowbell_Dark", "P17_Metal_Pipe", "B14_Dist_Saw_Bass_F", "S13_Hoover_Stab_Fm" },
    { "Rostfabriken", "Rå och hård: ångvälts-techno", "K14_Rost_Kick_F", "H09_Hard_Closed_Dist", "H10_Open_Trash", "P22_Rim_Crack", "P20_Hammer_Clank", "P18_Anvil", "B15_Grind_FM_Bass_F", "S12_Industrial_Stab_Fm" },
    { "Valsverk 140", "Rå och hård: ångvälts-techno", "K18_Tunga_Vals", "H09_Hard_Closed_Dist", "H11_Ride_Crunch", "P22_Rim_Crack", "P17_Metal_Pipe", "P04_Metal_FM", "B16_Hoover_Bass_F", "S13_Hoover_Stab_Fm" },
    { "Lagerlokal", "Rå och hård: ångvälts-techno", "K17_Bunker_Long_F", "H12_Hat_Tape_909", "H11_Ride_Crunch", "P22_Rim_Crack", "P18_Anvil", "P13_Cowbell_Dark", "B13_Growl_Bass_F", "S14_Dub_Stab_Dirty_Fm" },
    { "Stålpressen", "Rå och hård: ångvälts-techno", "K13_Stampen", "H09_Hard_Closed_Dist", "H10_Open_Trash", "P22_Rim_Crack", "P18_Anvil", "P15_Metal_Hit", "B14_Dist_Saw_Bass_F", "S12_Industrial_Stab_Fm" },
};
inline constexpr int kNumKits = (int) (sizeof (kKits) / sizeof (kKits[0]));

// Vilka kit som passar varje stil (samma ordning som kStyles). AUTO väljer bland dessa med seeden.
inline constexpr const char* kStyleKits[][5] = {
    { "Minimal Ren", "Plastik Minimal", "Kall Härdning", "Hypnos Minimal", nullptr },          // LESS IS MORE
    { "Hypnos Minimal", "Plastik Minimal", "Minimal Ren", "Rullande Tunnel", nullptr },        // HYPNOS
    { "Plastik Minimal", "Glitch Labb", "Minimal Ren", "Hypnos Minimal", nullptr },            // SPASTIK
    { "Detroit 909", "Detroit Morgon", "Hardgroove 909", "Betong Grund", nullptr },            // MINIMAL NATION
    { "Detroit 909", "Peak Time Ren", "Hardgroove 909", "Betong Grund", nullptr },             // PURPOSE MAKER
    { "Dub Ren", "Dub Kanal", "Dimhamn", "Djuphavet", nullptr },                               // BASIC CHANNEL
    { "Afro Ren", "Tribal Ren", "Minimal Ren", "Tech House Ren", nullptr },                    // PERLON SKEV
    { "Valsverk Euklid", "Klockgjuteriet", "Smedjan", "Kall Härdning", nullptr },              // FASFÖRSKJUTNING
    { "Svensk Loop", "Hardgroove 97", "Varvet", "Hardgroove 909", nullptr },                   // SVENSK LOOP
    { "Industri Ren", "Industriell 909", "Betongbunker", "Stålverk", "Rostfabriken" },         // INDUSTRI
    { "Minimal Ren", "Kall Härdning", "Plastik Minimal", nullptr, nullptr },                   // LOSING CONTROL
    { "Dimhamn", "Djuphavet", "Dub Ren", "Berlin Djup", nullptr },                             // GAS
    { "Berlin Djup", "Rullande Tunnel", "Dub Kanal", "Lagerlokal", nullptr },                  // BERGHAIN DUB
    { "Bunker 140", "Ångvälten", "Stålpressen", "Valsverk 140", "Järnverket" },                // BIRMINGHAM
    { "Klockgjuteriet", "Valsverk Euklid", "Minimal Ren", nullptr, nullptr },                  // SKIVSPELARE
    { "Acid Ren", "Acid Lager", "Rave 93", nullptr, nullptr },                                 // ACID MINIMAL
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
