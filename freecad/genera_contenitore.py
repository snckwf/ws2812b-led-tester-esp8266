# -*- coding: utf-8 -*-
# Tester WS2812B - contenitore da banco in due pezzi (rev. 1, 21/12/2026)
#   fondo     : vasca con frontale (voltmetro/amperometro + morsettiera a molla), retro (jack 12V, USB NodeMCU,
#               LM2596 rovesciato con foro trimmer "5V ADJ"), torrette angolari, colonnine NodeMCU e millefori,
#               ponticelli per fascette.            Stampa: sul fondo, senza supporti.
#   coperchio : pannello superiore con 3 pulsanti 12x12 (MODO / SU / GIU'), potenziometro WH148 con dentino
#               antirotazione, scritte incise, colonnine della millefori pulsanti, labbro di centraggio.
#               Stampa: faccia superiore sul piatto (scritte incise sul piatto), senza supporti.
#
# Uso: in FreeCAD  Macro -> Esegui...  oppure exec(open(r"A:\FreeCAD\tester_ws2812b\genera_contenitore.py").read())
#   - il foglio "Parametri" del documento tester_ws2812b_contenitore.FCStd e' la FONTE delle quote:
#     cambia una cella (colonna B, con alias) e riesegui lo script: i pezzi vengono rigenerati;
#   - se il foglio manca viene creato con i valori DEFAULT qui sotto (gli alias nuovi vengono aggiunti in fondo);
#   - ESPORTA=True: salva il .FCStd, esporta STL (orientati per la stampa) e STEP in A:\Claude\Progetti\tester_ws2812b.
#
# Assi del modello montato: X da sinistra a destra guardando il FRONTALE, Y dal frontale (y=0) verso il retro,
# Z dal piano del tavolo (z=0) verso l'alto. Origine: spigolo anteriore sinistro inferiore.
import os
import math
import FreeCAD as App
import Part
from FreeCAD import Vector as V

NOME = "tester_ws2812b_contenitore"
CARTELLA = r"A:\FreeCAD\tester_ws2812b"
FILE = os.path.join(CARTELLA, NOME + ".FCStd")
EXPORT = r"A:\Claude\Progetti\tester_ws2812b"
FONT_DIR = "C:/Windows/Fonts/"
FONT_FILE = "arialbd.ttf"
ESPORTA = True
REV_MODELLO = 1

