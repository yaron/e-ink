"""Mock-weergaven (296x128, 1 bit) voor de indeling van het e-ink-scherm.
Gebruik: python3 tools/mock/mock.py <uitvoermap>
Maakt: huidig.png, a_dynamisch.png, b_agenda_groot.png (4x vergroot)."""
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

def balkgrafiek(s, split, uren=PRIJS, start=START, bw=5, na13=True):
    mn, mx = min(uren), max(uren); n = len(uren)
    gx, gy, gh = 6, 46, 64; nul = gy + gh; bereik = mx
    yv = lambda v: gy + gh - round(v / bereik * gh)
    s.tekst(4, 27, str(uren[0]), big)
    xe = 4 + int(big.getlength(str(uren[0]))) + 5
    s.tekst(xe, 15, "ct/kWh", semi9); s.tekst(xe, 27, "nu", semi9)
    iMin, iMax = uren.index(mn), uren.index(mx)
    for i, v in enumerate(uren):
        bx, y = gx + i * bw, yv(v)
        if i in (0, iMin): s.zwart(bx, y, bx + bw - 2, nul)
        else:
            for yy in range(y, nul):
                for xx in range(bx, bx + bw - 1):
                    if (xx + yy) % 2 == 0 or yy == y: s.px(xx, yy)
    gem = sum(uren) / n
    s.stip_h(gx - 2, gx + n * bw, yv(gem), 3)
    s.lijn((gx - 2, nul), (gx - 2 + n * bw, nul))
    for i in (iMin, iMax):
        lbl = str(uren[i]); lw = int(semi9.getlength(lbl))
        lx = max(0, min(gx + i * bw + 2 - lw // 2, split - 4 - lw)); ly = yv(uren[i]) - 3
        s.wis(lx - 1, ly - 9, lx + lw + 1, ly + 1); s.tekst(lx, ly, lbl, semi9)
    for i in range(0, n, 6):
        bx = gx + i * bw; s.lijn((bx, nul + 1), (bx, nul + 2))
        s.tekst(bx, nul + 13, "%02d" % ((start + i) % 24), semi9)
    if na13: s.tekst(gx + n * bw + 3, nul - 4, "na 13u", semi9) if split - (gx + n * bw) > 40 else None

def agenda(s, x0, xr, y=16, dagkop="zondag 20 dec"):
    w = s.tekst(x0, 13, dagkop, bold11); s.stip_h(w + 4, xr, 10)
    tw = int(bold11.getlength("00:00")) + 6; getoond = 0
    for dag, tijd, titel in AFSPRAKEN:
        if titel is None:
            if y + 29 > H: break
            y += 14; kw = s.tekst(x0, y, tijd, semi9); s.stip_h(kw + 4, xr, y - 3); y += 1; continue
        if y + 14 > H: break
        y += 14
        if tijd is None: s.zwart(x0, y - 7, x0 + 3, y - 4); tx = x0 + 8
        else: s.tekst(x0, y, tijd, bold11); tx = x0 + tw
        t = titel
        while med11.getlength(t) > xr - tx: t = t[:-2].rstrip() + "\u2026" if t[-1] != "\u2026" else t[:-2] + "\u2026"
        s.tekst(tx, y, t, med11); getoond += 1
    meer = sum(1 for a in AFSPRAKEN if a[2]) - getoond
    return meer


UPDATE = "20 dec 08:00"

def pijl(s, x, y, omhoog):      # 7x6 driehoekje, y = baseline van de tekst ernaast
    if omhoog: pts = [(x, y - 1), (x + 6, y - 1), (x + 3, y - 7)]
    else:      pts = [(x, y - 7), (x + 6, y - 7), (x + 3, y - 1)]
    s.d.polygon(pts, fill=1)

def statbalk(s):
    """Zwarte balk: nu, laagste (pijl omlaag + tijd), hoogste (pijl omhoog + tijd), gem, update-tijdstip."""
    n = len(PRIJS); mn, mx = min(PRIJS), max(PRIJS)
    s.zwart(0, 0, W - 1, 14)
    uur = lambda i: "%02du" % ((START + i) % 24)
    x = 4
    x = s.tekst(x, 11, "nu ", semi9, 1); x = s.tekst(x, 11, str(PRIJS[0]), bold11, 1) + 8
    pijl(s, x, 11, False); x = s.tekst(x + 9, 11, str(mn), bold11, 1); x = s.tekst(x + 4, 11, uur(PRIJS.index(mn)), semi9, 1) + 8
    pijl(s, x, 11, True); x = s.tekst(x + 9, 11, str(mx), bold11, 1); x = s.tekst(x + 4, 11, uur(PRIJS.index(mx)), semi9, 1) + 8
    s.tekst(x, 11, "gem ", semi9, 1); s.tekst(x + int(semi9.getlength("gem ")), 11, str(round(sum(PRIJS) / n)), bold11, 1)
    s.tekst(W - 4 - int(semi9.getlength(UPDATE)), 11, UPDATE, semi9, 1)

def maak_huidig(pad):
    s = Scherm(); balkgrafiek(s, 125); s.stip_v(125, 4, 124); agenda(s, 131, 293); s.bewaar(pad)

def maak_a(pad):
    # Scheidingslijn volgt het aantal uren: breedte = bar-grafiek + marge; agenda krijgt de rest.
    n = len(PRIJS); split = max(6 + n * 5 + 6, 96)
    s = Scherm(); balkgrafiek(s, split, na13=False)
    s.stip_v(split, 4, 124); agenda(s, split + 6, 293); s.bewaar(pad)

def maak_b(pad):
    s = Scherm(); n = len(PRIJS)
    mn, mx = min(PRIJS), max(PRIJS); gem = sum(PRIJS) / n
    iMn, iMx = PRIJS.index(mn), PRIJS.index(mx)
    statbalk(s)
    # Lijngrafiek (stapjes per uur) over het hele scherm onder de balk; agenda erbovenop met wit randje
    cx0, cx1, cy0, cy1 = 4, W - 6, 36, 112
    xs = lambda i: cx0 + round(i * (cx1 - cx0) / n)
    ys = lambda v: cy1 - round((v - mn) / (mx - mn) * (cy1 - cy0))
    s.stip_h(cx0, cx1, ys(gem), 4)
    for i, v in enumerate(PRIJS):
        s.lijn((xs(i), ys(v)), (xs(i + 1), ys(v)), 2)
        if i: s.lijn((xs(i), ys(PRIJS[i - 1])), (xs(i), ys(v)), 2)
    for i in range(0, n, 4):
        s.lijn((xs(i), cy1 + 3), (xs(i), cy1 + 5)); s.tekst(xs(i) - 4, 127, "%02d" % ((START + i) % 24), semi9)
    s.lijn((cx0, cy1 + 3), (cx1, cy1 + 3))
    for i, (xx, yy) in {0: (xs(0) + 3, ys(PRIJS[0])), iMn: (xs(iMn) + 2, ys(mn)), iMx: (xs(iMx) + 2, ys(mx))}.items():
        s.d.ellipse([xx - 3, yy - 3, xx + 3, yy + 3], fill=1, outline=0)
        s.d.ellipse([xx - 1, yy - 1, xx + 1, yy + 1], fill=0)
    def halo(x, y, t, f):
        s.d.text((x, y), t, font=f, fill=1, anchor="ls", stroke_width=2, stroke_fill=1)
        return s.tekst(x, y, t, f)
    x0, xr = 4, W - 4
    tw = int(bold11.getlength("00:00")) + 6
    w = halo(x0, 27, "zondag 20 dec", bold11); s.stip_h(w + 4, xr, 24)
    y = 28
    for dag, tijd, titel in AFSPRAKEN:
        if titel is None:
            if y + 29 > 112: break
            y += 14; kw = halo(x0, y, tijd, semi9); s.stip_h(kw + 4, xr, y - 3); y += 1; continue
        if y + 14 > 112: break
        y += 14
        if tijd is None:
            s.wis(x0 - 1, y - 8, x0 + 4, y - 3); s.zwart(x0, y - 7, x0 + 3, y - 4); tx = x0 + 8
        else:
            halo(x0, y, tijd, bold11); tx = x0 + tw
        halo(tx, y, titel, med11)
    s.bewaar(pad)


def maak_c(pad):
    """Agenda boven, lijngrafiek in een strook onderaan; laagste prijs op de onderrand van het scherm."""
    s = Scherm(); n = len(PRIJS); mn, mx = min(PRIJS), max(PRIJS); gem = sum(PRIJS) / n
    iMn, iMx = PRIJS.index(mn), PRIJS.index(mx)
    statbalk(s)
    cx0, cx1, cy0, cy1 = 4, W - 6, 97, 126          # laagste prijs op y=126, onderste pixelrij=127
    xs = lambda i: cx0 + round(i * (cx1 - cx0) / n)
    ys = lambda v: cy1 - round((v - mn) / (mx - mn) * (cy1 - cy0))
    # Agenda
    x0, xr = 4, W - 4
    tw = int(bold11.getlength("00:00")) + 6
    w = s.tekst(x0, 27, "zondag 20 dec", bold11); s.stip_h(w + 4, xr - 52, 24)
    y = 28; getoond = 0; totaal = sum(1 for a in AFSPRAKEN if a[2])
    for dag, tijd, titel in AFSPRAKEN:
        if titel is None:
            if y + 29 > 94: break
            y += 14; kw = s.tekst(x0, y, tijd, semi9); s.stip_h(kw + 4, xr, y - 3); y += 1; continue
        if y + 14 > 94: break
        y += 14
        if tijd is None: s.zwart(x0, y - 7, x0 + 3, y - 4); tx = x0 + 8
        else: s.tekst(x0, y, tijd, bold11); tx = x0 + tw
        s.tekst(tx, y, titel, med11); getoond += 1
    if totaal > getoond:
        t = "+%d meer" % (totaal - getoond); s.tekst(xr - int(semi9.getlength(t)), 40 if False else 27, t, semi9)
    # Lijnstrook
    s.stip_h(0, W, 95, 4)
    s.stip_h(cx0, cx1, ys(gem), 4)
    for i, v in enumerate(PRIJS):
        s.lijn((xs(i), ys(v)), (xs(i + 1), ys(v)), 2)
        if i: s.lijn((xs(i), ys(PRIJS[i - 1])), (xs(i), ys(v)), 2)
    for i in range(0, n, 4):                                  # uurlabel: boven bij onder-gemiddeld, onder bij boven-gemiddeld
        s.stip_v(xs(i), cy0 - 1, cy1 + 2, 3)
        by = 106 if PRIJS[i] < gem else 127
        t = "%02d" % ((START + i) % 24)
        s.d.text((xs(i) + 3, by), t, font=semi9, fill=1, anchor="ls", stroke_width=1, stroke_fill=1)
        s.tekst(xs(i) + 3, by, t, semi9)
    for xx, yy in [(xs(0) + 3, ys(PRIJS[0])), (xs(iMn) + 2, ys(mn)), (xs(iMx) + 2, ys(mx))]:
        s.d.ellipse([xx - 3, yy - 3, xx + 3, yy + 3], fill=1, outline=0)
        s.d.ellipse([xx - 1, yy - 1, xx + 1, yy + 1], fill=0)
    s.bewaar(pad)

if __name__ == "__main__":
    u = sys.argv[1]; os.makedirs(u, exist_ok=True)
    maak_huidig(u + "/huidig.png"); maak_a(u + "/a_dynamisch.png"); maak_b(u + "/b_agenda_groot.png"); maak_c(u + "/c_strook_onder.png")
