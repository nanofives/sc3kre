#!/usr/bin/env python3
"""netnames.py - the piece names of the netpack packages in every game language (task netnames 2026-12-06).

A manifest names a piece {"*": "<English>", "ENGLISH": "<Spanish>"}. Until 2026-12-06 that was all: the folders
FRENCH, GERMAN, ITALIAN, DUTCH and SWEDISH took the English "*" text, and every variant whose manifest had no
"ENGLISH" key (the one-way avenue crossings and slopes, the diagonal boulevard, the highway interchanges ...) showed
English in a Spanish game too. netpack._names now asks tr() for the language the manifest does not give. A key the
manifest does give always wins, so a package can still say its own text.

Each row below is the English text (digits written N), then es fr de it nl sv. The road words are the game's own:
Res\\Text\\<folder>\\SC3StringsBuildings.IXF records 0x2bc4 (Avenue), 0x1d (Road), 0x3afb (Highway), 0x3b0f
(Highway Interchange). The qualifiers (one way, slope, crossing ...) are MACHINE TRANSLATION, like the other
de/fr/it/nl/sv tables (re/harness/lang/*.txt): native speakers should review them. All text is code page 1252.

  tr(text, code)   -> the translated text, or None when this module has no row for it
  py re/tools/netmod/netnames.py check      every row has all six languages and fits code page 1252
"""
import re
import sys

LANGS = ("es", "fr", "de", "it", "nl", "sv")

# game's own words (see above) + Boulevard: no stock word, the Italian Viale and the English loan elsewhere
V = {
    "es": dict(A="Avenida", B="Bulevar", H="Autopista", X="Nudo de autopista"),
    "fr": dict(A="Avenue", B="Boulevard", H="Autoroute", X="Echangeur autoroutier"),
    "de": dict(A="Zufahrtsstra\xdfe", B="Boulevard", H="Autobahn", X="Autobahnkreuz"),
    "it": dict(A="Corso", B="Viale", H="Autostrada", X="Interscambio autostradale"),
    "nl": dict(A="Laan", B="Boulevard", H="Snelweg", X="Knooppunt"),
    "sv": dict(A="Aveny", B="Boulevard", H="Motorv\xe4g", X="Motorv\xe4gskorsning"),
}