# (alias, valore, descrizione)  - quote in mm
DEFAULT = [
    ("rev_modello", REV_MODELLO, "revisione del modello (non modificare)"),
    # --- scatola
    ("larghezza", 150, "larghezza esterna (X)"),
    ("profondita", 100, "profondita' esterna (Y)"),
    ("altezza", 55, "altezza esterna totale fondo + coperchio (Z)"),
    ("parete", 2.5, "spessore pareti laterali"),
    ("fondo_sp", 2.5, "spessore fondo"),
    ("coperchio_sp", 2.5, "spessore pannello superiore"),
    ("r_spigoli", 5, "raggio spigoli verticali esterni"),
    ("smusso", 1, "smusso 45 gradi sui bordi appoggiati al piatto"),
    ("gioco", 0.3, "gioco labbro coperchio / pareti"),
    ("labbro_sp", 1.6, "spessore labbro di centraggio del coperchio"),
    ("labbro_h", 3, "altezza labbro di centraggio"),
    ("labbro_rientro", 14, "il labbro si ferma a questa distanza dagli angoli (torrette)"),
    # --- chiusura a viti
    ("torre_c", 6, "distanza centro torrette angolari dai bordi esterni"),
    ("torre_d", 8, "diametro torrette angolari"),
    ("vite_foro", 2.6, "foro vite M3 autofilettante nelle torrette"),
    ("vite_prof", 12, "profondita' foro vite nelle torrette"),
    ("vite_pass", 3.4, "foro passante M3 nel coperchio"),
    ("svasatura_d", 6.6, "svasatura testa vite M3 svasata"),
    # --- frontale: voltmetro / amperometro
    ("volt_x", 40, "X centro foro voltmetro"),
    ("volt_z", 28, "Z centro foro voltmetro"),
    ("volt_w", 47.4, "larghezza foro voltmetro (47 + 0,4)"),
    ("volt_h", 27.4, "altezza foro voltmetro (27 + 0,4)"),
    ("volt_prof", 18, "ingombro dietro il pannello"),
    # --- frontale: morsettiera a molla 3 poli
    ("mors_x", 104, "X centro morsettiera"),
    ("mors_z", 28, "Z centro morsettiera"),
    ("mors_w", 49.5, "larghezza foro corpo morsettiera"),
    ("mors_h", 16.5, "altezza foro corpo morsettiera"),
    ("mors_interasse", 58, "interasse fori di fissaggio"),
    ("mors_foro", 3.2, "foro viti fissaggio morsettiera"),
    ("mors_piastra_w", 72, "piastra morsettiera (solo ingombro)"),
    ("mors_piastra_h", 24, "piastra morsettiera (solo ingombro)"),
    ("mors_passo_leve", 16, "passo tra le leve (posizione scritte)"),
    ("testo_rilievo", 0.6, "rilievo scritte su frontale e retro"),
    ("testo_h_fronte", 4.5, "altezza scritte +5V / DIN / GND"),
    # --- retro
    ("jack_x", 22, "X centro jack DC"),
    ("jack_z", 30, "Z centro jack DC"),
    ("jack_d", 8.2, "foro jack DC (8 + 0,2)"),
    ("usb_w", 12, "larghezza foro USB NodeMCU"),
    ("usb_h", 8, "altezza foro USB NodeMCU"),
    ("usb_sopra_pcb", 1.5, "centro connettore micro USB sopra la faccia del PCB"),
    # --- LM2596 montato rovesciato sul retro
    ("lm_l", 43, "lunghezza scheda LM2596"),
    ("lm_w", 21, "larghezza scheda LM2596"),
    ("lm_x_out", 95, "X del bordo lato OUT (guardando il retro da fuori OUT e' a destra)"),
    ("lm_z0", 14, "Z del bordo lato piazzole OUT+/IN+"),
    ("lm_trim_u", 17.5, "vite trimmer: distanza dal bordo lato OUT"),
    ("lm_trim_v", 7, "vite trimmer: distanza dal bordo OUT+/IN+"),
    ("lm_foro_out_u", 8, "foro fissaggio lato OUT: distanza dal bordo OUT"),
    ("lm_foro_out_v", 19, "foro fissaggio lato OUT: distanza dal bordo OUT+/IN+"),
    ("lm_foro_in_u", 35, "foro fissaggio lato IN: distanza dal bordo OUT"),
    ("lm_foro_in_v", 3, "foro fissaggio lato IN: distanza dal bordo OUT+/IN+"),
    ("lm_colonna_h", 13, "altezza colonnine LM2596 (parete -> lato componenti)"),
    ("lm_colonna_d", 6, "diametro colonnine LM2596 (a goccia, senza supporti)"),
    ("lm_trim_h", 10, "altezza vite trimmer sopra il PCB"),
    ("trim_foro", 5, "foro trimmer nel retro"),
    ("trim_svasatura", 10, "svasatura esterna foro trimmer"),
    ("tubo_di", 4, "diametro interno tubetto guida cacciavite"),
    ("tubo_de", 7, "diametro esterno tubetto guida"),
    ("tubo_aria", 1, "distanza fine tubetto / vite trimmer"),
    ("testo_h_retro", 4, "altezza scritte retro"),
    # --- NodeMCU
    ("mcu_x", 60, "X centro NodeMCU"),
    ("mcu_l", 57.6, "lunghezza NodeMCU (Y)"),
    ("mcu_w", 25.6, "larghezza NodeMCU (X)"),
    ("mcu_fori_l", 52.3, "interasse fori NodeMCU lungo Y"),
    ("mcu_fori_w", 20.3, "interasse fori NodeMCU lungo X"),
    ("mcu_dist_retro", 1, "distanza bordo PCB (lato USB) / parete interna"),
    ("mcu_colonna_h", 5, "altezza colonnine NodeMCU"),
    ("mcu_colonna_d", 5.5, "diametro colonnine NodeMCU"),
    ("mcu_vite_foro", 2.2, "foro vite M2,5 autofilettante"),
    # --- millefori principale
    ("mf_x0", 75, "X bordo sinistro millefori"),
    ("mf_y0", 25, "Y bordo anteriore millefori"),
    ("mf_l", 70, "millefori lungo X"),
    ("mf_w", 50, "millefori lungo Y"),
    ("mf_foro_bordo", 3, "fori millefori dal bordo"),
    ("mf_colonna_h", 6, "altezza colonnine millefori"),
    ("mf_colonna_d", 5.5, "diametro colonnine millefori"),
    ("mf_vite_foro", 1.8, "foro vite M2 autofilettante"),
    # --- coperchio: potenziometro e pulsanti
    ("pot_x", 30, "X potenziometro"),
    ("pot_y", 55, "Y potenziometro"),
    ("pot_foro", 7.4, "foro filetto M7 del WH148 (7 + 0,4)"),
    ("pot_dente_r", 7.8, "distanza dentino antirotazione dal centro"),
    ("pot_dente_t", 2.4, "larghezza asola dentino (tangenziale)"),
    ("pot_dente_rad", 1.8, "lunghezza asola dentino (radiale)"),
    ("puls_x1", 75, "X pulsante MODO"),
    ("puls_passo", 25, "passo pulsanti"),
    ("puls_y", 55, "Y pulsanti"),
    ("puls_foro", 12.6, "foro quadro tappo A14 (12 + 0,6)"),
    ("puls_mf_x0", 60, "X bordo sinistro millefori pulsanti"),
    ("puls_mf_l", 80, "millefori pulsanti lungo X"),
    ("puls_mf_w", 24, "millefori pulsanti lungo Y"),
    ("puls_colonna_h", 8, "colonnine millefori pulsanti (sotto il coperchio) - DA VERIFICARE col tappo"),
    ("puls_colonna_d", 6, "diametro colonnine millefori pulsanti"),
    ("puls_vite_foro", 1.8, "foro vite M2 autofilettante"),
    ("testo_inciso", 0.6, "profondita' scritte incise sul coperchio"),
    ("testo_h_cop", 4.5, "altezza scritte coperchio"),
    # --- ponticelli fascette
    ("fasc_w", 4.5, "larghezza passaggio fascetta"),
    ("fasc_h", 2, "altezza passaggio fascetta"),
]


