"""upnp_probe.py - what the LAN router answers to UPnP IGD and NAT-PMP (stream mpinet, 2026-12-05).

Everything stays on the LAN: SSDP multicast 239.255.255.250:1900, HTTP to the router's own description / control
URLs, NAT-PMP UDP to the default gateway port 5351. No internet service is contacted.

  py -3.12 re/tools/sc3mp/upnp_probe.py                 read-only: discovery, device, external address, mappings
  py -3.12 re/tools/sc3mp/upnp_probe.py --map 30300     ALSO adds TCP 30300 -> this PC (lease 600 s), reads it back,
                                                        removes it, reads again (needs the owner's OK: it changes the
                                                        router's table for a few seconds)
  --natpmp-map 30300                                    the same through NAT-PMP (opcode 2, lifetime 600 s, then 0)
  --json <file>                                         also write the findings as JSON
  --show-ip                                             print the external address in full (default: masked a.b.x.x)

The C side of the same protocol is re/harness/src/sc3mp_upnp.c; this script is its reference and the LAN check.
"""
import argparse
import ipaddress
import json
import re
import socket
import struct
import subprocess
import sys
import time
import urllib.parse
import xml.etree.ElementTree as ET

SSDP_ADDR = ("239.255.255.250", 1900)
TARGETS = [
    "urn:schemas-upnp-org:device:InternetGatewayDevice:1",
    "urn:schemas-upnp-org:device:InternetGatewayDevice:2",
    "urn:schemas-upnp-org:service:WANIPConnection:1",
    "urn:schemas-upnp-org:service:WANIPConnection:2",
    "urn:schemas-upnp-org:service:WANPPPConnection:1",
    "upnp:rootdevice",
]
WAN_SERVICES = ("urn:schemas-upnp-org:service:WANIPConnection:2", "urn:schemas-upnp-org:service:WANIPConnection:1",
                "urn:schemas-upnp-org:service:WANPPPConnection:1")


def say(*a):
    print(*a, flush=True)


def mask_ip(ip, show):
    if show or not ip:
        return ip
    try:
        a = ipaddress.ip_address(ip)
    except ValueError:
        return ip
    if a.is_private or a in ipaddress.ip_network("100.64.0.0/10"):
        return ip   # private / CGNAT addresses are not identifying
    p = ip.split(".")
    return "%s.%s.x.x" % (p[0], p[1])


def classify(ip):
    """public / private (double NAT) / cgnat / unset"""
    try:
        a = ipaddress.ip_address(ip)
    except ValueError:
        return "invalid"
    if ip in ("0.0.0.0",):
        return "unset"
    if a in ipaddress.ip_network("100.64.0.0/10"):
        return "cgnat"
    if a.is_private:
        return "private"
    if a.is_global:
        return "public"
    return "other"


def gateway_and_local():
    out = subprocess.run(["route", "print", "-4", "0.0.0.0"], capture_output=True, text=True, errors="replace").stdout
    best = None
    for line in out.splitlines():
        f = line.split()
        if len(f) >= 5 and f[0] == "0.0.0.0" and f[1] == "0.0.0.0":
            try:
                metric = int(f[4])
            except ValueError:
                continue
            if best is None or metric < best[2]:
                best = (f[2], f[3], metric)
    return (best[0], best[1]) if best else (None, None)


def ssdp(local_ip, wait=3.0):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
    s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 2)
    if local_ip:
        s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton(local_ip))
        s.bind((local_ip, 0))
    s.settimeout(0.3)
    for st in TARGETS:
        msg = ("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: %s\r\n\r\n" % st)
        s.sendto(msg.encode(), SSDP_ADDR)
    seen = {}
    t0 = time.time()
    while time.time() - t0 < wait:
        try:
            data, addr = s.recvfrom(4096)
        except socket.timeout:
            continue
        txt = data.decode("latin-1")
        hdr = {}
        for line in txt.split("\r\n")[1:]:
            if ":" in line:
                k, v = line.split(":", 1)
                hdr[k.strip().lower()] = v.strip()
        loc = hdr.get("location")
        if loc:
            seen.setdefault(loc, {"from": addr[0], "st": set(), "server": hdr.get("server", "")})["st"].add(hdr.get("st", ""))
    s.close()
    return seen


