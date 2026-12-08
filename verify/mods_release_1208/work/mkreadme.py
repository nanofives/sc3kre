"""mkreadme.py - NOTES.md -> readme_new_in.txt (plain text, 120 columns, the layout of the earlier NEW IN sections),
then edit stage/zip_1208/README.txt: header line, WHAT'S INSIDE lines, NEW IN 2026-12-08 before NEW IN 2026-12-06."""
import re
import textwrap

V = "verify/mods_release_1208/"
notes = open(V + "NOTES.md", encoding="utf-8").read().splitlines()
out = ["NEW IN 2026-12-08"]
W = 120
for line in notes:
    t = line.replace("**", "").replace("`", "")
    if not t.strip():
        out.append("")
        continue
    if t.startswith("  - "):
        out += textwrap.wrap(t[4:], W, initial_indent="  - ", subsequent_indent="    ")
    elif t.startswith("- "):
        out += textwrap.wrap(t[2:], W, initial_indent="- ", subsequent_indent="  ")
    elif line.startswith("**") and line.endswith("**"):
        out.append(t)
    else:
        out += textwrap.wrap(t, W)
txt = "\n".join(out).rstrip() + "\n"
open(V + "readme_new_in.txt", "w", encoding="utf-8", newline="\n").write(txt)

p = "stage/zip_1208/README.txt"
raw = open(p, "rb").read()
crlf = b"\r\n" in raw
s = raw.decode("utf-8")
nl = "\r\n" if crlf else "\n"
lines = s.split(nl)
assert lines[1].startswith("Release 2026-12-06 "), lines[1]
lines[1] = "Release 2026-12-08 (replaces 2026-12-06)"
i = next(k for k, l in enumerate(lines) if l.startswith("Apps\\sc3natworld.bin"))
add = ["Apps\\menubtn_*.bmp       the Styles and Multiplayer buttons of the main menu (NEW IN 2026-12-08)",
       "Apps\\sc3mods.d\\          optional: other packages put their own load lists here (see NEW IN 2026-12-08)"]
lines[i + 1:i + 1] = add
j = next(k for k, l in enumerate(lines) if l.startswith("mods\\netmod\\ "))
lines[j + 1:j + 1] = ["mods\\styles\\             building styles: Brick Lane, and the styles you make in the Styles window (NEW IN 2026-12-08)",
                      "extras\\bridge_looks\\     optional bridge looks, not active: see extras\\bridge_looks\\README.txt (NEW IN 2026-12-08)"]
k = next(k for k, l in enumerate(lines) if l == "NEW IN 2026-12-06")
lines[k:k] = txt.rstrip("\n").split("\n") + [""]
s2 = nl.join(lines)
s2.encode("utf-8")
open(p, "wb").write(s2.encode("utf-8"))
print("README lines", len(lines), "crlf", crlf, "new-in lines", len(out))