# ------------------------------------------------------------------ documento e parametri
def apri_documento():
    ff = os.path.normcase(os.path.abspath(FILE))
    for n, dd in App.listDocuments().items():
        if n == NOME or (dd.FileName and os.path.normcase(os.path.abspath(dd.FileName)) == ff):
            return dd
    if os.path.exists(FILE):
        return App.openDocument(FILE)
    return App.newDocument(NOME)


def foglio(doc):
    sh = doc.getObject("Parametri")
    if sh is None:
        sh = doc.addObject("Spreadsheet::Sheet", "Parametri")
        sh.set("A1", "alias")
        sh.set("B1", "valore")
        sh.set("C1", "descrizione")
    presenti = {}
    ultima = 1
    for r in range(2, 400):
        a = sh.getAlias("B%d" % r)
        if a:
            presenti[a] = r
            ultima = r
    for (a, v, d) in DEFAULT:
        if a not in presenti:
            ultima += 1
            sh.set("A%d" % ultima, a)
            sh.set("B%d" % ultima, str(v))
            sh.set("C%d" % ultima, d)
            sh.setAlias("B%d" % ultima, a)
            presenti[a] = ultima
    doc.recompute()
    return sh


def leggi_quote(doc):
    sh = foglio(doc)
    q = {}
    for (a, v, d) in DEFAULT:
        try:
            q[a] = float(sh.get(a))
        except Exception:
            q[a] = float(v)
    return q


# ------------------------------------------------------------------ primitive
def rrect_z(x0, y0, x1, y1, r, z0, h):
    """Prisma a base rettangolare con spigoli verticali raccordati."""
    b = Part.makeBox(x1 - x0, y1 - y0, h, V(x0, y0, z0))
    r = min(r, (x1 - x0) / 2 - 0.01, (y1 - y0) / 2 - 0.01)
    if r > 0.05:
        ed = [e for e in b.Edges if abs(e.Vertexes[0].Point.z - e.Vertexes[1].Point.z) > 1e-6]
        b = b.makeFillet(r, ed)
    return b


def foro_y(cx, cz, w, h, r, y0, y1):
    """Foro rettangolare passante lungo Y (pareti frontale/retro) con angoli raccordati."""
    b = Part.makeBox(w, y1 - y0, h, V(cx - w / 2.0, y0, cz - h / 2.0))
    r = min(r, w / 2 - 0.01, h / 2 - 0.01)
    if r > 0.05:
        ed = [e for e in b.Edges if abs(e.Vertexes[0].Point.y - e.Vertexes[1].Point.y) > 1e-6]
        b = b.makeFillet(r, ed)
    return b


