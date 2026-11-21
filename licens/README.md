# MASKINHALLEN-licenser

Nyckellistorna i klartext ligger INTE här. De finns bara hos ägaren. Repot har bara hashar (LicensPool.h).

- `keys/<MASKIN>-nycklar.txt`: 2000 nycklar per maskin. Laddas upp i Payhip på maskinens produkt
  (Advanced Options → License keys → From a list).
- `keys/BUNDLE-nycklar.txt`: 3000 nycklar som låser upp ALLA maskiner. Laddas upp på bundle-produkten.
- `gen.py` skriver `LicensPool.h` (bara hashar) till varje plugin-repo. Kör den bara om nya nycklar
  behövs: befintliga nyckelfiler skrivs aldrig över.
- `Licens.h` är samma fil i alla maskiner. `inject.py` lade in den.

Läcker en nyckel: ta bort raden ur nyckelfilen, kör gen.py och bygg en ny version.
