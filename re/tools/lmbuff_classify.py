"""lmbuff_classify.py - child lmbuff (round 2026-12-01b): purpose category of every stock and Maxis-pack landmark.

Input: the CSV re/tools/lmvolume.py writes (--csv; stock Apps\\Res\\Occupant + the converted Maxis packs via --dat).
The three Landmark Pack 1 rows (MOMA, Transamerica, Palace of Fine Arts) are added from verify/lmselect/RESULTS.md when
the CSV lacks them (lmvolume read pack 1 in lmselect's tree; here only pack 2 came out of --dat).
Output: a Markdown table (name, key, lot, volume, class, category, why) and the count per category.

  py -3.12 lmbuff_classify.py lmvol.csv > table.md
  py -3.12 lmbuff_classify.py lmvol.csv --keys re/tools/lmbuff_keys.csv   (the key table lmbuff_pack.py reads)
"""
import csv, sys, collections

EDGES = (4500, 9000, 16000, 32000)          # lmselect classes (LANDMARK_SELECTOR.md 3)
CATS = {"W": "Worship", "G": "Government", "C": "Culture", "T": "Tower", "B": "Business",
        "P": "Palace", "M": "Monument", "S": "Square", "V": "Venue"}

# name -> (category, why). Names as the exemplars spell them.
C = {
    "Anglican Cathedral": ("W", "cathedral"), "Frauenkirche": ("W", "church"),
    "Helsinki Cathedral": ("W", "cathedral"), "Liverpool Cathedral": ("W", "cathedral"),
    "PaulsKirche": ("W", "church (Frankfurt St. Paul's)"), "Shitennoji": ("W", "Buddhist temple"),
    "St. Stephen's Cathedral": ("W", "cathedral"), "The Duomo": ("W", "cathedral"),
    "Chartres Cathedral": ("W", "cathedral"), "Notre Dame": ("W", "cathedral"),
    "Gedaechtniskirche": ("W", "memorial church"), "Hagia Sofia": ("W", "basilica / mosque"),
    "Dome of the Rock": ("W", "shrine"), "Daibutu": ("W", "Great Buddha statue at a temple"),
    "St. Basil's Cathedral": ("W", "cathedral"), "Temple Expiatiori de la Sagrada Familia": ("W", "basilica"),
    "St Paul's Cathedral": ("W", "cathedral"), "Westminster Abbey": ("W", "abbey"),
    "Old North Church": ("W", "church"),
    "Kokkai": ("G", "national parliament"), "Rotes Rathaus": ("G", "city hall"), "DerRoemer": ("G", "city hall"),
    "Congresshalle": ("G", "congress hall"), "Taiwan Presidential Building": ("G", "presidential office"),
    "United States Capitol": ("G", "parliament"), "White House": ("G", "head of state"),
    "City Hall or Independence Hall": ("G", "city hall / assembly hall"), "San Francisco City Hall": ("G", "city hall"),
    "United Nations": ("G", "assembly"), "Big Ben": ("G", "parliament clock tower"),
    "Old State House": ("G", "former state house"), "Conciergerie": ("G", "palace of justice"),
    "Palace of Fine Arts": ("C", "exhibition hall"), "Semper Opera": ("C", "opera"),
    "Sydney Opera House": ("C", "opera"), "Maison de Radio France": ("C", "broadcasting house"),
    "Broadcasting Building": ("C", "broadcasting house"), "National Museum": ("C", "museum"),
    "Adler Planetarium": ("C", "planetarium"), "Art Institute of Chicago": ("C", "art museum"),
    "Shedd Aquarium": ("C", "aquarium"), "American Museum of Natural History": ("C", "museum"),
    "Guggenheim": ("C", "art museum"), "Museum Of Modern Art": ("C", "art museum"),
    "Lincoln Center": ("C", "performing arts"), "NY Public Library": ("C", "library"),
    "Smithsonian Castle": ("C", "museum institution"), "Capitol Records Bldg": ("C", "music label tower"),
    "CN Tower": ("T", "observation tower"), "Eiffel Tower": ("T", "observation tower"),
    "Fernseeturm 2": ("T", "TV / observation tower"), "Tokyo Tower": ("T", "observation tower"),
    "NamSam Tower (images from DooRyoTower)": ("T", "TV / observation tower"), "Coit Tower": ("T", "observation tower"),
    "Pharos of Alexandria": ("T", "lighthouse tower"),
    "Korea Life Building": ("B", "office tower"), "One Canada": ("B", "office tower"),
    "Bank Of China Tower": ("B", "bank tower"), "La Tour Montparnasse": ("B", "office tower"),
    "Petronas Twin Tower A": ("B", "office tower"), "Petronas Twin Tower B": ("B", "office tower"),
    "Peachtree Tower": ("B", "office tower"), "Renaissance Center": ("B", "office complex"),
    "700 Louisiana": ("B", "office tower"), "Empire State Building": ("B", "office tower"),
    "Rockefeller Center": ("B", "office complex"), "World Trade Center A": ("B", "office tower"),
    "World Trade Center B": ("B", "office tower"), "Columbia Seafirst Center": ("B", "office tower"),
    "Bank of America": ("B", "bank tower"), "Transamerica Tower": ("B", "office tower"),
    "Transamerica": ("B", "office tower"), "Smith Tower": ("B", "early office tower"),
    "Liver Building": ("B", "insurance offices"), "California Plaza": ("B", "office plaza"),
    "Atlantis Condominium": ("B", "residential tower, Business is the nearest fit"),
    "Schloss Schoenbrunn": ("P", "palace"), "Schloss Neuschwanstein": ("P", "castle"),
    "Stockholm Palace": ("P", "palace"), "Himeji Castle": ("P", "castle"), "Palacio Real": ("P", "palace"),
    "Tower of London": ("P", "fortress"), "konjungjon": ("P", "throne hall"),
    "Alcatraz Complex East": ("P", "island fortress"), "Alcatraz Complex West": ("P", "island fortress"),
    "Arc de Triomphe": ("M", "triumphal arch"), "Brandenburg Gate": ("M", "city gate"),
    "Statue of Liberty": ("M", "statue"), "Washington Monument": ("M", "obelisk"),
    "Jefferson Memorial": ("M", "memorial"), "Lincoln Memorial": ("M", "memorial"), "Gateway Arch": ("M", "arch"),
    "CKS Memorial Hall": ("M", "memorial"), "Dr.  Sun Memorial Hall": ("M", "memorial"),
    "Great Pyramids": ("M", "ancient monument"), "Sphinx": ("M", "ancient monument"),
    "Parthenon": ("M", "ancient temple ruin"), "Taj Mahal": ("M", "mausoleum"), "Holsten Tor": ("M", "city gate"),
    "Nam Dae moon": ("M", "city gate"), "Eschenheimer Turm": ("M", "medieval gate tower"),
    "The Alamo": ("M", "historic mission"),
    "Place de la Concorde": ("S", "square"), "Trafalgar Square": ("S", "square"),
    "Quincy Market/Faneuil": ("S", "market hall"),
    "Melbourne Cricket Ground": ("V", "stadium"), "Grand Central Station": ("V", "rail terminal"),
    "Grand Hotel": ("V", "hotel"),
}
PACK1 = [  # verify/lmselect/RESULTS.md 1 (MOMA, Transamerica); Palace of Fine Arts = stock 9510's art (PLOPPABLES 3)
    {"src": "LandmarkPack1", "group": "0x43B843E4", "inst": "9505", "name": "Museum Of Modern Art", "type": "18040",
     "x": "4", "z": "4", "vol": "14654"},
    {"src": "LandmarkPack1", "group": "0x43B843E4", "inst": "9506", "name": "Transamerica Tower", "type": "18040",
     "x": "4", "z": "4", "vol": "47539"},
    {"src": "LandmarkPack1", "group": "0x43B843E4", "inst": "9510", "name": "Palace of Fine Arts", "type": "18040",
     "x": "4", "z": "4", "vol": None},
]