def cil_y(cx, cz, d, y0, y1):
    return Part.makeCylinder(d / 2.0, y1 - y0, V(cx, y0, cz), V(0, 1, 0))


def cil_z(cx, cy, d, z0, z1):
    return Part.makeCylinder(d / 2.0, z1 - z0, V(cx, cy, z0), V(0, 0, 1))


def goccia_y(cx, cz, d, y0, y1):
    """Cilindro orizzontale lungo Y a goccia (punta in basso a 45 gradi): si stampa senza supporti."""
    r = d / 2.0
    s = r / math.sqrt(2)
    c = cil_y(cx, cz, d, y0, y1)
    pts = [V(cx + s, y0, cz - s), V(cx, y0, cz - r * math.sqrt(2)), V(cx - s, y0, cz - s), V(cx, y0, cz),
           V(cx + s, y0, cz - s)]
    p = Part.Face(Part.makePolygon(pts)).extrude(V(0, y1 - y0, 0))
    return c.fuse(p).removeSplitter()


def testo(txt, h, centro, ex, ey, t0, t1):
    """Solido di una scritta nel piano (ex, ey) centrata in 'centro', da t0 a t1 lungo la normale ex x ey."""
    ex = V(ex).normalize()
    ey = V(ey).normalize()
    n = ex.cross(ey).normalize()
    righe = Part.makeWireString(txt, FONT_DIR, FONT_FILE, h, 0)
    facce = []
    for car in righe:
        if not car:
            continue
        try:
            f = Part.makeFace(car, "Part::FaceMakerBullseye")
            facce.extend(f.Faces)
        except Exception:
            pass
    comp = Part.Compound(facce)
    bb = comp.BoundBox
    comp.translate(V(-(bb.XMin + bb.XMax) / 2.0, -(bb.YMin + bb.YMax) / 2.0, 0))
    m = App.Matrix(ex.x, ey.x, n.x, 0, ex.y, ey.y, n.y, 0, ex.z, ey.z, n.z, 0, 0, 0, 0, 1)
    comp = comp.transformGeometry(m)
    comp.translate(V(centro) + n * t0)
    solidi = [f.extrude(n * (t1 - t0)) for f in comp.Faces]
    return Part.makeCompound(solidi)


def unisci(base, lista):
    for s in lista:
        base = base.fuse(s)
    return base.removeSplitter()


def togli(base, lista):
    if not lista:
        return base
    return base.cut(Part.makeCompound(lista))


# ------------------------------------------------------------------ posizioni derivate
def derivate(q):
    d = {}
    d["L"], d["P"], d["H"] = q["larghezza"], q["profondita"], q["altezza"]
    d["Hf"] = d["H"] - q["coperchio_sp"]               # altezza del fondo (piano del giunto)
    d["pi"] = q["parete"]
    d["yr_int"] = d["P"] - q["parete"]                  # faccia interna del retro
    c = q["torre_c"]
    d["torri"] = [(c, c), (d["L"] - c, c), (c, d["P"] - c), (d["L"] - c, d["P"] - c)]
    # LM2596: u lungo X dal bordo OUT, v lungo Z dal bordo OUT+/IN+
    d["lm"] = lambda u, v: (q["lm_x_out"] + u, q["lm_z0"] + v)
    d["trim"] = d["lm"](q["lm_trim_u"], q["lm_trim_v"])
    d["lm_fori"] = [d["lm"](q["lm_foro_out_u"], q["lm_foro_out_v"]), d["lm"](q["lm_foro_in_u"], q["lm_foro_in_v"])]
    # NodeMCU: lato USB verso il retro
    y_fine = d["yr_int"] - q["mcu_dist_retro"]
    d["mcu_y1"] = y_fine
    d["mcu_y0"] = y_fine - q["mcu_l"]
    ymc = (d["mcu_y0"] + d["mcu_y1"]) / 2.0
    d["mcu_fori"] = [(q["mcu_x"] + sx * q["mcu_fori_w"] / 2.0, ymc + sy * q["mcu_fori_l"] / 2.0)
                     for sx in (-1, 1) for sy in (-1, 1)]
    d["mcu_pcb_z"] = q["fondo_sp"] + q["mcu_colonna_h"]
    d["usb_z"] = d["mcu_pcb_z"] + 1.6 + q["usb_sopra_pcb"]
    # millefori
    b = q["mf_foro_bordo"]
    x0, y0, x1, y1 = q["mf_x0"], q["mf_y0"], q["mf_x0"] + q["mf_l"], q["mf_y0"] + q["mf_w"]
    d["mf_fori"] = [(x0 + b, y0 + b), (x1 - b, y0 + b), (x0 + b, y1 - b), (x1 - b, y1 - b)]
    # millefori pulsanti (sotto il coperchio)
    px0 = q["puls_mf_x0"]
    px1 = px0 + q["puls_mf_l"]
    py0 = q["puls_y"] - q["puls_mf_w"] / 2.0
    py1 = q["puls_y"] + q["puls_mf_w"] / 2.0
    d["puls_mf"] = (px0, py0, px1, py1)
    d["puls_mf_fori"] = [(px0 + b, py0 + b), (px1 - b, py0 + b), (px0 + b, py1 - b), (px1 - b, py1 - b)]
    d["puls"] = [(q["puls_x1"] + i * q["puls_passo"], q["puls_y"]) for i in range(3)]
    d["fascette"] = [(30, 35), (30, 80), (62, 28)]
    return d


