// Kopieer dit bestand naar include/config.h en vul je eigen gegevens in.
// config.h wordt nooit door een nieuwe versie van de sketch overschreven.
#pragma once

// Wifi
const char* WIFI_SSID = "JOUW_WIFI";
const char* WIFI_PASS = "JOUW_WACHTWOORD";

// Web-app-URL van het Apps Script (eindigt op /exec) en hetzelfde token als in het script
const char* AGENDA_URL   = "https://script.google.com/macros/s/XXXXXXXX/exec";
const char* AGENDA_TOKEN = "VERVANG-DOOR-EEN-LANG-WILLEKEURIG-GEHEIM";

// Bedragen in EUR per kWh, EXCLUSIEF btw. Vul in uit je ANWB-contract.
// Allemaal 0 = kale beursprijs (wel incl. 21% btw).
const float OPSLAG_LEVERANCIER = 0.0;
const float ENERGIEBELASTING   = 0.0;
const float BTW                = 1.21;

// Seconden wakker na stroom erop of RST (tijd om te uploaden). 0 = uit.
const int UPLOAD_VENSTER_SEC = 30;
