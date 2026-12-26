# Handover: stroomprijzen + agenda op Heltec Vision Master E290

## Wat het is
ESP32-S3-bordje (Heltec Vision Master E290) met zwart-wit e-ink-scherm 296×128 (landscape).
Toont bovenin de eerstvolgende afspraken uit de Google-familieagenda, daaronder een lijngrafiek
van de stroomprijzen en onderaan een statistiekbalk met prijzen. Elk half uur wakker worden, ophalen, tekenen, daarna deep sleep.

## Opbouw
- `src/main.cpp` – alles: wifi, NTP (TZ `CET-1CEST,M3.5.0,M10.5.0/3`), ophalen, tekenen, slaap.
  `verbind()` doet wifi + NTP samen met max. 5 pogingen en exponentiële backoff (2/4/8/16 s);
  pas na de laatste mislukte poging komt de foutmelding op het scherm en slaapt hij 10 minuten.
- `include/config.h` – eigen instellingen (wifi, agenda-URL/token, opslag, energiebelasting, BTW,
  `UPLOAD_VENSTER_SEC`). **Staat in .gitignore, nooit committen of tonen.** Voorbeeld: `config.example.h`.
- `include/inter_fonts.h` – gegenereerde Adafruit-GFX-fonts uit Inter: `InterBig` (30px),
  `InterBold11`, `InterMed11`, `InterSemi9`. Tekens 0x20–0x7E plus 0x7F = '…'. Alleen ASCII.
- `tools/agenda_apps_script.gs` – Google Apps Script web-app; geeft
  `{"n24": <aantal in 24u>, "ev": [{"s": unix-start, "a": 0|1 hele dag, "t": "titel"}]}`.
  Beveiligd met `?token=`. Titels worden daar al naar ASCII omgezet.

## Databronnen
- Prijzen: `https://api.energyzero.nl/v1/energyprices?fromDate=…Z&tillDate=…Z&interval=4&usageType=1&inclBtw=false`
  → `Prices[].price` (EUR/kWh, kaal) en `readingDate` (UTC). Code groepeert per uur (voor als er
  kwartierprijzen komen). Eindprijs = (kaal + opslag + energiebelasting) × BTW, in euro's, **niet
  afronden bij opslaan**; afronden op hele centen gebeurt pas bij het tekenen.
- Day-ahead-prijzen voor morgen komen rond 13:00; daarvoor zijn er minder dan 24 uren ("na 13u").
- Apps Script redirect naar googleusercontent → `HTTPC_STRICT_FOLLOW_REDIRECTS` is nodig.
- TLS staat nu op `setInsecure()` (bewuste keuze voor publieke data; kan strakker met root-CA).

## Layout (pixels, landscape) – "optie C"
- Agenda y 0–84 over de volle breedte: datumkop (geldt als "vandaag"), dagkoppen (MORGEN,
  ZONDAG 20), tijd vet, titel afgekapt met '…', blokje = hele dag, "+N meer" rechts in de
  datumregel als niet alles past (`AGENDA_ONDER = 84`, ruimte voor 5 regels).
- Prijsstrook y 87–112 (`tekenLijn`): stippellijn als scheiding, 2px dikke stapjeslijn per uur,
  laagste prijs op y 110, hoogste op y 90; stippellijn = gemiddelde; vierkante markeringen bij
  nu/laagste/hoogste. Verticale stippellijnen op hele klokuren deelbaar door 4, met uurlabel
  bovenaan als de prijs dan onder gemiddeld is, onderaan als erboven.
- Statistiekbalk onderaan y 113–127 (`tekenBalk`, zwart, witte tekst): `nu <ct>`, ▼ laagste +
  uur, ▲ hoogste + uur, `gem <ct>`; rechts datum + tijd van de laatste update. Pijlen zijn
  getekende driehoekjes (`pijl()`).
- Alle prijzen in hele centen (afgerond bij tekenen). Geen grote "nu"-prijs meer.
- Mock-weergave maken: `python3 tools/mock/mock.py <map>` (PIL + Inter).

## Valkuilen
- De library (`todd-herbert/heltec-eink-modules`) gebruikt een uitgeklede GFX: **geen
  `drawFastHLine`/`drawFastVLine`** → gebruik `drawLine`/`fillRect`/`drawPixel`.
- Board in PlatformIO is bewust `heltec_wifi_lora_32_V3` met flags `-D ARDUINO_USB_CDC_ON_BOOT=1`
  en `-D Vision_Master_E290` (volgens de library-docs).
- Tijdens deep sleep is er geen USB-poort. Uploaden binnen `UPLOAD_VENSTER_SEC` na reset, of
  handmatig: BOOT vasthouden, RST drukken, BOOT loslaten, uploaden, daarna RST.
- Afgeronde getallen: `%.0f` rondt ,5 naar even af, `lroundf` naar boven; verschil is verwaarloosbaar.

## Status
- Draait in Arduino IDE; PlatformIO-build is gecontroleerd: `pio run` slaagt zonder fouten of
  waarschuwingen in eigen code (RAM 14%, flash 34% van 3,3 MB). Gebouwd met `config.example.h` als
  `config.h`, dus de echte `config.h` is niet gebruikt.
- Nog **niet** gedaan: `pio run -t upload` en `pio device monitor` op de hardware.
- Niet getest op hardware: het echte uiterlijk van optie C (alleen gebouwd, niet op het scherm gezien) en het gedrag van de API's
  (bijv. of EnergyZero hourly of kwartierwaarden teruggeeft).

## Bouwen in een beperkte omgeving (bijv. cloud-sessie)
- `platformio.ini` gebruikt het PlatformIO-register (`platform = espressif32`, libs op naam). Is
  `api.registry.platformio.org` geblokkeerd, dan faalt `pio run` direct. Werkende omweg: platform
  `pioarduino/platform-espressif32` (release-zip op GitHub), libraries via `git clone` en
  `file://`-pad in `lib_deps`, en `tool-scons` handmatig neerzetten (`pip install scons`, kopieer
  naar `~/.platformio/packages/tool-scons` met `package.json` en `.piopm`).
- De waarschuwing "esp-idf-size: No such option '--ng'" bij het linken is onschuldig.

## Werkafspraken
- Gebruiker spreekt Nederlands; code-commentaar en schermteksten in het Nederlands.
- Geen geheimen (wifi, token, script-URL) in commits, logs of output.
