// Stroomprijzen (komende 24 uur) + familie-agenda op Heltec Vision Master E290 (e-ink 296x128)
// Prijzen: EnergyZero publieke API (EPEX day-ahead, NL)
// Agenda:  eigen Google Apps Script web-app (zie tools/agenda_apps_script.gs)
// Libraries: zie lib_deps in platformio.ini

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <math.h>
#include <heltec-eink-modules.h>
#include "inter_fonts.h"   // moderne lettertypes (Inter), zelfde map als deze sketch
#include "config.h"         // eigen instellingen, niet in git (zie config.example.h)

EInkDisplay_VisionMasterE290 display;

struct Uur { int uur; float prijs; };
Uur uren[24];
int aantalUren = 0;

struct Afspraak { time_t start; bool heleDag; char titel[61]; };
Afspraak afspraken[8];
int aantalAfspraken = 0;
int afsprakenIn24 = 0;
bool agendaOk = false;

// ---------------------------------------------------------------------------

void gaSlapen(int seconden) {
  esp_sleep_enable_timer_wakeup((uint64_t)seconden * 1000000ULL);
  esp_deep_sleep_start();
}

void toonFout(const char* msg) {
  display.clearMemory();
  display.setTextColor(BLACK);
  display.setFont(&InterBold11);
  display.setCursor(5, 30);
  display.print(msg);
  display.update();
}

// HTTPS GET + JSON parsen. Volgt redirects (nodig voor Apps Script).
bool haalJson(const String& url, JsonDocument& doc) {
  WiFiClientSecure client;
  client.setInsecure();  // zie toelichting; strakker: client.setCACert(...)
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setTimeout(15000);
  if (!http.begin(client, url)) return false;
  int code = http.GET();
  if (code != 200) { http.end(); return false; }
  String body = http.getString();
  http.end();
  return !deserializeJson(doc, body);
}

bool haalPrijzen() {
  time_t nu = time(nullptr);
  time_t start = nu - (nu % 3600);
  time_t eind  = start + 24 * 3600;
  char van[32], tot[32];
  strftime(van, sizeof van, "%Y-%m-%dT%H:00:00.000Z", gmtime(&start));
  strftime(tot, sizeof tot, "%Y-%m-%dT%H:00:00.000Z", gmtime(&eind));

  String url = String("https://api.energyzero.nl/v1/energyprices?fromDate=") + van +
               "&tillDate=" + tot + "&interval=4&usageType=1&inclBtw=false";
  JsonDocument doc;
  if (!haalJson(url, doc)) return false;

  // Groepeer per uur (werkt ook als de API kwartierprijzen teruggeeft)
  aantalUren = 0;
  String sleutelNu = "";
  float som = 0; int n = 0;
  for (JsonObject p : doc["Prices"].as<JsonArray>()) {
    String sleutel = String((const char*)p["readingDate"]).substring(0, 13);
    if (sleutel != sleutelNu && n > 0) {
      if (aantalUren < 24) uren[aantalUren++].prijs = som / n;
      som = 0; n = 0;
    }
    sleutelNu = sleutel;
    som += p["price"].as<float>();
    n++;
  }
  if (n > 0 && aantalUren < 24) uren[aantalUren++].prijs = som / n;
  // Prijs in euro's, niet afgerond; afronden op hele centen gebeurt bij het tekenen
  for (int i = 0; i < aantalUren; i++) {
    time_t t = start + i * 3600;
    uren[i].uur = localtime(&t)->tm_hour;
    uren[i].prijs = (uren[i].prijs + OPSLAG_LEVERANCIER + ENERGIEBELASTING) * BTW;
  }
  return aantalUren > 0;
}

bool haalAgenda() {
  JsonDocument doc;
  if (!haalJson(String(AGENDA_URL) + "?token=" + AGENDA_TOKEN, doc)) return false;
  if (!doc["error"].isNull()) return false;
  afsprakenIn24 = doc["n24"] | 0;
  aantalAfspraken = 0;
  for (JsonObject e : doc["ev"].as<JsonArray>()) {
    if (aantalAfspraken >= 8) break;
    Afspraak& a = afspraken[aantalAfspraken++];
    a.start = (time_t)(e["s"].as<long>());
    a.heleDag = e["a"].as<int>() == 1;
    strlcpy(a.titel, e["t"] | "", sizeof a.titel);
  }
  return true;
}

// ---------------------------------------------------------------------------
// Tekenen  (layout 296 x 128, landscape): agenda y 0-84, prijslijn y 87-112, statistiekbalk y 113-127

