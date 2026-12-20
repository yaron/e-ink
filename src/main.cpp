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
// Tekenen  (layout 296 x 128, landscape)

const int SPLIT_X = 125;   // stippellijn tussen grafiek en agenda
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

void tekenPrijzen() {
  char buf[24];
  if (aantalUren == 0) { tekst(&InterBold11, 4, 60, "Geen prijzen"); return; }

  // Grote huidige prijs
  snprintf(buf, sizeof buf, "%.0f", uren[0].prijs * 100);
  for (char* p = buf; *p; p++) if (*p == '.') *p = ',';
  int x = tekst(&InterBig, 4, 27, buf);
  tekst(&InterSemi9, x + 5, 15, "ct/kWh");
  tekst(&InterSemi9, x + 5, 27, "nu");

  float mn = 99, mx = -99, som = 0; int iMin = 0, iMax = 0;
  for (int i = 0; i < aantalUren; i++) {
    if (uren[i].prijs < mn) { mn = uren[i].prijs; iMin = i; }
    if (uren[i].prijs > mx) { mx = uren[i].prijs; iMax = i; }
    som += uren[i].prijs;
  }
  float gem = som / aantalUren;
  float onder = mn < 0 ? mn : 0;
  float bereik = (mx - onder) > 0.001 ? (mx - onder) : 0.001;

  const int gx = 6, gy = 46, gh = 64, bw = 5;   // staven tussen y=46 en y=110
  const int nulY = gy + gh;
  auto yv = [&](float v) { return gy + gh - (int)lroundf((v - onder) / bereik * gh); };

  for (int i = 0; i < aantalUren; i++) {
    int bx = gx + i * bw, y = yv(uren[i].prijs);
    int top = min(y, nulY), h = abs(nulY - y); if (h < 2) h = 2;
    if (i == 0 || i == iMin) {
      display.fillRect(bx, top, bw - 1, h, BLACK);           // nu en goedkoopste: dicht
    } else {
      for (int yy = top; yy < top + h; yy++)                  // overige: grijs (dither) met dichte bovenrand
        for (int xx = bx; xx < bx + bw - 1; xx++)
          if (((xx + yy) & 1) == 0 || yy == top) display.drawPixel(xx, yy, BLACK);
    }
  }
  stippelH(gx - 2, gx + 24 * bw, yv(gem), 3);                // gemiddelde
  display.drawLine(gx - 2, nulY, gx - 2 + 24 * bw, nulY, BLACK);

  // Prijs boven het goedkoopste en het duurste uur (met witte achtergrond)
  auto prijsLabel = [&](int i) {
    snprintf(buf, sizeof buf, "%ld", lroundf(uren[i].prijs * 100));
    int lw = tekstBreedte(&InterSemi9, buf);
    int lx = gx + i * bw + (bw - 1) / 2 - lw / 2;
    lx = max(0, min(lx, SPLIT_X - 4 - lw));
    int ly = min(yv(uren[i].prijs), nulY) - 3;
    display.fillRect(lx - 1, ly - 9, lw + 2, 10, WHITE);
    tekst(&InterSemi9, lx, ly, buf);
  };
  prijsLabel(iMin);
  if (iMax != iMin) prijsLabel(iMax);

  // Urenas
  for (int i = 0; i < aantalUren; i += 6) {
    int bx = gx + i * bw;
    display.drawLine(bx, nulY + 1, bx, nulY + 2, BLACK);
    snprintf(buf, sizeof buf, "%02d", uren[i].uur);
    tekst(&InterSemi9, bx, nulY + 13, buf);
  }
  if (aantalUren < 24) tekst(&InterSemi9, gx + aantalUren * bw + 3, nulY - 4, "na 13u");
}

void tekenAgenda() {
  const int x0 = SPLIT_X + 6, xr = 296 - 3;
  char buf[80];
  time_t nu = time(nullptr);
  struct tm vandaag = *localtime(&nu);

  // Datumkop (doet dienst als kop voor 'vandaag')
  snprintf(buf, sizeof buf, "%s %d %s", DAGNAAM[vandaag.tm_wday], vandaag.tm_mday, MAAND[vandaag.tm_mon]);
  int w = tekst(&InterBold11, x0, 13, buf);
  stippelH(w + 4, xr, 10, 2);

  if (!agendaOk)            { tekst(&InterMed11, x0, 32, "Agenda niet bereikbaar"); return; }
  if (aantalAfspraken == 0) { tekst(&InterMed11, x0, 32, "Geen afspraken"); return; }

  const int tijdW = tekstBreedte(&InterBold11, "00:00") + 6;
  int y = 16, vorige = 0, getoond = 0;
  for (int i = 0; i < aantalAfspraken; i++) {
    const Afspraak& a = afspraken[i];
    int d = dagVerschil(a.start);
    bool kop = d != vorige;
    if (y + 14 + (kop ? 15 : 0) > 128) break;                // past niet meer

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
  if (meer > 0) {
    // rechtsboven in de datumregel, over de stippellijn heen
    snprintf(buf, sizeof buf, "+%d meer", meer);
    int mw = tekstBreedte(&InterSemi9, buf);
    display.fillRect(xr - mw - 3, 2, mw + 3, 12, WHITE);
    tekst(&InterSemi9, xr - mw, 13, buf);
  }
}

void teken() {
  display.clearMemory();
  tekenPrijzen();
  stippelV(SPLIT_X, 4, 124, 2);
  tekenAgenda();
  display.update();
}

// ---------------------------------------------------------------------------

void setup() {
  display.landscape();

  // Na stroom erop of RST: even wakker blijven, zodat uploaden zonder knoppen lukt.
  // Bij wekken door de timer slaat hij dit over. Instellen in config.h.
  if (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_TIMER) {
    delay(UPLOAD_VENSTER_SEC * 1000UL);
  }

  WiFi.begin(WIFI_SSID, WIFI_PASS);
  for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) delay(500);
  if (WiFi.status() != WL_CONNECTED) { toonFout("Geen wifi"); gaSlapen(600); }

  configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", "pool.ntp.org");
  struct tm tmNu;
  if (!getLocalTime(&tmNu, 15000)) { toonFout("Geen tijd (NTP)"); gaSlapen(600); }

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