ROWS = [
    # --- avenues
    ("Avenue", "{A}", "{A}", "{A}", "{A}", "{A}", "{A}"),
    ("Avenue (one way)", "{A} (un sentido)", "{A} (sens unique)", "{A} (Einbahn)", "{A} (senso unico)",
     "{A} (eenrichting)", "{A} (enkelriktad)"),
    ("Avenue (two way)", "{A} (doble sentido)", "{A} (double sens)", "{A} (Gegenverkehr)", "{A} (doppio senso)",
     "{A} (tweerichting)", "{A} (dubbelriktad)"),
    ("Avenue (one way), slope", "{A} (un sentido), pendiente", "{A} (sens unique), pente", "{A} (Einbahn), Steigung",
     "{A} (senso unico), pendenza", "{A} (eenrichting), helling", "{A} (enkelriktad), lutning"),
    ("Avenue (one way), rail crossing", "{A} (un sentido), paso a nivel", "{A} (sens unique), passage \xe0 niveau",
     "{A} (Einbahn), Bahn\xfcbergang", "{A} (senso unico), passaggio a livello", "{A} (eenrichting), spoorwegovergang",
     "{A} (enkelriktad), j\xe4rnv\xe4gskorsning"),
    ("Avenue (one way), power line crossing", "{A} (un sentido), cruce de l\xednea el\xe9ctrica",
     "{A} (sens unique), croisement de ligne \xe9lectrique", "{A} (Einbahn), Kreuzung mit Stromleitung",
     "{A} (senso unico), incrocio con linea elettrica", "{A} (eenrichting), kruising met stroomlijn",
     "{A} (enkelriktad), korsning med kraftledning"),
    ("Avenue (one way), highway crossing", "{A} (un sentido), cruce de autopista", "{A} (sens unique), croisement d'autoroute",
     "{A} (Einbahn), Autobahnkreuzung", "{A} (senso unico), incrocio con autostrada", "{A} (eenrichting), kruising met snelweg",
     "{A} (enkelriktad), korsning med motorv\xe4g"),
    ("Avenue (one way), under a highway", "{A} (un sentido) bajo autopista", "{A} (sens unique) sous une autoroute",
     "{A} (Einbahn) unter einer Autobahn", "{A} (senso unico) sotto un'autostrada", "{A} (eenrichting) onder een snelweg",
     "{A} (enkelriktad) under en motorv\xe4g"),
    ("Avenue (one way), under a highway T", "{A} (un sentido) bajo autopista", "{A} (sens unique) sous une autoroute",
     "{A} (Einbahn) unter einer Autobahn", "{A} (senso unico) sotto un'autostrada", "{A} (eenrichting) onder een snelweg",
     "{A} (enkelriktad) under en motorv\xe4g"),
    ("Avenue corner (one way)", "Esquina de avenida (un sentido)", "Angle d'avenue (sens unique)",
     "Zufahrtsstraßenecke (Einbahn)", "Angolo di corso (senso unico)", "Hoek van laan (eenrichting)",
     "Aveny-hörn (enkelriktad)"),
    ("Avenue corner junction", "Esquina de avenida", "Angle d'avenue", "Allee-Ecke", "Angolo di corso", "Hoek van laan",
     "Aveny-h\xf6rn"),
    ("Avenue crossing", "Cruce de avenidas", "Croisement d'avenues", "Zufahrtsstra\xdfenkreuzung", "Incrocio di corsi",
     "Kruising van lanen", "Avenykorsning"),
    ("Avenue junction", "Cruce de avenida", "Carrefour d'avenue", "Zufahrtsstra\xdfen-Einm\xfcndung", "Incrocio di corso",
     "Laankruising", "Avenykorsning"),
    ("Avenue merge", "Avenida a calle", "Avenue vers rue", "Allee zur Stra\xdfe", "Corso verso strada", "Laan naar straat",
     "Aveny till gata"),
    ("Avenue ramp junction", "Cruce de avenida con rampa", "Carrefour d'avenue avec bretelle",
     "Zufahrtsstra\xdfe mit Rampe", "Incrocio di corso con rampa", "Laankruising met oprit", "Avenykorsning med ramp"),
    ("Avenue end", "Fin de avenida", "Fin d'avenue", "Ende der Zufahrtsstra\xdfe", "Fine del corso", "Einde van de laan",
     "Avenyns slut"),
    ("Avenue, crossing", "Avenida, cruce", "Avenue, croisement", "Zufahrtsstra\xdfe, Kreuzung", "Corso, incrocio",
     "Laan, kruising", "Aveny, korsning"),
    # --- boulevards
    ("Boulevard", "{B}", "{B}", "{B}", "{B}", "{B}", "{B}"),
    ("Boulevard (one way), slope", "{B} (un sentido), pendiente", "{B} (sens unique), pente", "{B} (Einbahn), Steigung",
     "{B} (senso unico), pendenza", "{B} (eenrichting), helling", "{B} (enkelriktad), lutning"),
    ("Boulevard, slope", "{B}, pendiente", "{B}, pente", "{B}, Steigung", "{B}, pendenza", "{B}, helling", "{B}, lutning"),
    ("Boulevard crossing", "Cruce de bulevar", "Croisement de boulevard", "Boulevardkreuzung", "Incrocio di viale",
     "Boulevardkruising", "Boulevardkorsning"),
    ("Boulevard junction", "Cruce de bulevar", "Carrefour de boulevard", "Boulevard-Einm\xfcndung", "Incrocio di viale",
     "Boulevardkruising", "Boulevardkorsning"),
    ("Boulevard to avenue junction", "Cruce de bulevar a avenida", "Carrefour de boulevard vers avenue",
     "Boulevard zur Zufahrtsstra\xdfe", "Incrocio da viale a corso", "Kruising van boulevard naar laan",
     "Korsning boulevard till aveny"),
    ("Boulevard, crossing", "Bulevar, cruce", "Boulevard, croisement", "Boulevard, Kreuzung", "Viale, incrocio",
     "Boulevard, kruising", "Boulevard, korsning"),
    # --- diagonal avenues
    ("Diagonal avenue", "{A} diagonal", "{A} diagonale", "Diagonale {A}", "{A} diagonale", "Diagonale {A}", "Diagonal {A}"),
    ("Diagonal avenue (two way)", "{A} diagonal (doble sentido)", "{A} diagonale (double sens)",
     "Diagonale {A} (Gegenverkehr)", "{A} diagonale (doppio senso)", "Diagonale {A} (tweerichting)",
     "Diagonal {A} (dubbelriktad)"),
    ("Diagonal avenue bend", "Curva de avenida diagonal", "Virage d'avenue diagonale", "Kurve der diagonalen Zufahrtsstra\xdfe",
     "Curva di corso diagonale", "Bocht van diagonale laan", "Kurva p\xe5 diagonal aveny"),
    ("Diagonal avenue boulevard bend", "Curva de avenida a bulevar", "Virage d'avenue vers boulevard",
     "Kurve von Zufahrtsstra\xdfe zu Boulevard", "Curva da corso a viale", "Bocht van laan naar boulevard",
     "Kurva fr\xe5n aveny till boulevard"),
    ("Diagonal avenue boulevard junction", "Cruce de avenida y bulevar", "Carrefour d'avenue et boulevard",
     "Kreuzung von Zufahrtsstra\xdfe und Boulevard", "Incrocio di corso e viale", "Kruising van laan en boulevard",
     "Korsning aveny och boulevard"),
    ("Diagonal avenue corner", "Esquina de avenidas", "Angle d'avenues", "Ecke diagonaler Zufahrtsstra\xdfen",
     "Angolo di corsi", "Hoek van lanen", "H\xf6rn mellan avenyer"),
    ("Diagonal avenue crossing", "Cruce de avenidas", "Croisement d'avenues", "Kreuzung diagonaler Zufahrtsstra\xdfen",
     "Incrocio di corsi", "Kruising van lanen", "Korsning mellan avenyer"),
    ("Diagonal avenue junction", "Cruce de avenida diagonal", "Carrefour d'avenue diagonale",
     "Einm\xfcndung der diagonalen Zufahrtsstra\xdfe", "Incrocio di corso diagonale", "Kruising van diagonale laan",
     "Korsning med diagonal aveny"),
    ("Diagonal avenue level crossing", "Paso a nivel de avenida diagonal", "Passage \xe0 niveau d'avenue diagonale",
     "Bahn\xfcbergang der diagonalen Zufahrtsstra\xdfe", "Passaggio a livello di corso diagonale",
     "Spoorwegovergang van diagonale laan", "J\xe4rnv\xe4gskorsning med diagonal aveny"),
    ("Diagonal avenue merge", "Fin de avenida diagonal", "Fin d'avenue diagonale", "Ende der diagonalen Zufahrtsstra\xdfe",
     "Fine del corso diagonale", "Einde van diagonale laan", "Diagonal avenys slut"),
    ("Diagonal avenue ramp joint", "Uni\xf3n de rampa en avenida diagonal", "Raccord de bretelle d'avenue diagonale",
     "Rampenanschluss der diagonalen Zufahrtsstra\xdfe", "Raccordo di rampa su corso diagonale",
     "Aansluiting van oprit op diagonale laan", "Rampanslutning till diagonal aveny"),
    ("Diagonal avenue underpass", "Paso inferior de avenida diagonal", "Passage inf\xe9rieur d'avenue diagonale",
     "Unterf\xfchrung der diagonalen Zufahrtsstra\xdfe", "Sottopasso di corso diagonale", "Onderdoorgang van diagonale laan",
     "Underf\xe4rt med diagonal aveny"),
    # --- diagonal boulevards
    ("Diagonal boulevard", "{B} diagonal", "{B} diagonal", "Diagonaler {B}", "{B} diagonale", "Diagonale {B}", "Diagonal {B}"),
    ("Diagonal boulevard avenue bend", "Curva de bulevar diagonal", "Virage de boulevard diagonal",
     "Kurve des diagonalen Boulevards", "Curva di viale diagonale", "Bocht van diagonale boulevard",
     "Kurva p\xe5 diagonal boulevard"),
    ("Diagonal boulevard bend", "Curva de bulevar diagonal", "Virage de boulevard diagonal", "Kurve des diagonalen Boulevards",
     "Curva di viale diagonale", "Bocht van diagonale boulevard", "Kurva p\xe5 diagonal boulevard"),
    ("Diagonal boulevard boulevard bend", "Curva de bulevar diagonal a bulevar", "Virage de boulevard diagonal vers boulevard",
     "Kurve von diagonalem zu geradem Boulevard", "Curva da viale diagonale a viale", "Bocht van diagonale naar rechte boulevard",
     "Kurva fr\xe5n diagonal till rak boulevard"),
    ("Diagonal boulevard boulevard junction", "Cruce de bulevar diagonal y bulevar", "Carrefour de boulevard diagonal et boulevard",
     "Kreuzung von diagonalem und geradem Boulevard", "Incrocio di viale diagonale e viale",
     "Kruising van diagonale en rechte boulevard", "Korsning diagonal och rak boulevard"),
    ("Diagonal boulevard junction", "Cruce de bulevar diagonal", "Carrefour de boulevard diagonal",
     "Einm\xfcndung des diagonalen Boulevards", "Incrocio di viale diagonale", "Kruising van diagonale boulevard",
     "Korsning med diagonal boulevard"),
    ("Diagonal boulevard level crossing", "Paso a nivel de bulevar diagonal", "Passage \xe0 niveau de boulevard diagonal",
     "Bahn\xfcbergang des diagonalen Boulevards", "Passaggio a livello di viale diagonale",
     "Spoorwegovergang van diagonale boulevard", "J\xe4rnv\xe4gskorsning med diagonal boulevard"),
    ("Diagonal boulevard underpass", "Paso inferior de bulevar diagonal", "Passage inf\xe9rieur de boulevard diagonal",
     "Unterf\xfchrung des diagonalen Boulevards", "Sottopasso di viale diagonale", "Onderdoorgang van diagonale boulevard",
     "Underf\xe4rt med diagonal boulevard"),
    # --- roundabouts and road ends
    ("Roundabout", "Rotonda", "Rond-point", "Kreisverkehr", "Rotonda", "Rotonde", "Rondell"),
    ("Roundabout (NxN)", "Rotonda grande", "Grand rond-point", "Gro\xdfer Kreisverkehr", "Rotonda grande", "Grote rotonde",
     "Stor rondell"),
    ("Roundabout (closed side)", "Rotonda (lado cerrado)", "Rond-point (c\xf4t\xe9 ferm\xe9)", "Kreisverkehr (geschlossene Seite)",
     "Rotonda (lato chiuso)", "Rotonde (gesloten zijde)", "Rondell (st\xe4ngd sida)"),
    ("Road End (downhill)", "Fin de Carretera (cuesta abajo)", "Fin de route (descente)", "Stra\xdfenende (bergab)",
     "Fine strada (discesa)", "Einde weg (bergafwaarts)", "V\xe4gens slut (nedf\xf6r)"),
    ("Road End (uphill)", "Fin de Carretera (cuesta arriba)", "Fin de route (mont\xe9e)", "Stra\xdfenende (bergauf)",
     "Fine strada (salita)", "Einde weg (bergopwaarts)", "V\xe4gens slut (uppf\xf6r)"),
    ("Road Ends (slope)", "Fin de Carretera (pendiente)", "Fin de route (pente)", "Stra\xdfenende (Steigung)",
     "Fine strada (pendenza)", "Einde weg (helling)", "V\xe4gens slut (lutning)"),
    # --- highways
    ("Highway S-curve", "{H}", "{H}", "{H}", "{H}", "{H}", "{H}"),
    ("Highway T over a road", "Cruce de autopista sobre calle", "Autoroute au-dessus d'une route", "Autobahn \xfcber Stra\xdfe",
     "Autostrada sopra una strada", "Snelweg over weg", "Motorv\xe4g \xf6ver v\xe4g"),
    ("Highway to avenue", "Incorporaci\xf3n autopista", "Raccordement autoroute", "Autobahnanschluss",
     "Raccordo autostradale", "Aansluiting snelweg", "Motorv\xe4gsanslutning"),
    ("Highway ramp down", "Autopista, rampa de descenso", "Autoroute, bretelle de descente", "Autobahn, Abfahrtsrampe",
     "Autostrada, rampa di discesa", "Snelweg, afritrampe", "Motorväg, nedfartsramp"),
    ("Highway interchange", "{X}", "{X}", "{X}", "{X}", "{X}", "{X}"),
]