const char* DAGNAAM[]   = {"zondag","maandag","dinsdag","woensdag","donderdag","vrijdag","zaterdag"};
const char* DAGNAAM_HL[] = {"ZONDAG","MAANDAG","DINSDAG","WOENSDAG","DONDERDAG","VRIJDAG","ZATERDAG"};
const char* MAAND[]     = {"jan","feb","mrt","apr","mei","jun","jul","aug","sep","okt","nov","dec"};

int tekstBreedte(const GFXfont* f, const char* s) {
  int w = 0;
  for (; *s; s++) {
    uint8_t c = (uint8_t)*s;
    if (c < f->first || c > f->last) continue;
    w += f->glyph[c - f->first].xAdvance;
  }
  return w;
}

// Tekent tekst met baseline op y; geeft x na de tekst terug
int tekst(const GFXfont* f, int x, int y, const char* s, uint16_t kleur = BLACK) {
  display.setFont(f);
  display.setTextColor(kleur);
  display.setCursor(x, y);
  display.print(s);
  return x + tekstBreedte(f, s);
}

// Kapt af op maxW pixels met een '…' (teken 0x7F in de Inter-fonts)
void kapAf(const GFXfont* f, const char* in, char* uit, size_t len, int maxW) {
  strlcpy(uit, in, len);
  if (tekstBreedte(f, uit) <= maxW) return;
  int n = strlen(uit);
  char tmp[80];
  while (n > 0) {
    n--;
    while (n > 0 && uit[n - 1] == ' ') n--;
    memcpy(tmp, uit, n); tmp[n] = 0x7F; tmp[n + 1] = 0;
    if (tekstBreedte(f, tmp) <= maxW) break;
  }
  memcpy(uit, tmp, n + 2);
}

void stippelH(int x0, int x1, int y, int stap) { for (int x = x0; x < x1; x += stap) display.drawPixel(x, y, BLACK); }
void stippelV(int x, int y0, int y1, int stap) { for (int y = y0; y < y1; y += stap) display.drawPixel(x, y, BLACK); }

// Kalenderdagen tussen vandaag en t (0 = vandaag)
int dagVerschil(time_t t) {
  time_t nu = time(nullptr);
  struct tm m = *localtime(&nu);
  m.tm_hour = 0; m.tm_min = 0; m.tm_sec = 0;
  time_t middernacht = mktime(&m);
  if (t < middernacht) return 0;
  struct tm d = *localtime(&t);
  d.tm_hour = 12; d.tm_min = 0; d.tm_sec = 0;            // middag: veilig rond zomer/wintertijd
  return (int)((mktime(&d) - middernacht) / 86400);
}

// Driehoekje van 7 px breed en 7 px hoog, wit op de zwarte balk. y = onderkant van de tekst ernaast.
const int BALK_Y = 113;            // bovenkant van de statistiekbalk (y 113-127)
const int BALK_TEKST = BALK_Y + 11;  // baseline van de tekst in de balk

void pijl(int x, int y, bool omhoog) {
  for (int r = 0; r < 7; r++) {
    int hw = omhoog ? r / 2 : (6 - r) / 2;
    int yy = y - 7 + r;
    display.drawLine(x + 3 - hw, yy, x + 3 + hw, yy, WHITE);
  }
}

// Zwarte statistiekbalk onderaan: nu, laagste (pijl omlaag + uur), hoogste (pijl omhoog + uur),
// gemiddelde en het tijdstip van de laatste update (rechts).
void tekenBalk(int iMin, int iMax, float gem) {
  char buf[24];
  display.fillRect(0, BALK_Y, 296, 15, BLACK);
  time_t nu = time(nullptr);
  struct tm t = *localtime(&nu);
  snprintf(buf, sizeof buf, "%d %s %02d:%02d", t.tm_mday, MAAND[t.tm_mon], t.tm_hour, t.tm_min);
  tekst(&InterSemi9, 296 - 4 - tekstBreedte(&InterSemi9, buf), BALK_TEKST, buf, WHITE);
  if (aantalUren == 0) { tekst(&InterSemi9, 4, BALK_TEKST, "geen prijzen", WHITE); return; }

  int x = tekst(&InterSemi9, 4, BALK_TEKST, "nu ", WHITE);
  snprintf(buf, sizeof buf, "%ld", lroundf(uren[0].prijs * 100));
  x = tekst(&InterBold11, x, BALK_TEKST, buf, WHITE) + 8;
  int idx[2] = {iMin, iMax};
  for (int k = 0; k < 2; k++) {
    pijl(x, BALK_TEKST, k == 1);
    snprintf(buf, sizeof buf, "%ld", lroundf(uren[idx[k]].prijs * 100));
    x = tekst(&InterBold11, x + 9, BALK_TEKST, buf, WHITE) + 4;
    snprintf(buf, sizeof buf, "%02du", uren[idx[k]].uur);
    x = tekst(&InterSemi9, x, BALK_TEKST, buf, WHITE) + 8;
  }
  x = tekst(&InterSemi9, x, BALK_TEKST, "gem ", WHITE);
  snprintf(buf, sizeof buf, "%ld", lroundf(gem * 100));
  tekst(&InterBold11, x, BALK_TEKST, buf, WHITE);
}