def http(url, body=None, headers=None, timeout=4.0):
    u = urllib.parse.urlsplit(url)
    host, port = u.hostname, u.port or 80
    path = u.path or "/"
    if u.query:
        path += "?" + u.query
    method = "POST" if body is not None else "GET"
    req = "%s %s HTTP/1.1\r\nHost: %s:%d\r\nConnection: close\r\n" % (method, path, host, port)
    for k, v in (headers or {}).items():
        req += "%s: %s\r\n" % (k, v)
    data = body.encode() if body is not None else b""
    if body is not None:
        req += "Content-Length: %d\r\n" % len(data)
    req += "\r\n"
    with socket.create_connection((host, port), timeout=timeout) as c:
        c.sendall(req.encode() + data)
        buf = b""
        while True:
            try:
                chunk = c.recv(65536)
            except socket.timeout:
                break
            if not chunk:
                break
            buf += chunk
    head, _, rest = buf.partition(b"\r\n\r\n")
    status = head.split(b"\r\n", 1)[0].decode("latin-1")
    if b"transfer-encoding: chunked" in head.lower():
        out, r = b"", rest
        while r:
            line, _, r = r.partition(b"\r\n")
            try:
                n = int(line.split(b";")[0], 16)
            except ValueError:
                break
            if n == 0:
                break
            out += r[:n]
            r = r[n + 2:]
        rest = out
    return status, rest.decode("utf-8", "replace")


def strip_ns(tag):
    return tag.split("}", 1)[-1]


def parse_device(xml_text, base_url):
    root = ET.fromstring(xml_text)
    info = {}
    url_base = None
    for el in root.iter():
        if strip_ns(el.tag) == "URLBase" and el.text:
            url_base = el.text.strip()
    base = url_base or base_url
    services = []
    for dev in root.iter():
        if strip_ns(dev.tag) != "device":
            continue
        d = {strip_ns(c.tag): (c.text or "").strip() for c in dev if len(c) == 0}
        if not info and d.get("deviceType", "").endswith("InternetGatewayDevice:1") or d.get("deviceType", "").endswith("InternetGatewayDevice:2"):
            info = {k: d.get(k, "") for k in ("deviceType", "friendlyName", "manufacturer", "modelName", "modelNumber", "modelDescription")}
        for sl in dev:
            if strip_ns(sl.tag) != "serviceList":
                continue
            for sv in sl:
                s = {strip_ns(c.tag): (c.text or "").strip() for c in sv}
                if s.get("controlURL"):
                    s["controlURL"] = urllib.parse.urljoin(base, s["controlURL"])
                services.append(s)
    if not info:
        for dev in root.iter():
            if strip_ns(dev.tag) == "device":
                d = {strip_ns(c.tag): (c.text or "").strip() for c in dev if len(c) == 0}
                info = {k: d.get(k, "") for k in ("deviceType", "friendlyName", "manufacturer", "modelName", "modelNumber", "modelDescription")}
                break
    return info, services


def soap(ctl, stype, action, args=()):
    body = ('<?xml version="1.0"?>\r\n<s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" '
            's:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><s:Body><u:%s xmlns:u="%s">' % (action, stype))
    for k, v in args:
        body += "<%s>%s</%s>" % (k, v, k)
    body += "</u:%s></s:Body></s:Envelope>\r\n" % action
    st, txt = http(ctl, body, {"Content-Type": 'text/xml; charset="utf-8"', "SOAPAction": '"%s#%s"' % (stype, action)})
    vals = {}
    try:
        for el in ET.fromstring(txt).iter():
            if len(el) == 0 and el.text is not None:
                vals[strip_ns(el.tag)] = el.text.strip()
    except ET.ParseError:
        pass
    return st, vals


def natpmp(gw, payload, timeout=0.25, tries=4):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    t = timeout
    try:
        for _ in range(tries):
            s.settimeout(t)
            s.sendto(payload, (gw, 5351))
            try:
                data, addr = s.recvfrom(64)
                if addr[0] == gw:
                    return data
            except socket.timeout:
                t *= 2
            except ConnectionResetError:
                return b"RESET"   # ICMP port unreachable: nothing listens on 5351
        return None
    finally:
        s.close()