_ROWS = {}
for _r in ROWS:
    _ROWS[_r[0]] = dict(zip(LANGS, _r[1:]))

# a name that starts with one of these prefixes is the family's single row ("Highway T (ramp +N,-N)" is "Highway interchange")
FAMILIES = ("Highway S-curve", "Highway to avenue", "Highway to diagonal avenue", "Highway interchange", "Highway T (",
            "Clean flyover", "Cloverleaf")
_FAMILY_ROW = {"Highway S-curve": "Highway S-curve", "Highway to avenue": "Highway to avenue", "Highway ramp down": "Highway ramp down",
               "Highway to diagonal avenue": "Highway to avenue"}
TWIN = {"es": "gemelo iluminado de", "fr": "jumeau \xe9clair\xe9 de", "de": "beleuchtete Variante von",
        "it": "gemello illuminato di", "nl": "verlichte tegenhanger van", "sv": "belyst tvilling av"}
RX_TWIN = re.compile(r"^(.*) \(lit twin of (\d+)\)$")
RX_NN = re.compile(r"\b(\d+)x(\d+)\b")


def tr(text, code):
    """text = the manifest's English name, code = es fr de it nl sv -> the translation, None = no row"""
    if code not in V or not text:
        return None
    m = RX_TWIN.match(text)
    if m:
        core = tr(m.group(1), code)
        return None if core is None else "%s (%s %s)" % (core, TWIN[code], m.group(2))
    key = RX_NN.sub("NxN", text)
    row = _ROWS.get(key)
    if row is None:
        for pre, rk in _FAMILY_ROW.items():
            if key.startswith(pre):
                row = _ROWS[rk]
                break
        else:
            if key.startswith(FAMILIES[3:]) or key.startswith(("Highway interchange", "Highway T (")):
                row = _ROWS["Highway interchange"]
    if row is None:
        return None
    return row[code].format(**V[code])


def check():
    bad = 0
    for r in ROWS:
        if len(r) != 7:
            print("row has %d columns: %r" % (len(r), r[0]))
            bad += 1
            continue
        for code in LANGS:
            try:
                tr(r[0], code).encode("cp1252")
            except Exception as e:
                print("%s %s: %s" % (r[0], code, e))
                bad += 1
    print("netnames: %d rows, %d problems" % (len(ROWS), bad))
    return bad


if __name__ == "__main__":
    sys.exit(1 if len(sys.argv) > 1 and sys.argv[1] == "check" and check() else 0)
