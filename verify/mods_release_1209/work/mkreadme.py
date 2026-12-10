"""mkreadme.py - the 12-09 section of NOTES.md -> readme_new_in.txt (plain text, 120 columns, layout of the earlier
NEW IN sections), then edit stage/zip_1209/README.txt: header line, NEW IN 2026-12-09 before NEW IN 2026-12-08b."""
import textwrap

V = "verify/mods_release_1209/"
notes = open(V + "NOTES.md", encoding="utf-8").read().split("The 2026-12-08b notes follow.")[0].rstrip().splitlines()
out = ["NEW IN 2026-12-09"]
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

p = "stage/zip_1209/README.txt"
raw = open(p, "rb").read()
assert b"\r\n" not in raw
lines = raw.decode("utf-8").split("\n")
assert lines[1] == "Release 2026-12-08b (replaces 2026-12-08)", lines[1]
lines[1] = "Release 2026-12-09 (replaces 2026-12-08b)"
m = [i for i, l in enumerate(lines) if l.startswith("mods\\netmod\\ ")]
assert len(m) == 1, m
lines[m[0] + 1:m[0] + 1] = ["mods\\netmod\\bridgepick\\  the pictures of the Bridge window, and bridgeprice.ini, the price factor of each",
                            "                         bridge type (NEW IN 2026-12-09)"]
k = lines.index("NEW IN 2026-12-08b")
lines[k:k] = txt.rstrip("\n").split("\n") + [""]
open(p, "wb").write("\n".join(lines).encode("utf-8"))
print("README lines", len(lines), "new-in lines", len(out))