def klass(v):
    for k, e in enumerate(EDGES):
        if v < e:
            return k + 1
    return 5


def main(argv):
    rows = list(csv.DictReader(open(argv[0], newline="")))
    have = {(r["group"].upper(), r["inst"]) for r in rows}
    stock_pfa = next(r for r in rows if r["name"] == "Palace of Fine Arts")
    for r in PACK1:
        if (r["group"].upper(), r["inst"]) not in have:
            r = dict(r)
            if r["vol"] is None:
                r["vol"] = stock_pfa["vol"]
            rows.append(r)
    miss = [r["name"] for r in rows if r["name"] not in C]
    if miss:
        raise SystemExit("no category for: %s" % miss)
    rows.sort(key=lambda r: ("WGCTBPMSV".index(C[r["name"]][0]), -int(r["vol"])))
    if "--keys" in argv:
        with open(argv[argv.index("--keys") + 1], "w", encoding="utf-8", newline="\n") as fh:
            fh.write("group,instance,category,name\n")
            for r in sorted(rows, key=lambda r: (int(r["group"], 16), int(r["inst"]))):
                fh.write("0x%08X,%d,%s,%s\n" % (int(r["group"], 16), int(r["inst"]), CATS[C[r["name"]][0]].lower(), r["name"]))
        return 0
    print("| # | name | key (group, instance) | type | lot | volume | class | category | why |")
    print("|---:|---|---|---:|---|---:|---:|---|---|")
    cnt = collections.Counter()
    cls = collections.defaultdict(collections.Counter)
    for i, r in enumerate(rows, 1):
        c, why = C[r["name"]]
        k = klass(int(r["vol"]))
        cnt[c] += 1
        cls[c][k] += 1
        src = "" if r.get("src", "stock") == "stock" else " (%s)" % r["src"].split("_")[0]
        print("| %d | %s%s | %s, %s | %s | %sx%s | %s | %d | %s | %s |" % (
            i, r["name"], src, r["group"], r["inst"], r["type"], r["x"], r["z"], r["vol"], k, CATS[c], why))
    print()
    print("| category | landmarks | class 1 / 2 / 3 / 4 / 5 |")
    print("|---|---:|---|")
    for c in "WGCTBPMSV":
        print("| %s | %d | %s |" % (CATS[c], cnt[c], " / ".join(str(cls[c][k]) for k in range(1, 6))))
    print("| total | %d | %s |" % (sum(cnt.values()),
                                   " / ".join(str(sum(cls[c][k] for c in cls)) for k in range(1, 6))))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
