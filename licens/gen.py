#!/usr/bin/env python3
"""MASKINHALLEN-licensnycklar.

Skapar nycklar EN gång (finns filen redan används den), och skriver LicensPool.h
med SHA-256-hashar till varje plugin-repo. Nycklarna själva hamnar bara i
keys/*.txt, som laddas upp i Payhip och aldrig byggs in i pluginen.

  python3 gen.py
"""
import hashlib, os, secrets, sys

ALFA = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"   # Crockford base32: inga I, L, O, U
HASH_BYTES = 10
PER_PLUGIN = 2000
BUNDLE = 3000
HERE = os.path.dirname(os.path.abspath(__file__))
KEYS = os.path.join(HERE, "keys")

# produkt, repo-mapp, källmapp, köplänk, demo-ankare
PRODUKTER = [
    ("KOLV", "kolv-vsti", "src", "https://payhip.com/b/byKko", "kolv"),
    ("FRÄS", "fras-vsti", "src", "https://payhip.com/b/yeWTr", "fras"),
    ("SMIDET", "smidet-vsti", "src", "https://payhip.com/b/IN3fC", "smidet"),
    ("KULVERT", "kulvert-vsti", "Source", "https://payhip.com/b/9o0YI", "kulvert"),
    ("SMUTS", "smuts-vsti", "src", "https://payhip.com/b/UZWOH", "smuts"),
    ("VENTIL", "ventil-vsti", "src", "https://payhip.com/b/AHBvo", "ventil"),
    ("TURBIN", "turbin-vsti", "src", "https://payhip.com/b/kCEl0", "turbin"),
    ("ARMERING", "armering-vsti", "src", "https://payhip.com/b/NwXHu", "armering"),
    ("FUKT", "fukt-vsti", "src", "https://payhip.com/b/bFKRd", "fukt"),
    ("SPÅN", "span-vsti", "src", "https://payhip.com/b/IFrN9", "span"),
    ("GRUND", "grund-vsti", "Source", "https://payhip.com/b/gja71", "grund"),
    ("FASFEL", "fasfel-vsti", "Source", "https://payhip.com/b/pRqF1", "fasfel"),
    ("ALLANROP", "allanrop-vsti", "src", "https://payhip.com/b/UdzMH", "allanrop"),
]

def ny_nyckel():
    s = "".join(secrets.choice(ALFA) for _ in range(16))
    return "-".join(s[i:i + 4] for i in range(0, 16, 4))

def nycklar(namn, antal):
    os.makedirs(KEYS, exist_ok=True)
    p = os.path.join(KEYS, f"{namn}-nycklar.txt")
    if os.path.exists(p):
        return [l.strip() for l in open(p, encoding="utf-8") if l.strip()]
    ks, sett = [], set()
    while len(ks) < antal:
        k = ny_nyckel()
        if k not in sett:
            sett.add(k); ks.append(k)
    open(p, "w", encoding="utf-8").write("\n".join(ks) + "\n")
    return ks

def h(k):
    norm = k.replace("-", "").upper()
    return hashlib.sha256(("MASKINHALLEN-LICENS-v1:" + norm).encode()).digest()[:HASH_BYTES]

def c_array(name, keys):
    rows = []
    for k in sorted(h(x) for x in keys):
        rows.append("    " + ", ".join(f"0x{b:02x}" for b in k) + ",")
    return f"inline constexpr uint8_t {name}[] = {{\n" + "\n".join(rows) + "\n};\n"

def main():
    root = sys.argv[1] if len(sys.argv) > 1 else "/home/claude"
    bundle = nycklar("BUNDLE", BUNDLE)
    for namn, repo, src, kop, ankare in PRODUKTER:
        fil = namn.replace("Ä", "A").replace("Å", "A")
        ks = nycklar(fil, PER_PLUGIN)
        out = f"""#pragma once
// Skapad av licens/gen.py. Ändra inte för hand.
// Bara SHA-256-hashar (de {HASH_BYTES} första byten) av nycklarna, inte nycklarna själva.
#include <cstdint>

namespace licens
{{
inline constexpr const char* kProdukt = "{namn}";
inline constexpr const char* kKopUrl = "{kop}";
inline constexpr const char* kDemoUrl = "https://phunkshunz.github.io/maskinhallen/#{ankare}";
inline constexpr int kHashBytes = {HASH_BYTES};
inline constexpr int kPoolN = {len(ks)};
inline constexpr int kBundleN = {len(bundle)};
{c_array("kPool", ks)}
{c_array("kBundle", bundle)}
}} // namespace licens
"""
        d = os.path.join(root, repo, src)
        if os.path.isdir(d):
            open(os.path.join(d, "LicensPool.h"), "w", encoding="utf-8").write(out)
            print("skrev", os.path.join(d, "LicensPool.h"), len(ks))
        else:
            print("SAKNAS", d)

if __name__ == "__main__":
    main()
