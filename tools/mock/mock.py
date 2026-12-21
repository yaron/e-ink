"""Mock-weergaven (296x128, 1 bit) voor de indeling van het e-ink-scherm.
Gebruik: python3 tools/mock/mock.py <uitvoermap>
Maakt: c_strook_onder.png (4x vergroot) -- de gekozen indeling, zie CLAUDE.md."""
import sys, os
from PIL import Image, ImageDraw, ImageFont

F = "/usr/share/fonts/opentype/inter/Inter-%s.otf"
big, bold11, med11, semi9 = (ImageFont.truetype(F % n, s) for n, s in
                             [("Bold", 32), ("Bold", 11), ("Medium", 11), ("SemiBold", 9)])
W, H = 296, 128

# Voorbeeld: zondag 20 dec, 08:00. Prijzen (ct/kWh) voor 08..23 uur; morgen nog niet bekend.
START = 8
PRIJS = [30, 31, 27, 23, 20, 18, 17, 17, 19, 24, 31, 34, 33, 29, 26, 24]
AFSPRAKEN = [  # (dag, tijd of None = hele dag, titel)
    (0, "09:00", "Tandarts Noa"), (0, "10:30", "Zwemles"), (0, "12:30", "Lunch bij oma"),
    (0, "14:30", "Boodschappen doen"), (0, "17:00", "Voetbaltraining"),
    (1, "MORGEN", None), (1, None, "Kerstvakantie Noa"), (1, "09:00", "Huisarts"),
]

class Scherm:
    def __init__(s):
        s.im = Image.new("1", (W, H), 1); s.d = ImageDraw.Draw(s.im); s.d.fontmode = "1"
    def px(s, x, y):
        if 0 <= x < W and 0 <= y < H: s.im.putpixel((x, y), 0)
    def tekst(s, x, y, t, f, kleur=0):          # y = baseline, geeft x na tekst
        s.d.text((x, y), t, font=f, fill=kleur, anchor="ls"); return x + int(f.getlength(t))
    def stip_h(s, x0, x1, y, stap=2):
        for x in range(x0, x1, stap): s.px(x, y)
    def stip_v(s, x, y0, y1, stap=2):
        for y in range(y0, y1, stap): s.px(x, y)
    def wis(s, x0, y0, x1, y1): s.d.rectangle([x0, y0, x1, y1], fill=1)
    def zwart(s, x0, y0, x1, y1): s.d.rectangle([x0, y0, x1, y1], fill=0)
    def lijn(s, p, q, dik=1): s.d.line([p, q], fill=0, width=dik)
    def bewaar(s, pad): s.im.resize((W * 4, H * 4), Image.NEAREST).convert("L").save(pad)

UPDATE = "20 dec 08:00"

def pijl(s, x, y, omhoog):      # 7x6 driehoekje, y = baseline van de tekst ernaast
    if omhoog: pts = [(x, y - 1), (x + 6, y - 1), (x + 3, y - 7)]
    else:      pts = [(x, y - 7), (x + 6, y - 7), (x + 3, y - 1)]
    s.d.polygon(pts, fill=1)

def statbalk(s):
    """Zwarte balk: nu, laagste (pijl omlaag + tijd), hoogste (pijl omhoog + tijd), gem, update-tijdstip."""
    n = len(PRIJS); mn, mx = min(PRIJS), max(PRIJS)
    oy = 113
    s.zwart(0, oy, W - 1, oy + 14)
    uur = lambda i: "%02du" % ((START + i) % 24)
    x = 4
    x = s.tekst(x, oy + 11, "nu ", semi9, 1); x = s.tekst(x, oy + 11, str(PRIJS[0]), bold11, 1) + 8
    pijl(s, x, oy + 11, False); x = s.tekst(x + 9, oy + 11, str(mn), bold11, 1); x = s.tekst(x + 4, oy + 11, uur(PRIJS.index(mn)), semi9, 1) + 8
    pijl(s, x, oy + 11, True); x = s.tekst(x + 9, oy + 11, str(mx), bold11, 1); x = s.tekst(x + 4, oy + 11, uur(PRIJS.index(mx)), semi9, 1) + 8
    s.tekst(x, oy + 11, "gem ", semi9, 1); s.tekst(x + int(semi9.getlength("gem ")), oy + 11, str(round(sum(PRIJS) / n)), bold11, 1)
    s.tekst(W - 4 - int(semi9.getlength(UPDATE)), oy + 11, UPDATE, semi9, 1)

def maak_c(pad):
    """Agenda boven, lijngrafiek in een strook onderaan; laagste prijs op de onderrand van het scherm."""
    s = Scherm(); n = len(PRIJS); mn, mx = min(PRIJS), max(PRIJS); gem = sum(PRIJS) / n
    iMn, iMx = PRIJS.index(mn), PRIJS.index(mx)
    statbalk(s)
    cx0, cx1, cy0, cy1 = 4, W - 6, 90, 110
    xs = lambda i: cx0 + round(i * (cx1 - cx0) / n)
    ys = lambda v: cy1 - round((v - mn) / (mx - mn) * (cy1 - cy0))
    # Agenda
    x0, xr = 4, W - 4
    tw = int(bold11.getlength("00:00")) + 6
    w = s.tekst(x0, 12, "zondag 20 dec", bold11); s.stip_h(w + 4, xr - 52, 9)
    y = 13; getoond = 0; totaal = sum(1 for a in AFSPRAKEN if a[2])
    for dag, tijd, titel in AFSPRAKEN:
        if titel is None:
            if y + 29 > 84: break
            y += 14; kw = s.tekst(x0, y, tijd, semi9); s.stip_h(kw + 4, xr, y - 3); y += 1; continue
        if y + 14 > 84: break
        y += 14
        if tijd is None: s.zwart(x0, y - 7, x0 + 3, y - 4); tx = x0 + 8
        else: s.tekst(x0, y, tijd, bold11); tx = x0 + tw
        s.tekst(tx, y, titel, med11); getoond += 1
    if totaal > getoond:
        t = "+%d meer" % (totaal - getoond); s.tekst(xr - int(semi9.getlength(t)), 12, t, semi9)
    # Lijnstrook
    s.stip_h(0, W, 87, 4)
    s.stip_h(cx0, cx1, ys(gem), 4)
    for i, v in enumerate(PRIJS):
        s.lijn((xs(i), ys(v)), (xs(i + 1), ys(v)), 2)
        if i: s.lijn((xs(i), ys(PRIJS[i - 1])), (xs(i), ys(v)), 2)
    for i in range(0, n, 4):                                  # uurlabel: boven bij onder-gemiddeld, onder bij boven-gemiddeld
        s.stip_v(xs(i), cy0 - 1, cy1 + 2, 3)
        by = cy0 + 9 if PRIJS[i] < gem else cy1 + 1
        t = "%02d" % ((START + i) % 24)
        s.d.text((xs(i) + 3, by), t, font=semi9, fill=1, anchor="ls", stroke_width=1, stroke_fill=1)
        s.tekst(xs(i) + 3, by, t, semi9)
    for xx, yy in [(xs(0) + 3, ys(PRIJS[0])), (xs(iMn) + 2, ys(mn)), (xs(iMx) + 2, ys(mx))]:
        s.d.ellipse([xx - 3, yy - 3, xx + 3, yy + 3], fill=1, outline=0)
        s.d.ellipse([xx - 1, yy - 1, xx + 1, yy + 1], fill=0)
    s.bewaar(pad)

if __name__ == "__main__":
    u = sys.argv[1]; os.makedirs(u, exist_ok=True)
    maak_c(u + "/c_strook_onder.png")
