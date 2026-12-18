"""Scan files on Jotti (virusscan.jotti.org): multipart POST to /en-US/submit-file, follow to the filescanjob page,
poll /ajax/filescanjobprogress.php?id=<job>. Usage: py -3.12 jotti.py out.json file [file ...]"""
import http.cookiejar
import json
import os
import re
import sys
import time
import urllib.request
import uuid

UA = {"User-Agent": "Mozilla/5.0"}
cj = http.cookiejar.CookieJar()
op = urllib.request.build_opener(urllib.request.HTTPCookieProcessor(cj))


def get(url):
    return op.open(urllib.request.Request(url, headers=UA), timeout=60)


def scan(path):
    get("https://virusscan.jotti.org/en-US/scan-file").read()
    b = uuid.uuid4().hex
    data = open(path, "rb").read()
    body = (f"--{b}\r\nContent-Disposition: form-data; name=\"MAX_FILE_SIZE\"\r\n\r\n262144000\r\n"
            f"--{b}\r\nContent-Disposition: form-data; name=\"sample-file[]\"; filename=\"{os.path.basename(path)}\"\r\n"
            f"Content-Type: application/octet-stream\r\n\r\n").encode() + data + \
           f"\r\n--{b}\r\nContent-Disposition: form-data; name=\"submit\"\r\n\r\nSubmit\r\n--{b}--\r\n".encode()
    r = op.open(urllib.request.Request("https://virusscan.jotti.org/en-US/submit-file", data=body,
                                       headers=dict(UA, **{"Content-Type": f"multipart/form-data; boundary={b}"})),
                timeout=120)
    url = r.geturl()
    m = re.search(r"filescanjob/([a-z0-9]+)", url)
    if not m:
        raise SystemExit("no job in %s: %s" % (url, r.read()[:400]))
    job = m.group(1)
    for _ in range(120):
        time.sleep(5)
        p = json.loads(get(f"https://virusscan.jotti.org/ajax/filescanjobprogress.php?id={job}").read())
        if p.get("ready") or p.get("status") == "finished" or "finished" in json.dumps(p).lower():
            break
    page = get(f"https://virusscan.jotti.org/en-US/filescanjob/{job}").read().decode("utf8", "replace")
    status = re.search(r"Scan finished\.[^<]*", page)
    flagged = re.findall(r'class="[^"]*scanresult[^"]*"[^>]*>\s*([^<]+)<', page)
    flagged = [f.strip() for f in flagged if f.strip() and f.strip().lower() not in ("found nothing", "")]
    return {"job": job, "status": status.group(0).strip() if status else "?", "progress": p, "flagged": flagged}


out = {}
for f in sys.argv[2:]:
    out[os.path.basename(f)] = scan(f)
    print(os.path.basename(f), out[os.path.basename(f)]["job"], out[os.path.basename(f)]["status"], out[os.path.basename(f)]["flagged"])
json.dump(out, open(sys.argv[1], "w"), indent=1)