# ------------------------------------------------------------------ fondo
def fondo(q, d):
    L, P, Hf, pi = d["L"], d["P"], d["Hf"], d["pi"]
    s = rrect_z(0, 0, L, P, q["r_spigoli"], 0, Hf)
    if q["smusso"] > 0:
        s = s.makeChamfer(q["smusso"], [e for e in s.Edges if e.BoundBox.ZMax < 1e-6])
    cav = rrect_z(pi, pi, L - pi, P - pi, max(q["r_spigoli"] - pi, 0.5), q["fondo_sp"], Hf + 1)
    s = s.cut(cav)

    agg = []
    # torrette angolari
    for (x, y) in d["torri"]:
        agg.append(cil_z(x, y, q["torre_d"], q["fondo_sp"] - 0.1, Hf))
    # colonnine NodeMCU e millefori
    for (x, y) in d["mcu_fori"]:
        agg.append(cil_z(x, y, q["mcu_colonna_d"], q["fondo_sp"] - 0.1, q["fondo_sp"] + q["mcu_colonna_h"]))
    for (x, y) in d["mf_fori"]:
        agg.append(cil_z(x, y, q["mf_colonna_d"], q["fondo_sp"] - 0.1, q["fondo_sp"] + q["mf_colonna_h"]))
    # colonnine LM2596 (orizzontali dal retro, a goccia)
    yr = d["yr_int"]
    for (x, z) in d["lm_fori"]:
        agg.append(goccia_y(x, z, q["lm_colonna_d"], yr - q["lm_colonna_h"], yr + 0.1))
    # tubetto guida cacciavite del trimmer
    tubo_l = max(q["lm_colonna_h"] - q["lm_trim_h"] - q["tubo_aria"], 0.5)
    xt, zt = d["trim"]
    agg.append(goccia_y(xt, zt, q["tubo_de"], yr - tubo_l, yr + 0.1))
    # ponticelli per fascette
    for (x, y) in d["fascette"]:
        agg.append(Part.makeBox(6, q["fasc_w"] + 3, q["fasc_h"] + 2,
                                V(x - 3, y - (q["fasc_w"] + 3) / 2.0, q["fondo_sp"] - 0.1)))
    # scritte in rilievo: frontale (lette da davanti) e retro (lette da dietro)
    rl = q["testo_rilievo"]
    hf = q["testo_h_fronte"]
    zt_f = q["mors_z"] + q["mors_piastra_h"] / 2.0 + 2 + hf / 2.0
    for i, t in enumerate(["+5V", "DIN", "GND"]):
        x = q["mors_x"] + (i - 1) * q["mors_passo_leve"]
        agg.append(testo(t, hf, V(x, 0, zt_f), V(1, 0, 0), V(0, 0, 1), -0.05, rl))
    hr = q["testo_h_retro"]
    ext = V(-1, 0, 0)
    eup = V(0, 0, 1)
    agg.append(testo("5V ADJ", hr, V(xt, P, zt - q["trim_svasatura"] / 2.0 - 2 - hr / 2.0), ext, eup, -0.05, rl))
    agg.append(testo("12V", hr, V(q["jack_x"], P, q["jack_z"] + q["jack_d"] / 2.0 + 2 + hr / 2.0), ext, eup, -0.05, rl))
    agg.append(testo("USB", hr, V(q["mcu_x"], P, d["usb_z"] + q["usb_h"] / 2.0 + 2 + hr / 2.0), ext, eup, -0.05, rl))
    s = unisci(s, agg)

    fori = []
    # fori viti torrette
    for (x, y) in d["torri"]:
        fori.append(cil_z(x, y, q["vite_foro"], Hf - q["vite_prof"], Hf + 1))
    for (x, y) in d["mcu_fori"]:
        fori.append(cil_z(x, y, q["mcu_vite_foro"], q["fondo_sp"] + 0.6, q["fondo_sp"] + q["mcu_colonna_h"] + 1))
    for (x, y) in d["mf_fori"]:
        fori.append(cil_z(x, y, q["mf_vite_foro"], q["fondo_sp"] + 0.6, q["fondo_sp"] + q["mf_colonna_h"] + 1))
    for (x, z) in d["lm_fori"]:
        fori.append(cil_y(x, z, q["vite_foro"], yr - q["lm_colonna_h"] - 1, yr - 0.6))
    # frontale
    fori.append(foro_y(q["volt_x"], q["volt_z"], q["volt_w"], q["volt_h"], 0.6, -1, pi + 1))
    fori.append(foro_y(q["mors_x"], q["mors_z"], q["mors_w"], q["mors_h"], 0.6, -1, pi + 1))
    for sx in (-1, 1):
        fori.append(cil_y(q["mors_x"] + sx * q["mors_interasse"] / 2.0, q["mors_z"], q["mors_foro"], -1, pi + 1))
    # retro
    fori.append(cil_y(q["jack_x"], q["jack_z"], q["jack_d"], yr - 1, P + 1))
    fori.append(foro_y(q["mcu_x"], d["usb_z"], q["usb_w"], q["usb_h"], 2, yr - 1, P + 1))
    # foro trimmer: svasatura conica dall'esterno + tubetto guida
    sv = q["trim_svasatura"]
    tf = q["trim_foro"]
    h_cono = (sv - tf) / 2.0
    fori.append(Part.makeCone(sv / 2.0 + 0.05, tf / 2.0, h_cono + 0.05, V(xt, P + 0.05, zt), V(0, -1, 0)))
    fori.append(cil_y(xt, zt, tf, yr - 0.5, P + 1))
    fori.append(cil_y(xt, zt, q["tubo_di"], yr - tubo_l - 1, yr + 0.1))
    # passaggi fascette
    for (x, y) in d["fascette"]:
        fori.append(Part.makeBox(8, q["fasc_w"], q["fasc_h"], V(x - 4, y - q["fasc_w"] / 2.0, q["fondo_sp"])))
    s = togli(s, fori)
    return s.removeSplitter()


