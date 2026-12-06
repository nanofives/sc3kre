# STATUS netnames (2026-12-06)

Done. Cause: names come from the manifests per language; es gaps (no "ENGLISH" key, three highway packages without
lang_twin, diagonal_boulevard's English "ENGLISH" value) and fr/de/it/nl/sv had no names at all. Fix: netnames.py + netpack._names.
Details and in-game check (es + en): verify/netnames/RESULTS.md.

Files owned:
- re/tools/netmod/netnames.py (new)
- re/tools/netmod/netpack.py
- re/tools/netmod/diagbv.py
- re/tools/netmod/examples/diagonal_boulevard/manifest.json
- re/tools/netmod/examples/highway_core/manifest.json
- re/tools/netmod/examples/highway_dd_cloverleaf/manifest.json
- re/tools/netmod/examples/highway_diagonal_cloverleaf/manifest.json
- verify/netnames/RESULTS.md, re/sessions/STATUS_netnames.md

Blocked on / for the orchestrator: the release overlay must be rebuilt (netpack install or remanifest over all packages, with
their art) so the new text files ship; remanifest copies the changed manifests. Machine translations need native review.