// Agenda boven, tot en met y = AGENDA_ONDER. Geeft het aantal getoonde afspraken terug.
const int AGENDA_ONDER = 84;     // laagste baseline van een afspraak
const int STRIP_BOVEN  = 87;      // stippellijn boven de prijsstrook

void tekenAgenda() {
  const int x0 = 4, xr = 296 - 4;
  char buf[80];
  time_t nu = time(nullptr);
  struct tm vandaag = *localtime(&nu);

  // Datumkop (doet dienst als kop voor 'vandaag'); rechts ruimte voor "+N meer"
  snprintf(buf, sizeof buf, "%s %d %s", DAGNAAM[vandaag.tm_wday], vandaag.tm_mday, MAAND[vandaag.tm_mon]);
  int w = tekst(&InterBold11, x0, 12, buf);

  if (!agendaOk)            { stippelH(w + 4, xr, 9, 2); tekst(&InterMed11, x0, 27, "Agenda niet bereikbaar"); return; }
  if (aantalAfspraken == 0) { stippelH(w + 4, xr, 9, 2); tekst(&InterMed11, x0, 27, "Geen afspraken"); return; }

  const int tijdW = tekstBreedte(&InterBold11, "00:00") + 6;
  int y = 13, vorige = 0, getoond = 0;
  for (int i = 0; i < aantalAfspraken; i++) {
    const Afspraak& a = afspraken[i];
    int d = dagVerschil(a.start);
    bool kop = d != vorige;
    if (y + 14 + (kop ? 15 : 0) > AGENDA_ONDER) break;       // past niet meer

    if (kop) {
      struct tm* s = localtime(&a.start);
      if (d == 1) snprintf(buf, sizeof buf, "MORGEN");
      else        snprintf(buf, sizeof buf, "%s %d", DAGNAAM_HL[s->tm_wday], s->tm_mday);
      y += 14;
      int kw = tekst(&InterSemi9, x0, y, buf);
      stippelH(kw + 4, xr, y - 3, 2);
      y += 1; vorige = d;
    }
    y += 14;
    int tx;
    if (a.heleDag) {
      display.fillRect(x0, y - 7, 4, 4, BLACK);              // blokje = hele dag
      tx = x0 + 8;
    } else {
      struct tm* s = localtime(&a.start);
      if (a.start <= nu) snprintf(buf, sizeof buf, "nu");
      else               snprintf(buf, sizeof buf, "%02d:%02d", s->tm_hour, s->tm_min);
      tekst(&InterBold11, x0, y, buf);
      tx = x0 + tijdW;
    }
    kapAf(&InterMed11, a.titel, buf, sizeof buf, xr - tx);
    tekst(&InterMed11, tx, y, buf);
    getoond++;
  }

  int meer = afsprakenIn24 - getoond;
  int streepEinde = xr;
  if (meer > 0) {
    snprintf(buf, sizeof buf, "+%d meer", meer);
    int mw = tekstBreedte(&InterSemi9, buf);
    tekst(&InterSemi9, xr - mw, 12, buf);
    streepEinde = xr - mw - 4;
  }
  stippelH(w + 4, streepEinde, 9, 2);
}