# ------------------------------------------------------------------ coperchio
def coperchio(q, d):
    L, P, H, Hf, pi = d["L"], d["P"], d["H"], d["Hf"], d["pi"]
    s = rrect_z(0, 0, L, P, q["r_spigoli"], Hf, q["coperchio_sp"])
    if q["smusso"] > 0:
        s = s.makeChamfer(q["smusso"], [e for e in s.Edges if e.BoundBox.ZMin > H - 1e-6])
    agg = []
    g, sp, lh, ri = q["gioco"], q["labbro_sp"], q["labbro_h"], q["labbro_rientro"]
    a = pi + g
    agg.append(Part.makeBox(L - 2 * ri, sp, lh + 0.1, V(ri, a, Hf - lh)))
    agg.append(Part.makeBox(L - 2 * ri, sp, lh + 0.1, V(ri, P - a - sp, Hf - lh)))
    agg.append(Part.makeBox(sp, P - 2 * ri, lh + 0.1, V(a, ri, Hf - lh)))
    agg.append(Part.makeBox(sp, P - 2 * ri, lh + 0.1, V(L - a - sp, ri, Hf - lh)))
    for (x, y) in d["puls_mf_fori"]:
        agg.append(cil_z(x, y, q["puls_colonna_d"], Hf - q["puls_colonna_h"], Hf + 0.1))
    s = unisci(s, agg)

    fori = []
    for (x, y) in d["torri"]:
        fori.append(cil_z(x, y, q["vite_pass"], Hf - 1, H + 1))
        hc = (q["svasatura_d"] - q["vite_pass"]) / 2.0
        fori.append(Part.makeCone(q["svasatura_d"] / 2.0 + 0.05, q["vite_pass"] / 2.0, hc + 0.05,
                                  V(x, y, H + 0.05), V(0, 0, -1)))
    for (x, y) in d["puls_mf_fori"]:
        fori.append(cil_z(x, y, q["puls_vite_foro"], Hf - q["puls_colonna_h"] - 1, Hf - 0.6))
    # potenziometro + dentino antirotazione (verso il retro)
    fori.append(cil_z(q["pot_x"], q["pot_y"], q["pot_foro"], Hf - 1, H + 1))
    fori.append(Part.makeBox(q["pot_dente_t"], q["pot_dente_rad"], q["coperchio_sp"] + 2,
                             V(q["pot_x"] - q["pot_dente_t"] / 2.0,
                               q["pot_y"] + q["pot_dente_r"] - q["pot_dente_rad"] / 2.0, Hf - 1)))
    # pulsanti
    pf = q["puls_foro"]
    for (x, y) in d["puls"]:
        fori.append(rrect_z(x - pf / 2.0, y - pf / 2.0, x + pf / 2.0, y + pf / 2.0, 0.5, Hf - 1, q["coperchio_sp"] + 2))
    # scritte incise (lette da davanti)
    hc = q["testo_h_cop"]
    ti = q["testo_inciso"]
    for (x, y), t in zip(d["puls"], ["MODO", "SU", "GIÙ"]):
        fori.append(testo(t, hc, V(x, y - pf / 2.0 - 3 - hc / 2.0, H), V(1, 0, 0), V(0, 1, 0), -ti, 0.1))
    fori.append(testo("LUCE", hc, V(q["pot_x"], q["pot_y"] - 15 - hc / 2.0, H), V(1, 0, 0), V(0, 1, 0), -ti, 0.1))
    fori.append(testo("TESTER WS2812B", 6, V(L / 2.0, P - 16, H), V(1, 0, 0), V(0, 1, 0), -ti, 0.1))
    s = togli(s, fori)
    return s.removeSplitter()


