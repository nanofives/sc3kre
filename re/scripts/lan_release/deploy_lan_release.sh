#!/usr/bin/env bash
# deploy_lan_release.sh - publish the staged SimCity 3000 dev build to the mini-server (copy of TD5RE's
# scripts/deploy_release.sh, adapted). Run from LIVING-PC (Git Bash) after stage_lan_release.py.
#
# Served by the existing td5re-files nginx (DockerApps, port 8088) from a subfolder, so the server needs no new
# service, port or firewall rule. TD5RE's deploy never deletes outside its re/assets, so the subfolder survives
# TD5RE publishes.
#
# Since 2026-12-06 that nginx runs on mariano-server2. Players still read
# http://mariano-server.local:8088/simcity/: port 8088 on the old server is a relay to server2. So the UPLOAD goes
# to server2 and the CHECK reads the players' URL. On 2026-12-08 a publish to the old host passed the old check
# (it only fetched manifest.json, which the relay answered with the previous build) and changed nothing players saw.
#
# Upload: first publish = the whole folder as one tar over SSH; later publishes = diff the local manifest against
# the server's and send only the changed files (then the manifest last, so a client never sees a manifest that
# names a file not uploaded yet).
set -euo pipefail

PI_HOST="${PI_HOST:-mariano@mariano-server2.local}"
SSH_KEY="${SSH_KEY:-$HOME/.ssh/id_ed25519_rpi}"
REMOTE_DIR="${REMOTE_DIR:-/home/mariano/td5re-release/simcity}"
FILES_PORT="${FILES_PORT:-8088}"
# What players fetch (sc3_update.ps1 BaseUrl). Checked after the upload.
PUBLIC_URL="${PUBLIC_URL:-http://mariano-server.local:$FILES_PORT/simcity}"
# Staging folder: MAIN/stage/release since 2026-10-27 (re/sessions/CHILD_PROTOCOL.md section 6), the old sibling
# Proyectos/Simcity_release until it is moved.
DEFAULT_STAGE="$HOME/Desktop/Proyectos/Simcity/stage/release"
[ -d "$DEFAULT_STAGE" ] || DEFAULT_STAGE="$HOME/Desktop/Proyectos/Simcity_release"
STAGE="${1:-$DEFAULT_STAGE}"
SSH_OPTS="-o ConnectTimeout=15 -o BatchMode=yes -o StrictHostKeyChecking=accept-new"
SSH_CMD="ssh -i $SSH_KEY $SSH_OPTS"

[ -f "$STAGE/manifest.json" ] || { echo "[!] no manifest.json in $STAGE (run stage_lan_release.py first)"; exit 1; }

echo "[+] Pre-flight: $PI_HOST over SSH ..."
if ! $SSH_CMD "$PI_HOST" true 2>/dev/null; then
    echo "[!] $PI_HOST not reachable with $SSH_KEY. Nothing was published."
    exit 2
fi
$SSH_CMD "$PI_HOST" "mkdir -p '$REMOTE_DIR' && df -h '$REMOTE_DIR' | tail -1"

tmp_remote="$(mktemp)"; list="$(mktemp)"
trap 'rm -f "$tmp_remote" "$list"' EXIT
$SSH_CMD "$PI_HOST" "cat '$REMOTE_DIR/manifest.json' 2>/dev/null" > "$tmp_remote" || true

py -3.12 - "$(cygpath -w "$STAGE/manifest.json")" "$(cygpath -w "$tmp_remote")" "$(cygpath -w "$list")" <<'EOF'
import json, sys
local = json.load(open(sys.argv[1], encoding="utf-8"))
try:
    remote = {f["path"]: f["sha256"] for f in json.load(open(sys.argv[2], encoding="utf-8"))["files"]}
except Exception:
    remote = {}
changed = [f for f in local["files"] if remote.get(f["path"]) != f["sha256"]]
with open(sys.argv[3], "w", encoding="utf-8", newline="\n") as fh:
    fh.write("".join(f["path"] + "\n" for f in changed))
print("    %s publish: %d of %d file(s) to send, %.1f MB" % ("incremental" if remote else "first", len(changed),
      len(local["files"]), sum(f["size"] for f in changed) / 1e6))
EOF

if [ -s "$list" ]; then
    tar --hard-dereference -czf - -C "$STAGE" -T "$list" | $SSH_CMD "$PI_HOST" "tar -xzmf - -C '$REMOTE_DIR'"
fi
tar -czf - -C "$STAGE" manifest.json | $SSH_CMD "$PI_HOST" "tar -xzmf - -C '$REMOTE_DIR'"

echo "[+] Verifying what players fetch: $PUBLIC_URL ..."
py -3.12 - "$(cygpath -w "$STAGE/manifest.json")" "$PUBLIC_URL" <<'PYCHECK'
import hashlib, json, sys, urllib.parse, urllib.request
local = json.load(open(sys.argv[1], encoding="utf-8"))
base = sys.argv[2].rstrip("/") + "/"
try:
    served = json.loads(urllib.request.urlopen(base + "manifest.json", timeout=30).read())
except Exception as e:
    sys.exit("[!] cannot read %smanifest.json: %s" % (base, e))
if served != local:
    sys.exit("[!] NOT PUBLISHED for players: %s serves label %r (%d files), the stage is %r (%d files). "
             "The upload went to a host that does not serve that URL." % (
                 base, served.get("label"), len(served.get("files", [])), local.get("label"), len(local["files"])))
# one real file, the largest, so a manifest without its files cannot pass
f = max(local["files"], key=lambda e: e["size"])
data = urllib.request.urlopen(base + urllib.parse.quote(f["path"]), timeout=300).read()
if hashlib.sha256(data).hexdigest().lower() != f["sha256"].lower():
    sys.exit("[!] %s is served with the wrong content" % f["path"])
print("    OK: label %s, %d files, manifest equal, %s matches" % (local.get("label"), len(local["files"]), f["path"]))
PYCHECK
echo "[+] Done. On each PC: copy update.bat + sc3_update.ps1 into an empty folder (first time) and run update.bat."
