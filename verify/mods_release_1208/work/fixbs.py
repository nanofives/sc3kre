"""Repair control characters that a shell heredoc made out of Windows path backslashes (\n, \b, \t, \r, \f, \a, \v)."""
import sys

BS = "\\"
REPL = {"\n" + "etmod": BS + "netmod", "\x08": BS + "b", "\t": BS + "t", "\r": BS + "r", "\x0c": BS + "f",
        "\x07": BS + "a", "\x0b": BS + "v"}
for p in sys.argv[1:]:
    s = open(p, encoding="utf-8", newline="").read()
    n0 = s
    for k, v in REPL.items():
        s = s.replace(k, v)
    open(p, "w", encoding="utf-8", newline="").write(s)
    bad = [c for c in s if ord(c) < 32 and c not in "\n"]
    print(p, "changed" if s != n0 else "unchanged", "control chars left:", len(bad))