def list_maps(ctl, stype, when):
    maps = []
    for i in range(64):
        st, v = soap(ctl, stype, "GetGenericPortMappingEntry", [("NewPortMappingIndex", i)])
        if not st.endswith("200 OK"):
            break
        maps.append({k: v.get(k) for k in ("NewExternalPort", "NewProtocol", "NewInternalClient", "NewInternalPort", "NewEnabled", "NewPortMappingDescription", "NewLeaseDuration")})
    say("mappings %s: %d" % (when, len(maps)))
    for m in maps:
        say("  %s/%s -> %s:%s %r lease %s" % (m["NewExternalPort"], m["NewProtocol"], m["NewInternalClient"], m["NewInternalPort"], m["NewPortMappingDescription"], m["NewLeaseDuration"]))
    return maps


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--map", type=int, default=0)
    ap.add_argument("--natpmp-map", type=int, default=0)
    ap.add_argument("--json", default=None)
    ap.add_argument("--show-ip", action="store_true")
    ap.add_argument("--allow-permanent", action="store_true", help="retry with lease 0 if the router answers 725")
    a = ap.parse_args()
    res = {"time": time.strftime("%Y-%m-%d %H:%M:%S")}
    gw, local = gateway_and_local()
    res["gateway"], res["local"] = gw, local
    say("gateway %s, this PC %s" % (gw, local))

    # ---- NAT-PMP (RFC 6886) opcode 0: external address. Read-only.
    r = natpmp(gw, b"\x00\x00") if gw else None
    if r == b"RESET":
        res["natpmp"] = "port 5351 closed (ICMP unreachable)"
    elif r is None:
        res["natpmp"] = "no answer"
    elif len(r) >= 12:
        ver, op, rc, epoch = struct.unpack(">BBHI", r[:8])
        ext = socket.inet_ntoa(r[8:12])
        res["natpmp"] = {"version": ver, "op": op, "result": rc, "epoch": epoch, "external": mask_ip(ext, a.show_ip), "class": classify(ext)}
    else:
        res["natpmp"] = "short answer %r" % r
    say("NAT-PMP:", res["natpmp"])

    # ---- UPnP IGD
    found = ssdp(local)
    res["ssdp"] = [{"location": k, "from": v["from"], "server": v["server"], "st": sorted(v["st"])} for k, v in found.items()]
    say("SSDP: %d location(s)" % len(found))
    for loc, v in found.items():
        say("  %s from %s, server %r, st %s" % (loc, v["from"], v["server"], sorted(v["st"])))
    igd = None
    for loc in found:
        try:
            st, xml_text = http(loc)
            info, services = parse_device(xml_text, loc)
        except Exception as e:   # noqa: BLE001
            say("  %s: %r" % (loc, e))
            continue
        wan = [s for s in services if s.get("serviceType") in WAN_SERVICES]
        say("  device %s: %s" % (loc, info))
        for s in services:
            say("    service %s ctl %s" % (s.get("serviceType"), s.get("controlURL")))
        if wan and not igd:
            igd = {"location": loc, "info": info, "service": wan[0]}
    res["igd"] = igd and {"location": igd["location"], "info": igd["info"], "serviceType": igd["service"]["serviceType"],
                          "controlURL": igd["service"]["controlURL"]}
    if igd:
        ctl, stype = igd["service"]["controlURL"], igd["service"]["serviceType"]
        st, v = soap(ctl, stype, "GetExternalIPAddress")
        ext = v.get("NewExternalIPAddress", "")
        res["external"] = {"http": st, "address": mask_ip(ext, a.show_ip), "class": classify(ext) if ext else "none", "raw": {k: v[k] for k in v if k != "NewExternalIPAddress"}}
        say("GetExternalIPAddress: %s %s (%s)" % (st, mask_ip(ext, a.show_ip), res["external"]["class"]))
        st, v = soap(ctl, stype, "GetStatusInfo")
        res["status"] = {"http": st, **v}
        say("GetStatusInfo: %s %s" % (st, v))
        maps = []
        for i in range(64):
            st, v = soap(ctl, stype, "GetGenericPortMappingEntry", [("NewPortMappingIndex", i)])
            if not st.endswith("200 OK"):
                if i == 0:
                    say("GetGenericPortMappingEntry(0): %s %s" % (st, v.get("errorCode", ""), ))
                    res["mappings_err"] = "%s %s %s" % (st, v.get("errorCode", ""), v.get("errorDescription", ""))
                break
            maps.append({k: v.get(k) for k in ("NewExternalPort", "NewProtocol", "NewInternalClient", "NewInternalPort", "NewEnabled", "NewPortMappingDescription", "NewLeaseDuration")})
        res["mappings"] = maps
        say("existing mappings: %d" % len(maps))
        for m in maps:
            say("  %s/%s -> %s:%s %r lease %s" % (m["NewExternalPort"], m["NewProtocol"], m["NewInternalClient"], m["NewInternalPort"], m["NewPortMappingDescription"], m["NewLeaseDuration"]))
        port = a.map or 30300
        st, v = soap(ctl, stype, "GetSpecificPortMappingEntry", [("NewRemoteHost", ""), ("NewExternalPort", port), ("NewProtocol", "TCP")])
        res["specific_before"] = {"http": st, **{k: v[k] for k in v if k.startswith("New") or k.startswith("error")}}
        say("GetSpecificPortMappingEntry TCP %d: %s %s" % (port, st, v))

        if a.map:
            steps = []
            args = [("NewRemoteHost", ""), ("NewExternalPort", a.map), ("NewProtocol", "TCP"), ("NewInternalPort", a.map),
                    ("NewInternalClient", local), ("NewEnabled", 1), ("NewPortMappingDescription", "SC3 multiplayer test"),
                    ("NewLeaseDuration", 600)]
            st, v = soap(ctl, stype, "AddPortMapping", args)
            steps.append(("AddPortMapping lease 600", st, v))
            if not st.endswith("200 OK") and v.get("errorCode") == "725" and a.allow_permanent:   # OnlyPermanentLeasesSupported
                args[-1] = ("NewLeaseDuration", 0)
                st, v = soap(ctl, stype, "AddPortMapping", args)
                steps.append(("AddPortMapping lease 0", st, v))
            st, v = soap(ctl, stype, "GetSpecificPortMappingEntry", [("NewRemoteHost", ""), ("NewExternalPort", a.map), ("NewProtocol", "TCP")])
            steps.append(("GetSpecificPortMappingEntry after add", st, v))
            st, v = soap(ctl, stype, "DeletePortMapping", [("NewRemoteHost", ""), ("NewExternalPort", a.map), ("NewProtocol", "TCP")])
            steps.append(("DeletePortMapping", st, v))
            st, v = soap(ctl, stype, "GetSpecificPortMappingEntry", [("NewRemoteHost", ""), ("NewExternalPort", a.map), ("NewProtocol", "TCP")])
            steps.append(("GetSpecificPortMappingEntry after delete", st, v))
            res["map_test"] = [{"step": s, "http": h, **vv} for s, h, vv in steps]
            for s, h, vv in steps:
                say("%s: %s %s" % (s, h, vv))
            res["mappings_after_upnp"] = list_maps(ctl, stype, "after the UPnP test")
    else:
        say("no WANIPConnection / WANPPPConnection service: UPnP IGD is off or absent")

    if a.natpmp_map and isinstance(res.get("natpmp"), dict):
        p = a.natpmp_map
        r1 = natpmp(gw, struct.pack(">BBHHHI", 0, 2, 0, p, p, 600))
        if igd:   # MiniUPnPd lists NAT-PMP mappings in the UPnP table too: read it back there
            st, v = soap(igd["service"]["controlURL"], igd["service"]["serviceType"], "GetSpecificPortMappingEntry",
                         [("NewRemoteHost", ""), ("NewExternalPort", p), ("NewProtocol", "TCP")])
            res["natpmp_readback"] = {"http": st, **v}
            say("NAT-PMP read back through UPnP: %s %s" % (st, v))
        r2 = natpmp(gw, struct.pack(">BBHHHI", 0, 2, 0, p, 0, 0))   # RFC 6886 delete: external port 0, lifetime 0
        if igd:
            ctl2, st2 = igd["service"]["controlURL"], igd["service"]["serviceType"]
            st, v = soap(ctl2, st2, "GetSpecificPortMappingEntry", [("NewRemoteHost", ""), ("NewExternalPort", p), ("NewProtocol", "TCP")])
            res["natpmp_after_remove"] = {"http": st, **v}
            say("after NAT-PMP remove: %s %s" % (st, v))
            if st.endswith("200 OK"):   # still there: take it out through UPnP so nothing waits for the lease
                st, v = soap(ctl2, st2, "DeletePortMapping", [("NewRemoteHost", ""), ("NewExternalPort", p), ("NewProtocol", "TCP")])
                res["natpmp_fallback_delete"] = {"http": st, **v}
                say("NAT-PMP remove left it: UPnP DeletePortMapping %s %s" % (st, v))
            res["mappings_after_natpmp"] = list_maps(igd["service"]["controlURL"], igd["service"]["serviceType"], "after the NAT-PMP test")
        def dec(r):
            if not r or len(r) < 16:
                return repr(r)
            ver, op, rc, epoch, ip, ep, life = struct.unpack(">BBHIHHI", r[:16])
            return {"op": op, "result": rc, "internal": ip, "external": ep, "lifetime": life}
        res["natpmp_map"] = {"add": dec(r1), "remove": dec(r2)}
        say("NAT-PMP map:", res["natpmp_map"])

    if a.json:
        with open(a.json, "w", encoding="utf-8") as f:
            json.dump(res, f, indent=1, default=list)
    return 0


if __name__ == "__main__":
    sys.exit(main())
