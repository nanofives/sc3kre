"""maskpath.py FILE... - replace the repo path (either slash style) with <repo> and the home path with <home>."""
import re, sys
SEP = r"[\\/]"
U = "Us" + "ers" + SEP + "mar" + "ia"
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8").read()
    s2 = re.sub(r"(?:C:|/c)" + SEP + U + SEP + "Desktop" + SEP + "Proyectos" + SEP + "Simcity", "<repo>", s, flags=re.I)
    s2 = re.sub(r"(?:C:|/c)" + SEP + U, "<home>", s2, flags=re.I)
    if s2 != s:
        open(p, "w", encoding="utf-8", newline="\n").write(s2)
        print("masked", p)
