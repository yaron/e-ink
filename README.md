# Stroomprijzen + agenda op Heltec Vision Master E290

E-ink-scherm (296×128): bovenin een balk met nu/laagste/hoogste/gemiddelde prijs en het updatetijdstip,
daaronder de eerstvolgende afspraken uit Google Agenda, onderaan een lijngrafiek van de stroomprijzen
van de komende uren (EnergyZero, EPEX day-ahead). Ververst elk half uur en slaapt daartussen.

## Eerste keer

1. Open deze map in VS Code met de PlatformIO-extensie.
2. Kopieer `include/config.example.h` naar `include/config.h` en vul wifi, agenda-URL/token en tarieven in.
   `config.h` staat in `.gitignore`.
3. Zet het Apps Script uit `tools/agenda_apps_script.gs` op script.google.com (instructies bovenin dat bestand).
4. Build en upload met de PlatformIO-knoppen in de statusbalk (✓ = build, → = upload).

Of vanaf de command line: `pio run` (build), `pio run -t upload` (upload), `pio device monitor`.
De build is gecontroleerd met PlatformIO 6 (RAM 14%, flash 34%).

## Uploaden terwijl het bordje slaapt

- Binnen `UPLOAD_VENSTER_SEC` seconden na stroom erop of RST kan het gewoon.
- Anders: houd BOOT ingedrukt, druk kort op RST, laat BOOT los, upload, druk daarna op RST.

## Mappen

- `src/main.cpp` – de sketch
- `include/inter_fonts.h` – gegenereerde Inter-lettertypes (SIL Open Font License)
- `tools/mock/mock.py` – maakt een mock-afbeelding van de schermindeling
- `include/config.example.h` – voorbeeldinstellingen
- `tools/agenda_apps_script.gs` – Google Apps Script dat afspraken als JSON levert
