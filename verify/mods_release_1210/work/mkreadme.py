"""mkreadme.py - the 12-10 section of NOTES.md -> readme_new_in.txt (plain text, 120 columns, layout of the earlier
NEW IN sections), then edit stage/zip_1210/README.txt: header line, a WHAT'S INSIDE line for the new extras folder,
NEW IN 2026-12-10 before NEW IN 2026-12-09. (rel1209's mkreadme.py with the 12-10 names.)"""
import textwrap

V = "verify/mods_release_1210/"
notes = open(V + "NOTES.md", encoding="utf-8").read().split("The 2026-12-09 notes follow.")[0].rstrip().splitlines()
out = ["NEW IN 2026-12-10"]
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

p = "stage/zip_1210/README.txt"
raw = open(p, "rb").read()
assert b"\r\n" not in raw
lines = raw.decode("utf-8").split("\n")
assert lines[1] == "Release 2026-12-09 (replaces 2026-12-08b)", lines[1]
lines[1] = "Release 2026-12-10 (replaces 2026-12-09)"
B = chr(92)
m = [i for i, l in enumerate(lines) if l.startswith("extras" + B + "bridge_looks" + B + " ")]
assert len(m) == 1, m
lines[m[0] + 1:m[0] + 1] = ["extras" + B + "avenue_underpass_more" + B + " optional: avenues and boulevards closer under the decorated bridges,",
                            "                         not active: see its README.txt (NEW IN 2026-12-10)"]
k = lines.index("NEW IN 2026-12-09")
lines[k:k] = txt.rstrip("\n").split("\n") + [""]
open(p, "wb").write("\n".join(lines).encode("utf-8"))
print("README lines", len(lines), "new-in lines", len(out))
