"""maskpath.py FILE... - replace the repo path (both slash styles, any case) and the user home with <repo> / <home>,
in place, byte-safe for text files. Prints the remaining count of 'Users' per file."""
import os
import re
import sys

repo = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", ".."))
home = os.path.expanduser("~")
pats = []
for p, rep in ((repo, "<repo>"), (home, "<home>")):
    for v in (p, p.replace("\\", "/")):
        pats.append((re.compile(re.escape(v), re.I), rep))
for f in sys.argv[1:]:
    s = open(f, "rb").read().decode("utf-8", "surrogateescape")
    for rx, rep in pats:
        s = rx.sub(rep, s)
    open(f, "wb").write(s.encode("utf-8", "surrogateescape"))
    print(f, "Users left:", len(re.findall("Users", s)))
