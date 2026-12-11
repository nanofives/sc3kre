"""mkreadme.py - the 12-11 section of NOTES.md -> readme_new_in.txt (plain text, 120 columns, layout of the earlier
NEW IN sections), then edit stage/zip_1211/README.txt: header line, the two extras lines of WHAT'S INSIDE replaced by
one line for the separate extras zip, NEW IN 2026-12-11 before NEW IN 2026-12-10. (rel1210's mkreadme.py with the
12-11 names.)"""
import textwrap

V = "verify/mods_release_1211/"
notes = open(V + "NOTES.md", encoding="utf-8").read().split("The 2026-12-10 notes follow.")[0].rstrip().splitlines()
out = ["NEW IN 2026-12-11"]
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

p = "stage/zip_1211/README.txt"
raw = open(p, "rb").read()
assert b"\r\n" not in raw
lines = raw.decode("utf-8").split("\n")
assert lines[1] == "Release 2026-12-10 (replaces 2026-12-09)", lines[1]
lines[1] = "Release 2026-12-11 (replaces 2026-12-10)"
B = chr(92)
m = [i for i, l in enumerate(lines) if l.startswith("extras" + B + "bridge_looks" + B + " ")]
assert len(m) == 1, m
assert lines[m[0] + 1].startswith("extras" + B + "avenue_underpass_more" + B + " ") and lines[m[0] + 2].startswith("    "), lines[m[0]:m[0] + 3]
lines[m[0]:m[0] + 3] = ["extras" + B + "                  optional, two separate downloads (GitHub limits the size of one file):",
                        "                         sc3mods_2026-12-11_extras_1.zip: bridge looks long_grey, long_green, susp_concrete,",
                        "                         susp_redbrick. sc3mods_2026-12-11_extras_2.zip: arch_steel, arch_green, viaduct and",
                        "                         extras" + B + "avenue_underpass_more. Unzip one into the game folder, then see the README.txt",
                        "                         of the folder you want. Nothing in them is active until you do its steps (NEW IN 2026-12-11)"]
k = lines.index("NEW IN 2026-12-10")
lines[k:k] = txt.rstrip("\n").split("\n") + [""]
open(p, "wb").write("\n".join(lines).encode("utf-8"))
print("README lines", len(lines), "new-in lines", len(out))
