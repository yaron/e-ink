// Google Apps Script: geeft de komende afspraken als compacte JSON voor het e-ink scherm.
// Ga naar https://script.google.com > Nieuw project > plak dit > Implementeren > Nieuwe implementatie
//   Type: Web-app | Uitvoeren als: Ik | Toegang: Iedereen
// Kopieer de web-app-URL naar AGENDA_URL in de sketch.

const TOKEN = 'VERVANG-DOOR-EEN-LANG-WILLEKEURIG-GEHEIM';   // zelfde waarde als AGENDA_TOKEN in de sketch

// Agenda-ID's: 'primary' = je eigen hoofdagenda.
// Gedeelde familie-agenda: Google Agenda > Instellingen > (agenda) > "Agenda-ID" (eindigt op @group.calendar.google.com)
const CALENDAR_IDS = ['primary'];

const MIN_AANTAL = 4;      // minimaal zoveel afspraken teruggeven
const MAX_AANTAL = 8;
const VOORUIT_DAGEN = 14;  // hoe ver vooruit zoeken voor die minimaal 4

function doGet(e) {
  if (!e || !e.parameter || e.parameter.token !== TOKEN) {
    return json({ error: 'forbidden' });
  }
  const nu = new Date();
  const tot = new Date(nu.getTime() + VOORUIT_DAGEN * 24 * 3600 * 1000);
  const grens24 = nu.getTime() + 24 * 3600 * 1000;

  let items = [];
  CALENDAR_IDS.forEach(function (id) {
    const cal = id === 'primary' ? CalendarApp.getDefaultCalendar() : CalendarApp.getCalendarById(id);
    if (!cal) return;
    cal.getEvents(nu, tot).forEach(function (ev) {
      items.push({
        s: Math.floor(ev.getStartTime().getTime() / 1000),  // start, unix-tijd (UTC)
        a: ev.isAllDayEvent() ? 1 : 0,
        t: ascii(ev.getTitle() || '(geen titel)')
      });
    });
  });

  items.sort(function (x, y) { return x.s - y.s; });
  const in24 = items.filter(function (i) { return i.s * 1000 < grens24; }).length;
  const aantal = Math.min(MAX_AANTAL, Math.max(MIN_AANTAL, in24));

  return json({ n24: in24, ev: items.slice(0, aantal) });
}

// Het standaardlettertype van het scherm kent alleen ASCII: é -> e, emoji eruit
function ascii(s) {
  return s.normalize('NFD').replace(/[\u0300-\u036f]/g, '').replace(/[^\x20-\x7E]/g, '').trim().slice(0, 60);
}

function json(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj)).setMimeType(ContentService.MimeType.JSON);
}

// Handig om te testen in de editor (Uitvoeren > testUitvoer, kijk in het logboek)
function testUitvoer() {
  Logger.log(doGet({ parameter: { token: TOKEN } }).getContent());
}