// Lijngrafiek (stapjes per uur) in een strook onderaan; de laagste prijs ligt op de onderrand van het scherm.
void tekenLijn(int iMin, int iMax, float gem) {
  if (aantalUren == 0) return;
  const int cx0 = 4, cx1 = 296 - 6, cy0 = 90, cy1 = 110;
  const int n = aantalUren;
  float mn = uren[iMin].prijs, mx = uren[iMax].prijs;
  float bereik = (mx - mn) > 0.0005f ? (mx - mn) : 0.0005f;
  auto xs = [&](int i) { return cx0 + (i * (cx1 - cx0) + n / 2) / n; };
  auto ys = [&](float v) { return cy1 - (int)lroundf((v - mn) / bereik * (cy1 - cy0)); };

  stippelH(0, 296, STRIP_BOVEN, 4);                          // scheiding met agenda
  stippelH(cx0, cx1, ys(gem), 4);                            // gemiddelde

  // Uurlijnen en -labels (elke 4 uur, op hele klokuren): label boven bij onder-gemiddeld, onder bij boven-gemiddeld
  char buf[8];
  for (int i = 0; i < n; i++) {
    if (uren[i].uur % 4 != 0) continue;
    int x = xs(i);
    stippelV(x, cy0 - 1, cy1 + 2, 3);
    snprintf(buf, sizeof buf, "%02d", uren[i].uur);
    int lw = tekstBreedte(&InterSemi9, buf);
    int ly = uren[i].prijs < gem ? cy0 + 9 : cy1 + 1;
    if (x + 3 + lw > 296) continue;
    display.fillRect(x + 2, ly - 8, lw + 2, 10, WHITE);
    tekst(&InterSemi9, x + 3, ly, buf);
  }

  // Lijn, 2 px dik
  for (int i = 0; i < n; i++) {
    int y = ys(uren[i].prijs), xa = xs(i), xb = xs(i + 1);
    display.drawLine(xa, y, xb, y, BLACK);
    display.drawLine(xa, y + 1, xb, y + 1, BLACK);
    if (i > 0) {
      int yp = ys(uren[i - 1].prijs);
      display.drawLine(xa, yp, xa, y, BLACK);
      display.drawLine(xa + 1, yp, xa + 1, y, BLACK);
    }
  }

  // Markeringen: nu, laagste, hoogste
  int punten[3][2] = {{xs(0) + 3, ys(uren[0].prijs)}, {xs(iMin) + 2, ys(mn)}, {xs(iMax) + 2, ys(mx)}};
  for (auto& p : punten) {
    int py = max(cy0 + 2, min(p[1], cy1 - 2));
    display.fillRect(p[0] - 3, py - 3, 7, 7, WHITE);
    display.fillRect(p[0] - 2, py - 2, 5, 5, BLACK);
  }
}

void teken() {
  display.clearMemory();
  int iMin = 0, iMax = 0; float som = 0;
  for (int i = 0; i < aantalUren; i++) {
    if (uren[i].prijs < uren[iMin].prijs) iMin = i;
    if (uren[i].prijs > uren[iMax].prijs) iMax = i;
    som += uren[i].prijs;
  }
  float gem = aantalUren ? som / aantalUren : 0;
  tekenAgenda();
  tekenLijn(iMin, iMax, gem);
  tekenBalk(iMin, iMax, gem);
  display.update();
}

// ---------------------------------------------------------------------------

// Wifi + NTP, als één blok opnieuw geprobeerd met exponentiële wachttijd (2, 4, 8, 16 s, max 30 s).
// Geeft nullptr terug bij succes, anders de foutmelding van de laatste poging.
const int VERBIND_POGINGEN = 5;

const char* verbind() {
  const char* fout = "Geen wifi";
  unsigned long wacht = 2000;
  for (int poging = 1; poging <= VERBIND_POGINGEN; poging++) {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(500);

    if (WiFi.status() == WL_CONNECTED) {
      configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org");
      struct tm tmNu;
      if (getLocalTime(&tmNu, 15000)) return nullptr;
      fout = "Geen tijd (NTP)";
    } else {
      fout = "Geen wifi";
    }

    if (poging < VERBIND_POGINGEN) {
      delay(wacht);
      wacht = min(wacht * 2, 30000UL);
    }
  }
  WiFi.disconnect(true);
  return fout;
}

void setup() {
  display.landscape();

  // Na stroom erop of RST: even wakker blijven, zodat uploaden zonder knoppen lukt.
  // Bij wekken door de timer slaat hij dit over. Instellen in config.h.
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) {
    delay(UPLOAD_VENSTER_SEC * 1000UL);
  }

  const char* fout = verbind();
  if (fout) { toonFout(fout); gaSlapen(600); }

  bool prijzenOk = haalPrijzen();
  agendaOk = haalAgenda();
  if (!prijzenOk && !agendaOk) toonFout("Ophalen mislukt");
  else teken();

  WiFi.disconnect(true);

  // Elk half uur verversen (afspraken verschuiven sneller dan prijzen)
  time_t nu = time(nullptr);
  gaSlapen(1800 - (nu % 1800) + 30);
}

void loop() {}