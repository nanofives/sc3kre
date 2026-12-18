"""mkreadme.py (rel1218) - the 12-18 section of NOTES.md -> readme_new_in.txt (plain text, 120 columns, layout of the
earlier NEW IN sections), then edit stage/zip_1218/README.txt: header line, the extras zip names in WHAT'S INSIDE
(12-11 -> 12-18, lines 38-39 only), NEW IN 2026-12-18 before NEW IN 2026-12-11. (rel1211's mkreadme.py, 12-18 names.)"""
import textwrap

V = "verify/mods_release_1218/"
notes = open(V + "NOTES.md", encoding="utf-8").read().split("The 2026-12-11 notes follow.")[0].rstrip().splitlines()
out = ["NEW IN 2026-12-18"]
W = 120
for line in notes:
    t = line.replace("**", "").replace("`", "")
    if not t.strip():
        out.append("")
    elif t.startswith("- "):
        out += textwrap.wrap(t[2:], W, initial_indent="- ", subsequent_indent="  ")
    elif line.startswith("**") and line.endswith("**"):
        out.append(t)
    else:
        out += textwrap.wrap(t, W)
txt = "\n".join(out).rstrip() + "\n"
open(V + "readme_new_in.txt", "w", encoding="utf-8", newline="\n").write(txt)

p = "stage/zip_1218/README.txt"
raw = open(p, "rb").read()
assert b"\r\n" not in raw
lines = raw.decode("utf-8").split("\n")
assert lines[1] == "Release 2026-12-11 (replaces 2026-12-10)", lines[1]
lines[1] = "Release 2026-12-18 (replaces 2026-12-11)"
k = lines.index("NEW IN 2026-12-11")
n = 0
for i in range(k):                       # WHAT'S INSIDE only, the old NEW IN sections keep their own names
    if "sc3mods_2026-12-11_extras_" in lines[i]:
        lines[i] = lines[i].replace("sc3mods_2026-12-11_extras_", "sc3mods_2026-12-18_extras_"); n += 1
assert n == 2, n
B = chr(92)
old = "Apps" + B + "sc3netmod.dll       new road, avenue and highway pieces (reads the mods" + B + "netmod folder)"
assert lines.count(old) == 1
lines[lines.index(old)] = ("Apps" + B + "sc3netmod.dll       new road, avenue and highway pieces, mixed tree styles"
                           " (reads the mods" + B + "netmod folder)")
lines[k:k] = txt.rstrip("\n").split("\n") + [""]
open(p, "wb").write("\n".join(lines).encode("utf-8"))
print("README lines", len(lines), "new-in lines", len(out), "extras lines renamed", n)