# ------------------------------------------------------------------ ingombri componenti (solo controllo e render)
def ingombri(q, d):
    pi, P, yr = d["pi"], d["P"], d["yr_int"]
    ing = {}
    ing["Voltmetro"] = (Part.makeBox(q["volt_w"] - 0.6, q["volt_prof"], q["volt_h"] - 0.6,
                                     V(q["volt_x"] - (q["volt_w"] - 0.6) / 2, pi, q["volt_z"] - (q["volt_h"] - 0.6) / 2))
                        .fuse(Part.makeBox(q["volt_w"] + 2, 2, q["volt_h"] + 2,
                                           V(q["volt_x"] - (q["volt_w"] + 2) / 2, -2, q["volt_z"] - (q["volt_h"] + 2) / 2))),
                        (0.15, 0.15, 0.15))
    mw, mh = q["mors_piastra_w"], q["mors_piastra_h"]
    ing["Morsettiera"] = (Part.makeBox(48, 18, 15, V(q["mors_x"] - 24, pi, q["mors_z"] - 7.5))
                          .fuse(Part.makeBox(mw, 2, mh, V(q["mors_x"] - mw / 2, -2, q["mors_z"] - mh / 2)))
                          .fuse(Part.makeBox(40, 9, 10, V(q["mors_x"] - 20, -11, q["mors_z"] - 5))),
                          (0.1, 0.1, 0.1))
    ing["NodeMCU"] = (Part.makeBox(q["mcu_w"], q["mcu_l"], 1.6, V(q["mcu_x"] - q["mcu_w"] / 2, d["mcu_y0"], d["mcu_pcb_z"]))
                      .fuse(Part.makeBox(8, 6, 3, V(q["mcu_x"] - 4, d["mcu_y1"] - 5, d["mcu_pcb_z"] + 1.6))),
                      (0.1, 0.25, 0.6))
    lx0, lz0 = q["lm_x_out"], q["lm_z0"]
    ych = yr - q["lm_colonna_h"]
    lm = Part.makeBox(q["lm_l"], 1.6, q["lm_w"], V(lx0, ych - 1.6, lz0))
    # componenti indicativi (lato verso la parete): induttore, elettrolitici uscita/ingresso
    lm = lm.fuse(Part.makeBox(11, 7, 12, V(lx0 + 25, ych, lz0 + 7)))
    lm = lm.fuse(cil_y(lx0 + 6, lz0 + 9, 8, ych, ych + 11.5))
    lm = lm.fuse(cil_y(lx0 + 39.5, lz0 + 12, 6.3, ych, ych + 11))
    ing["LM2596"] = (lm, (0.1, 0.3, 0.75))
    xt, zt = d["trim"]
    ing["Trimmer"] = (Part.makeBox(9.5, q["lm_trim_h"] - 0.5, 4.8, V(xt - 2.4, ych, zt - 2.4))
                      .fuse(cil_y(xt, zt, 2.2, ych, ych + q["lm_trim_h"])), (0.9, 0.7, 0.1))
    ing["Millefori"] = (Part.makeBox(q["mf_l"], q["mf_w"], 1.6,
                                     V(q["mf_x0"], q["mf_y0"], q["fondo_sp"] + q["mf_colonna_h"])), (0.75, 0.6, 0.3))
    px0, py0, px1, py1 = d["puls_mf"]
    zb = d["Hf"] - q["puls_colonna_h"] - 1.6
    pm = Part.makeBox(px1 - px0, py1 - py0, 1.6, V(px0, py0, zb))
    for (x, y) in d["puls"]:
        pm = pm.fuse(Part.makeBox(12, 12, 3.5, V(x - 6, y - 6, zb + 1.6)))
        pm = pm.fuse(Part.makeBox(11.6, 11.6, d["H"] + 1.5 - (zb + 5.1), V(x - 5.8, y - 5.8, zb + 5.1)))
    ing["Pulsanti"] = (pm, (0.85, 0.85, 0.85))
    ing["Potenziometro"] = (cil_z(q["pot_x"], q["pot_y"], 16, d["Hf"] - 10, d["Hf"])
                            .fuse(cil_z(q["pot_x"], q["pot_y"], 6, d["Hf"], d["H"] + 15)), (0.5, 0.5, 0.5))
    ing["Jack_DC"] = (cil_y(q["jack_x"], q["jack_z"], 11, yr - 15, yr), (0.2, 0.2, 0.2))
    return ing


