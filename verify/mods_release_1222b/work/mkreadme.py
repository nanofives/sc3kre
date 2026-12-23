"""mkreadme.py (rel1222b) - the 12-18b section of NOTES.md -> readme_new_in.txt (plain text, 120 columns), then edit
stage/zip_1222b/README.txt: header line, NEW IN 2026-12-22b before NEW IN 2026-12-22. (rel1208b's, 12-18b names.)"""
import textwrap

V = "verify/mods_release_1222b/"
notes = open(V + "NOTES.md", encoding="utf-8").read().split("The 2026-12-22 notes follow.")[0].rstrip().splitlines()
out = ["NEW IN 2026-12-22b"]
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

p = "stage/zip_1222b/README.txt"
raw = open(p, "rb").read()
assert b"\r\n" not in raw
lines = raw.decode("utf-8").split("\n")
assert lines[1] == "Release 2026-12-22 (replaces 2026-12-18b)", lines[1]
lines[1] = "Release 2026-12-22b (replaces 2026-12-22)"
k = lines.index("NEW IN 2026-12-22")
lines[k:k] = txt.rstrip("\n").split("\n") + [""]
open(p, "wb").write("\n".join(lines).encode("utf-8"))
print("README lines", len(lines), "new-in lines", len(out))
