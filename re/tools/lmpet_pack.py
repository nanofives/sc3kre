#!/usr/bin/env python3
r"""lmpet_pack.py - writes the netpack package of the landmark petitions (lmpet, round 2026-12-01).

sc3resize LMLOCK + PETITION (re/harness/src/sc3resize_lmlock.c) raises a stock petition when landmarks unlock. The
petition's text is game data: records {0x2026960B, <PETITIONER_STRINGS_* group>, <petition id>} in
Apps\Res\Text\<language>\*.IXF, one per kind, and a PetitionerExtraInfo.ini row for its face (LANDMARK_LOCKS.md 8).
This script writes those as a netpack package (re/analysis/NETPACK.md), so netpack builds one IXF per group and
language, lists it in SYS.PAK Default.ini [DBSegments] and sc3netmod serves it from its overlay:

  re/tools/netmod/examples/landmark_petitions/manifest.json

Ids: 0x4C4D5000 + class, class 0 = no class or mixed, 1..5 = lmselect's classes. Each id has the four records of a
stock reward petition (ids 1, 4, 7, 10 in Sc3StringsPetitioner*.IXF: NAME, HEADING, MESSAGE, TICKER; no buttons, so
the window shows one OK). %YOURCITY% and %YOURNAME% are stock tokens (SIMADV 0x1002a773). %LANDMARK% is not: the mod
replaces it after GetPetitionerStructureFromID with the landmark's name, or "<n> landmarks, among them <name>".

Language note: netpack writes the English text into Res\Text\ENGLISH (netpack.py _names, owner 2026-11-17), the folder
both a US game and the owner's Spanish install read. "lang_twin": true (task lmlang 2026-12-01) makes netpack also write
the Spanish texts below under "ENGLISH" as a twin that sc3netmod LANGTWIN serves when that folder's text is Spanish.

  py -3.12 re/tools/lmpet_pack.py            # write the manifest
  py -3.12 re/tools/lmpet_pack.py --check    # exit 1 when the manifest on disk differs
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "netmod", "examples", "landmark_petitions", "manifest.json")

ID0 = 0x4C4D5000
# PetitionerManager.ini (SYS.PAK) [PETITIONER_STRINGS_*], the SC3_PETITIONER_* group of each kind
G_NAME, G_HEADING, G_MESSAGE, G_TICKER = 0x826DD2D0, 0xC26DD29B, 0xC26DD2AB, 0x026DD322
# Res\Text folder -> texts. ENGLISH holds the Spanish text on this install (ixf_parse.py), English-UK the English.
LANGS = ["ENGLISH", "English-UK", "FRENCH", "GERMAN", "ITALIAN", "DUTCH", "SWEDISH"]

T = {
    "ENGLISH": {
        "name": "Comisión de Patrimonio Urbano",
        "classes": ["", "Pequeños", "Medianos", "Grandes", "Enormes", "Gigantes"],
        "heading0": "Aprobados nuevos edificios destacados",
        "heading": "Aprobados nuevos edificios destacados: %s",
        "message": "Alcalde %YOURNAME%, %YOURCITY% ha llegado lejos, y la comisión lo reconoce. Ya se puede construir "
                   "%LANDMARK%.\n\nLos planos esperan en el menú de edificios destacados. Elija un buen lugar: estos "
                   "edificios ponen a una ciudad en el mapa.",
        "ticker": "La comisión de patrimonio aprueba nuevos edificios destacados para %YOURCITY%",
    },
    "English-UK": {
        "name": "City Heritage Commission",
        "classes": ["", "Small", "Medium", "Large", "Huge", "Giant"],
        "heading0": "New Landmarks Approved",
        "heading": "New Landmarks Approved: %s",
        "message": "Mayor %YOURNAME%, %YOURCITY% has come a long way, and the commission has noticed. You may now build "
                   "%LANDMARK%.\n\nThe plans are waiting in the Landmarks menu. Choose the site well: buildings like these "
                   "put a city on the map.",
        "ticker": "Heritage Commission Approves New Landmarks For %YOURCITY%",
    },
    "FRENCH": {
        "name": "Commission du patrimoine urbain",
        "classes": ["", "Petits", "Moyens", "Grands", "Énormes", "Géants"],
        "heading0": "Nouveaux monuments approuvés",
        "heading": "Nouveaux monuments approuvés : %s",
        "message": "Maire %YOURNAME%, %YOURCITY% a fait du chemin, et la commission l'a remarqué. Vous pouvez "
                   "désormais construire %LANDMARK%.\n\nLes plans vous attendent dans le menu des monuments. Choisissez "
                   "bien l'emplacement : ces bâtiments font connaître une ville.",
        "ticker": "La commission du patrimoine approuve de nouveaux monuments pour %YOURCITY%",
    },
    "GERMAN": {
        "name": "Städtische Denkmalkommission",
        "classes": ["", "Klein", "Mittel", "Groß", "Riesig", "Gigantisch"],
        "heading0": "Neue Wahrzeichen genehmigt",
        "heading": "Neue Wahrzeichen genehmigt: %s",
        "message": "Bürgermeister %YOURNAME%, %YOURCITY% hat es weit gebracht, und die Kommission hat es bemerkt. Sie "
                   "können jetzt %LANDMARK% bauen.\n\nDie Pläne liegen im Menü der Wahrzeichen bereit. "
                   "Wählen Sie den Standort gut: Solche Bauten machen eine Stadt bekannt.",
        "ticker": "Denkmalkommission genehmigt neue Wahrzeichen für %YOURCITY%",
    },
    "ITALIAN": {
        "name": "Commissione per il patrimonio urbano",
        "classes": ["", "Piccoli", "Medi", "Grandi", "Enormi", "Giganti"],
        "heading0": "Approvati nuovi monumenti",
        "heading": "Approvati nuovi monumenti: %s",
        "message": "Sindaco %YOURNAME%, %YOURCITY% ha fatto molta strada, e la commissione se n'è accorta. Ora si può "
                   "costruire %LANDMARK%.\n\nI progetti sono pronti nel menù dei monumenti. Scegli bene il luogo: "
                   "edifici come questi mettono una città sulla mappa.",
        "ticker": "La commissione per il patrimonio approva nuovi monumenti per %YOURCITY%",
    },
    "DUTCH": {
        "name": "Stedelijke Monumentencommissie",
        "classes": ["", "Klein", "Middel", "Groot", "Enorm", "Reusachtig"],
        "heading0": "Nieuwe bezienswaardigheden goedgekeurd",
        "heading": "Nieuwe bezienswaardigheden goedgekeurd: %s",
        "message": "Burgemeester %YOURNAME%, %YOURCITY% heeft een lange weg afgelegd, en de commissie heeft dat gezien. U "
                   "kunt nu %LANDMARK% bouwen.\n\nDe plannen liggen klaar in het menu met bezienswaardigheden. Kies de plek "
                   "goed: zulke gebouwen zetten een stad op de kaart.",
        "ticker": "Monumentencommissie keurt nieuwe bezienswaardigheden goed voor %YOURCITY%",
    },
    "SWEDISH": {
        "name": "Stadens kulturarvskommission",
        "classes": ["", "Små", "Mellan", "Stora", "Enorma", "Jättar"],
        "heading0": "Nya landmärken godkända",
        "heading": "Nya landmärken godkända: %s",
        "message": "Borgmästare %YOURNAME%, %YOURCITY% har kommit långt, och kommissionen har märkt det. Nu kan "
                   "du bygga %LANDMARK%.\n\nRitningarna väntar i menyn för landmärken. Välj platsen "
                   "väl: sådana byggnader sätter en stad på kartan.",
        "ticker": "Kulturarvskommissionen godkänner nya landmärken för %YOURCITY%",
    },
}


def manifest():
    texts = []
    for c in range(6):
        pid = "0x%08X" % (ID0 + c)

        def per(f):
            return {lang: f(T[lang]) for lang in LANGS}
        texts.append({"group": "0x%08X" % G_NAME, "id": pid, "text": per(lambda t: t["name"])})
        texts.append({"group": "0x%08X" % G_HEADING, "id": pid,
                      "text": per(lambda t: t["heading0"] if c == 0 else t["heading"] % t["classes"][c])})
        texts.append({"group": "0x%08X" % G_MESSAGE, "id": pid, "text": per(lambda t: t["message"])})
        texts.append({"group": "0x%08X" % G_TICKER, "id": pid, "text": per(lambda t: t["ticker"])})
    for lang in LANGS:                                   # netpack writes cp1252 (netpack.py names / texts)
        for t in texts:
            t["text"][lang].encode("cp1252")
    return {
        "netpack": 1,
        "name": "landmark_petitions",
        "version": "1.0.0",
        "author": "sc3kre",
        "description": "lmpet (round 2026-12-01): the texts of the petition sc3resize LMLOCK raises when landmarks unlock "
                       "(PETITION block, sc3resize.ini [lmlock] petition=1). Ids 0x4C4D5000 + lmselect class (0 = none "
                       "or mixed), four records each in the stock petitioner groups, like the stock reward petitions; "
                       "%LANDMARK% is filled in by the mod. Without this package the mod shows its in-frame box instead. "
                       "Written by re/tools/lmpet_pack.py; analysis re/analysis/LANDMARK_LOCKS.md 8.",
        "lang_twin": True,                               # task lmlang: Spanish twin of the ENGLISH folder's texts
        "texts": texts,
        "ini": [{"file": "PetitionerExtraInfo.ini", "section": "PetitionerExtraInfo", "key": "0x%08X" % (ID0 + c),
                 "op": "add", "value": "2,0"} for c in range(6)],
    }


def main(argv):
    body = json.dumps(manifest(), indent=2, ensure_ascii=False) + "\n"
    if "--check" in argv:
        old = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        print("landmark_petitions manifest: %s" % ("up to date" if old == body else "DIFFERS"))
        return 0 if old == body else 1
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(body)
    print("wrote %s (%d texts x %d languages, %d ini rows)" % (OUT, len(manifest()["texts"]), len(LANGS), 6))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