# ------------------------------------------------------------------ uscita
def metti(doc, nome, shp, col, gruppo, trasp=0):
    o = doc.addObject("Part::Feature", nome)
    o.Shape = shp
    gruppo.addObject(o)
    if App.GuiUp:
        o.ViewObject.ShapeColor = col
        o.ViewObject.Transparency = trasp
    return o


def orienta_stampa(shp, capovolgi):
    s = shp.copy()
    if capovolgi:
        s.rotate(V(0, 0, 0), V(1, 0, 0), 180)
    bb = s.BoundBox
    s.translate(V(-bb.XMin, -bb.YMin, -bb.ZMin))
    return s


def esporta(doc, pezzi):
    import MeshPart
    import Import
    for sub in ("stl", "step"):
        os.makedirs(os.path.join(EXPORT, sub), exist_ok=True)
    for nome, capov in (("Fondo", False), ("Coperchio", True)):
        s = orienta_stampa(pezzi[nome], capov)
        m = MeshPart.meshFromShape(Shape=s, LinearDeflection=0.03, AngularDeflection=0.15, Relative=False)
        f = os.path.join(EXPORT, "stl", "tester_ws2812b_%s.stl" % nome.lower())
        m.write(f)
        print("STL", f, "triangoli", m.CountFacets)
    gr = doc.getObject("Pezzi")
    Import.export([o for o in gr.Group], os.path.join(EXPORT, "step", "tester_ws2812b_contenitore.step"))
    print("STEP esportato")


def main():
    doc = apri_documento()
    q = leggi_quote(doc)
    for o in list(doc.Objects):
        if o.TypeId != "Spreadsheet::Sheet":
            try:
                doc.removeObject(o.Name)
            except Exception:
                pass
    d = derivate(q)
    gp = doc.addObject("App::DocumentObjectGroup", "Pezzi")
    gi = doc.addObject("App::DocumentObjectGroup", "Ingombri")
    pezzi = {"Fondo": fondo(q, d), "Coperchio": coperchio(q, d)}
    metti(doc, "Fondo", pezzi["Fondo"], (0.2, 0.2, 0.22), gp)
    metti(doc, "Coperchio", pezzi["Coperchio"], (0.9, 0.45, 0.1), gp)
    for nm, (shp, col) in ingombri(q, d).items():
        metti(doc, nm, shp, col, gi)
    doc.recompute()
    os.makedirs(CARTELLA, exist_ok=True)
    doc.saveAs(FILE)
    for nm, s in pezzi.items():
        print(nm, "valido:", s.isValid(), "solidi:", len(s.Solids), "volume cm3: %.1f" % (s.Volume / 1000.0))
    if ESPORTA:
        esporta(doc, pezzi)
    return doc


if __name__ == "__main__":
    main()
