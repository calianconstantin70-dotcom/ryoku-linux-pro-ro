#!/usr/bin/env python3
"""Motor Python pentru ryoku-camere: scanare camere DDM's (LAN/RTSP/ONVIF),
control PTZ SOAP/HTTP, captură foto, înregistrare, multi-grid și detecție mișcare."""

import base64
import concurrent.futures
import datetime
import hashlib
import html
import ipaddress
import json
import os
import re
import secrets
import shutil
import signal
import socket
import subprocess
import sys
import threading
import time
import urllib.error
import urllib.parse
import urllib.request

CONF_DIR = os.path.expanduser("~/.config/ryoku-camere")
CONF_FILE = os.path.join(CONF_DIR, "camere.json")
REMOTE_CONF_FILE = os.path.join(CONF_DIR, "remote.json")
_LAN_REACH_CACHE = {}
_LAN_REACH_LOCK = threading.Lock()
STATE_DIR = os.path.expanduser("~/.local/state/ryoku-camere")
AUDIO_CACHE_FILE = os.path.join(STATE_DIR, "audio_cache.json")
DVR_CACHE_FILE = os.path.join(STATE_DIR, "dvr_storage_cache.json")
_AUDIO_CACHE_LOCK = threading.Lock()
PIC_DIR = os.path.expanduser("~/Pictures/Camere-DDMs")
VID_DIR = os.path.expanduser("~/Videos/Camere-DDMs")
VID_UNLIM_DIR = os.path.join(VID_DIR, "Nelimitat")

for _d in (CONF_DIR, STATE_DIR, PIC_DIR, VID_DIR, VID_UNLIM_DIR):
    try:
        os.makedirs(_d, exist_ok=True)
    except OSError:
        pass


def load_cams():
    if os.path.exists(CONF_FILE):
        try:
            with open(CONF_FILE, "r", encoding="utf-8") as f:
                data = json.load(f)
                if isinstance(data, list):
                    return data
        except Exception:
            pass
    return []


def save_cams(cams):
    os.makedirs(CONF_DIR, exist_ok=True)
    with open(CONF_FILE, "w", encoding="utf-8") as f:
        json.dump(cams, f, indent=2, ensure_ascii=False)


def tcp_open(ip, port, timeout=0.35):
    try:
        with socket.create_connection((ip, int(port)), timeout=timeout):
            return True
    except Exception:
        return False


def load_remote_cfg():
    if os.path.exists(REMOTE_CONF_FILE):
        try:
            with open(REMOTE_CONF_FILE, "r", encoding="utf-8") as f:
                d = json.load(f)
                if isinstance(d, dict):
                    d.setdefault("mode", "auto")
                    d.setdefault("hosts", {})
                    return d
        except Exception:
            pass
    return {"mode": "auto", "hosts": {}}


def save_remote_cfg(cfg):
    os.makedirs(CONF_DIR, exist_ok=True)
    with open(REMOTE_CONF_FILE, "w", encoding="utf-8") as f:
        json.dump(cfg, f, indent=2, ensure_ascii=False)
    try:
        os.chmod(REMOTE_CONF_FILE, 0o600)
    except OSError:
        pass


def _lan_reachable_cached(ip, port, ttl=15.0):
    key = (str(ip), int(port))
    now = time.monotonic()
    with _LAN_REACH_LOCK:
        cached = _LAN_REACH_CACHE.get(key)
        if cached and (now - cached[1]) < ttl:
            return cached[0]
    ok = tcp_open(ip, port, timeout=0.35)
    with _LAN_REACH_LOCK:
        _LAN_REACH_CACHE[key] = (ok, now)
    return ok


def resolve_endpoint(cam):
    """Alege automat între adresa LAN și adresa de la distanță (VPN/Tailscale/DDNS)."""
    lan_ip = str(cam.get("ip", "")).strip()
    lan_port = int(cam.get("rtsp_port") or 554)
    rcfg = load_remote_cfg()
    mode = str(rcfg.get("mode") or "auto").lower()
    entry = (rcfg.get("hosts") or {}).get(lan_ip) or {}
    rem_host = str(cam.get("remote_host") or entry.get("remote_host") or "").strip()
    rem_port = int(cam.get("remote_port") or entry.get("remote_port") or lan_port)

    if mode == "lan" or not rem_host:
        return lan_ip, lan_port, "lan"
    if mode == "remote":
        return rem_host, rem_port, "remote"
    # mode == "auto": folosește LAN dacă e accesibil, altfel trece automat pe distanță
    if _lan_reachable_cached(lan_ip, lan_port):
        return lan_ip, lan_port, "lan"
    return rem_host, rem_port, "remote"


def build_rtsp(cam, sub=False):
    user = urllib.parse.quote(cam.get("user", ""), safe="")
    pw = urllib.parse.quote(cam.get("pass", ""), safe="")
    auth = f"{user}:{pw}@" if user else ""
    ip, port, _via = resolve_endpoint(cam)
    path = cam.get("sub_path" if sub else "main_path") or ("/stream2" if sub else "/stream1")
    if not path.startswith("/"):
        path = "/" + path
    return f"rtsp://{auth}{ip}:{port}{path}"


def local_subnet():
    """Detectează automat subrețeaua activă LAN/Wi-Fi folosind `ip route` / `ip addr`."""
    try:
        r = subprocess.run(["ip", "-4", "route", "get", "1.1.1.1"], capture_output=True, text=True, timeout=2)
        m_src = re.search(r"\bsrc\s+(\d+\.\d+\.\d+\.\d+)", r.stdout or "")
        if m_src:
            self_ip = m_src.group(1)
            ra = subprocess.run(["ip", "-4", "-o", "addr", "show", "scope", "global"], capture_output=True, text=True, timeout=2)
            for line in (ra.stdout or "").splitlines():
                m_cidr = re.search(rf"\binet\s+({re.escape(self_ip)}/(\d+))", line)
                if m_cidr:
                    prefix = max(int(m_cidr.group(2)), 24)
                    net = ipaddress.ip_network(f"{self_ip}/{prefix}", strict=False)
                    return str(net), self_ip
            return str(ipaddress.ip_network(f"{self_ip}/24", strict=False)), self_ip
    except Exception:
        pass

    try:
        ra = subprocess.run(["ip", "-4", "-o", "addr", "show", "scope", "global"], capture_output=True, text=True, timeout=2)
        for line in (ra.stdout or "").splitlines():
            if any(skip in line for skip in ("docker", "virbr", "veth", "tun", "wg")):
                continue
            m_cidr = re.search(r"\binet\s+(\d+\.\d+\.\d+\.\d+)/(\d+)", line)
            if m_cidr:
                self_ip = m_cidr.group(1)
                prefix = max(int(m_cidr.group(2)), 24)
                net = ipaddress.ip_network(f"{self_ip}/{prefix}", strict=False)
                return str(net), self_ip
    except Exception:
        pass

    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    try:
        s.connect(("8.8.8.8", 80))
        lip = s.getsockname()[0]
        return str(ipaddress.ip_network(f"{lip}/24", strict=False)), lip
    except Exception:
        return "192.168.1.0/24", "192.168.1.1"
    finally:
        s.close()


def ws_discovery_details():
    found = {}
    msg = (
        '<?xml version="1.0" encoding="utf-8"?>'
        '<Envelope xmlns:tds="http://www.onvif.org/ver10/device/wsdl" xmlns="http://www.w3.org/2003/05/soap-envelope">'
        '<Header><MessageID xmlns="http://schemas.xmlsoap.org/ws/2004/08/addressing">uuid:' + secrets.token_hex(8) + '</MessageID>'
        '<To xmlns="http://schemas.xmlsoap.org/ws/2004/08/addressing">urn:schemas-xmlsoap-org:ws:2005:04:discovery</To>'
        '<Action xmlns="http://schemas.xmlsoap.org/ws/2004/08/addressing">http://schemas.xmlsoap.org/ws/2005/04/discovery/Probe</Action></Header>'
        '<Body><Probe xmlns="http://schemas.xmlsoap.org/ws/2005/04/discovery">'
        '<Types>tds:Device</Types></Probe></Body></Envelope>'
    ).encode("utf-8")
    try:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        sock.settimeout(1.0)
        sock.sendto(msg, ("239.255.255.250", 3702))
        t_end = time.time() + 1.4
        while time.time() < t_end:
            try:
                raw, addr = sock.recvfrom(8192)
                ip = addr[0]
                text = raw.decode("utf-8", errors="ignore")
                xaddrs = []
                m = re.search(r"<[^:>]*:?XAddrs[^>]*>([^<]+)</", text)
                if m:
                    xaddrs = [u.strip() for u in m.group(1).split() if u.strip().startswith("http")]
                found.setdefault(ip, {"xaddrs": []})
                for u in xaddrs:
                    if u not in found[ip]["xaddrs"]:
                        found[ip]["xaddrs"].append(u)
            except socket.timeout:
                break
        sock.close()
    except Exception:
        pass
    return found


def ws_discovery_ips():
    return set(ws_discovery_details().keys())


def looks_like_cam_http(ip, port):
    try:
        req = urllib.request.Request(f"http://{ip}:{port}/", method="GET")
        with urllib.request.urlopen(req, timeout=1.0) as r:
            body = r.read(4096).decode("utf-8", errors="ignore").lower()
            hdrs = str(r.headers).lower()
            sig = body + " " + hdrs
            return any(k in sig for k in (
                "netsurveillance", "xmeye", "dvr", "nvr", "ipcam", "onvif",
                "hikvision", "dahua", "ddm", "webclient", "ocx", "camera", "hik", "jovision", "tvt"
            ))
    except urllib.error.HTTPError as e:
        if e.code in (401, 403):
            hdrs = str(e.headers).lower()
            return any(k in hdrs for k in ("camera", "dvr", "nvr", "hik", "dahua", "uc-httpd", "goahead", "boa", "lighttpd", "mini_httpd"))
    except Exception:
        pass
    return False


def nmap_alive_ips(net_str):
    alive = set()
    if not shutil.which("nmap"):
        return alive
    try:
        r = subprocess.run(["nmap", "-sn", "-n", "--max-retries", "1", "--host-timeout", "500ms", net_str],
                           capture_output=True, text=True, timeout=8)
        for line in (r.stdout or "").splitlines():
            m = re.search(r"Nmap scan report for (\d+\.\d+\.\d+\.\d+)", line)
            if m:
                alive.add(m.group(1))
    except Exception:
        pass
    return alive


def scan_lan():
    def log_err(msg):
        sys.stderr.write(msg + "\n")
        sys.stderr.flush()

    net_str, self_ip = local_subnet()
    ddm_ports = (554, 80, 8000, 8080, 8899, 37777, 34567, 8554, 5000, 2020)
    log_err(f"🔎 Subrețea activă detectată: {net_str} (IP local: {self_ip})")
    log_err("📡 Caut automat DVR-uri DDM's / camere ONVIF (WS-Discovery + LAN)...")
    onvif_map = ws_discovery_details()
    onvif_ips = set(onvif_map.keys())
    alive_ips = nmap_alive_ips(net_str)

    hosts = [str(ip) for ip in ipaddress.ip_network(net_str, strict=False).hosts() if str(ip) != self_ip]
    log_err(f"🔌 Scanez porturile DDM's/DVR (554, 80, 8000, 8080, 8899, 37777, 34567, 8554) pe {len(hosts)} adrese...")
    results = {}

    def check_host(ip):
        open_ports = []
        for p in ddm_ports:
            if tcp_open(ip, p, timeout=0.22):
                open_ports.append(p)
        if open_ports or ip in onvif_ips or ip in alive_ips:
            return ip, open_ports, (ip in onvif_ips), onvif_map.get(ip, {}).get("xaddrs", [])
        return None

    done_cnt = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=64) as ex:
        for res in ex.map(check_host, hosts):
            done_cnt += 1
            if done_cnt % 64 == 0 or done_cnt == len(hosts):
                log_err(f"   ... progres scanare: {done_cnt}/{len(hosts)} gazde verificate")
            if res:
                ip, ports, is_onvif, xaddrs = res
                is_cam = bool(set(ports) & {554, 8554, 8000, 8899, 37777, 34567, 5000, 2020}) or is_onvif
                if not is_cam and (80 in ports or 8080 in ports):
                    for hp in (80, 8080):
                        if hp in ports and looks_like_cam_http(ip, hp):
                            is_cam = True
                            break
                results[ip] = {
                    "ip": ip,
                    "ports": ports,
                    "onvif": is_onvif,
                    "xaddrs": xaddrs,
                    "is_cam": is_cam,
                }

    items = sorted(
        results.values(),
        key=lambda x: (
            0 if x["is_cam"] else (1 if x["ports"] else 2),
            tuple(int(o) for o in x["ip"].split(".")),
        ),
    )
    cam_count = sum(1 for x in items if x["is_cam"])
    log_err(f"✅ Scanare finalizată: {len(items)} dispozitive active ({cam_count} camere / DVR-uri DDM's detectate).")
    return items


def onvif_discover_streams(ip, ports, xaddrs=None, user="", pw=""):
    """Interoghează ONVIF GetProfiles + GetStreamUri pentru a obține automat toate canalele DVR/cameră."""
    candidate_urls = []
    for u in (xaddrs or []):
        parsed = urllib.parse.urlparse(u)
        if parsed.scheme in ("http", "https") and parsed.netloc:
            candidate_urls.append(f"{parsed.scheme}://{parsed.netloc}/onvif/media_service")
            candidate_urls.append(u)
    for p in (8899, 80, 8000, 8080, 2020, 5000):
        if p in (ports or []) or p == 8899:
            candidate_urls.append(f"http://{ip}:{p}/onvif/media_service")
            candidate_urls.append(f"http://{ip}:{p}/onvif/Media")

    seen = set()
    uniq_urls = []
    for u in candidate_urls:
        if u not in seen:
            seen.add(u)
            uniq_urls.append(u)

    def soap_post(url, body_xml):
        sec = wsse_header(user, pw) if user else ""
        env = (
            '<?xml version="1.0" encoding="utf-8"?>'
            '<s:Envelope xmlns:s="http://www.w3.org/2003/05/soap-envelope">'
            f'<s:Header>{sec}</s:Header><s:Body>{body_xml}</s:Body></s:Envelope>'
        ).encode("utf-8")
        req = urllib.request.Request(url, data=env, headers={"Content-Type": "application/soap+xml; charset=utf-8"}, method="POST")
        try:
            with urllib.request.urlopen(req, timeout=2.0) as r:
                return 200, r.read().decode("utf-8", errors="ignore")
        except urllib.error.HTTPError as e:
            return e.code, ""
        except Exception:
            return 0, ""

    profiles_body = '<GetProfiles xmlns="http://www.onvif.org/ver10/media/wsdl"/>'
    auth_needed = False
    for url in uniq_urls:
        code, resp = soap_post(url, profiles_body)
        if code == 401:
            auth_needed = True
            continue
        if code != 200 or not resp:
            continue
        tokens = re.findall(r'<[^:>]*:?Profiles[^>]*\btoken="([^"]+)"', resp)
        if not tokens:
            continue
        parsed_u = urllib.parse.urlparse(url)
        onvif_port = parsed_u.port or (443 if parsed_u.scheme == "https" else 80)
        channels = []
        uris = []
        for tok in tokens[:32]:
            uri_body = (
                '<GetStreamUri xmlns="http://www.onvif.org/ver10/media/wsdl">'
                '<StreamSetup><Stream xmlns="http://www.onvif.org/ver10/schema">RTP-Unicast</Stream>'
                '<Transport xmlns="http://www.onvif.org/ver10/schema"><Protocol>RTSP</Protocol></Transport></StreamSetup>'
                f'<ProfileToken>{tok}</ProfileToken></GetStreamUri>'
            )
            c2, r2 = soap_post(url, uri_body)
            if c2 == 200:
                m_uri = re.search(r'<[^:>]*:?Uri[^>]*>([^<]+)</', r2)
                if m_uri:
                    uris.append((tok, html.unescape(m_uri.group(1).strip())))
        if uris:
            # Grupează perechile Main (subtype=0) și Sub (subtype=1) per canal DVR
            grouped = {}
            order = []
            for idx, (tok, u_str) in enumerate(uris, 1):
                pu = urllib.parse.urlparse(u_str)
                rport = pu.port or 554
                rpath = pu.path + (f"?{pu.query}" if pu.query else "")
                m_ch = re.search(r'(?:channel=|Channels/)(\d+)', rpath)
                m_sub = re.search(r'subtype=(\d+)|Channels/\d+0([12])', rpath)
                if m_ch:
                    ch_key = m_ch.group(1)
                    if ch_key not in grouped:
                        grouped[ch_key] = {"rp": rport, "op": onvif_port, "main": rpath, "sub": rpath, "label": f"Canal {ch_key}"}
                        order.append(ch_key)
                    if m_sub and (m_sub.group(1) == "1" or m_sub.group(2) == "2"):
                        grouped[ch_key]["sub"] = rpath
                    else:
                        grouped[ch_key]["main"] = rpath
                else:
                    ch_key = f"tok_{idx}_{tok}"
                    grouped[ch_key] = {"rp": rport, "op": onvif_port, "main": rpath, "sub": rpath, "label": f"Canal {idx}"}
                    order.append(ch_key)
            for k in order:
                g = grouped[k]
                channels.append((g["rp"], g["op"], g["main"], g["sub"], g["label"]))
            return channels, False
    return [], auth_needed


def ffprobe_ok(url, timeout=2.2):
    try:
        r = subprocess.run(
            ["ffprobe", "-v", "error", "-rtsp_transport", "tcp", "-show_entries", "stream=width,height", "-of", "json", url],
            capture_output=True, text=True, timeout=timeout,
        )
        if r.returncode == 0 and '"width"' in r.stdout:
            return "ok"
        err = (r.stderr or "").lower()
        if "401" in err or "unauthorized" in err:
            return "auth"
    except Exception:
        pass
    return "fail"


def discover_dvr_channels(ip, ports, xaddrs=None, creds=None):
    """Detectează automat toate canalele unui DVR DDM's sau cameră IP fără input manual."""
    rtsp_port = 554 if 554 in (ports or []) else (8554 if 8554 in (ports or []) else 554)
    onvif_port = next((p for p in (8899, 8080, 8000, 80, 2020, 5000) if p in (ports or [])), 8899)

    if creds is None:
        # Încearcă fără parolă, apoi parolele din camerele existente, apoi implicite DDM's/XMEye/Dahua
        cred_list = [("", ""), ("admin", ""), ("admin", "admin"), ("admin", "123456"), ("admin", "12345")]
        seen_c = set(cred_list)
        for existing in load_cams():
            pair = (existing.get("user", ""), existing.get("pass", ""))
            if pair not in seen_c:
                seen_c.add(pair)
                cred_list.insert(0, pair)
    else:
        cred_list = creds

    saw_auth = False

    # 1. ONVIF automat (cea mai sigură metodă pentru DVR/camere DDM's)
    for user, pw in cred_list:
        onvif_ch, auth_req = onvif_discover_streams(ip, ports, xaddrs=xaddrs, user=user, pw=pw)
        if auth_req:
            saw_auth = True
        if onvif_ch:
            out = []
            # Păstrează canale distincte (multe DVR-uri dau profil 0=main, 1=sub sau 1..N)
            used_paths = set()
            for rp, op, mp, sp, label in onvif_ch:
                if mp in used_paths:
                    continue
                used_paths.add(mp)
                out.append({
                    "name": f"DDMs {ip.split('.')[-1]} • {label}" if len(onvif_ch) > 1 else f"DDMs {ip}",
                    "ip": ip, "rtsp_port": rp, "onvif_port": op,
                    "user": user, "pass": pw, "main_path": mp, "sub_path": sp,
                })
            return out, False

    # 2. Scanare multi-canal RTSP (XMeye/DDM's 34567, Dahua 37777, Hikvision 8000, generic)
    if not (set(ports or []) & {554, 8554, 34567, 37777, 8000, 8899}):
        return [], saw_auth

    templates = [
        # (main_fmt, sub_fmt, ch_start)
        ("/user={u}&password={p}&channel={ch}&stream=0.sdp", "/user={u}&password={p}&channel={ch}&stream=1.sdp", 1),
        ("/cam/realmonitor?channel={ch}&subtype=0", "/cam/realmonitor?channel={ch}&subtype=1", 1),
        ("/Streaming/Channels/{ch}01", "/Streaming/Channels/{ch}02", 1),
        ("/live/ch{ch0}", "/live/ch{ch0}", 0),
        ("/stream{ch}", "/stream{ch2}", 1),
        ("/ch{ch0}_0.h264", "/ch{ch0}_1.h264", 0),
        ("/h264Preview_{ch:02d}_main", "/h264Preview_{ch:02d}_sub", 1),
        ("/{ch}1", "/{ch}2", 1),
    ]

    for user, pw in cred_list:
        auth = f"{urllib.parse.quote(user, safe='')}:{urllib.parse.quote(pw, safe='')}@" if user else ""
        matched_tpl = None
        for main_f, sub_f, start_idx in templates:
            mp1 = main_f.format(ch=1, ch0=start_idx, ch2=2, u=urllib.parse.quote(user, safe=""), p=urllib.parse.quote(pw, safe=""))
            url1 = f"rtsp://{auth}{ip}:{rtsp_port}{mp1}"
            st = ffprobe_ok(url1, timeout=2.0)
            if st == "auth":
                saw_auth = True
            elif st == "ok":
                matched_tpl = (main_f, sub_f, start_idx)
                break

        if matched_tpl:
            main_f, sub_f, start_idx = matched_tpl
            found_cams = []
            # Probează canalele 1..16 (cu oprire după 2 canale lipsă consecutive)
            misses = 0
            for ch in range(1, 17):
                idx0 = (ch - 1) if start_idx == 0 else ch
                mp = main_f.format(ch=ch, ch0=idx0, ch2=ch * 2, u=urllib.parse.quote(user, safe=""), p=urllib.parse.quote(pw, safe=""))
                sp = sub_f.format(ch=ch, ch0=idx0, ch2=ch * 2, u=urllib.parse.quote(user, safe=""), p=urllib.parse.quote(pw, safe=""))
                if ch == 1 or ffprobe_ok(f"rtsp://{auth}{ip}:{rtsp_port}{mp}", timeout=1.8) == "ok":
                    misses = 0
                    found_cams.append({
                        "name": f"DDMs {ip.split('.')[-1]} • Canal {ch}",
                        "ip": ip, "rtsp_port": rtsp_port, "onvif_port": onvif_port,
                        "user": user, "pass": pw, "main_path": mp, "sub_path": sp,
                    })
                else:
                    misses += 1
                    if misses >= 2:
                        break
            if len(found_cams) == 1:
                found_cams[0]["name"] = f"DDMs {ip}"
            return found_cams, False

    return [], saw_auth


def auto_scan_and_save(custom_creds=None):
    items = scan_lan()
    cam_hosts = [x for x in items if x.get("is_cam")]
    cams = load_cams()
    existing_keys = {(c.get("ip"), int(c.get("rtsp_port") or 554), c.get("main_path")) for c in cams}
    added = []
    auth_required = []

    for h in cam_hosts:
        ip = h["ip"]
        ports = h.get("ports", [])
        xaddrs = h.get("xaddrs", [])
        sys.stderr.write(f"🔍 Detectez automat canalele DDM's/DVR pe {ip}...\n")
        sys.stderr.flush()
        discovered, auth_req = discover_dvr_channels(ip, ports, xaddrs=xaddrs, creds=custom_creds)
        if discovered:
            for c in discovered:
                key = (c["ip"], int(c["rtsp_port"]), c["main_path"])
                if key not in existing_keys:
                    cams.append(c)
                    existing_keys.add(key)
                    added.append(c)
                elif custom_creds:
                    for ex in cams:
                        if (ex.get("ip"), int(ex.get("rtsp_port") or 554), ex.get("main_path")) == key:
                            ex["user"] = c["user"]
                            ex["pass"] = c["pass"]
        elif auth_req:
            auth_required.append({"ip": ip, "ports": ports, "xaddrs": xaddrs})

    if added or custom_creds:
        save_cams(cams)

    return {
        "devices": items,
        "cam_hosts": cam_hosts,
        "added": added,
        "total_saved": len(cams),
        "auth_required": auth_required,
    }


def probe_rtsp_paths(ip, port, user, pw):
    candidates = [
        ("/stream1", "/stream2"),
        ("/live/ch0", "/live/ch1"),
        ("/Streaming/Channels/101", "/Streaming/Channels/102"),
        ("/cam/realmonitor?channel=1&subtype=0", "/cam/realmonitor?channel=1&subtype=1"),
        ("/h264Preview_01_main", "/h264Preview_01_sub"),
        ("/ch0_0.h264", "/ch0_1.h264"),
        ("/11", "/12"),
        ("/main", "/sub"),
    ]
    auth = f"{urllib.parse.quote(user, safe='')}:{urllib.parse.quote(pw, safe='')}@" if user else ""
    for main_p, sub_p in candidates:
        url = f"rtsp://{auth}{ip}:{port}{main_p}"
        if ffprobe_ok(url, timeout=3.0) == "ok":
            return main_p, sub_p
    return "/stream1", "/stream2"


def _read_json(path, default):
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f)
    except Exception:
        return default


def _write_json(path, obj):
    try:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w", encoding="utf-8") as f:
            json.dump(obj, f, indent=2, ensure_ascii=False)
    except OSError:
        pass


def cam_channel_num(cam):
    mp = str(cam.get("main_path", ""))
    m = re.search(r"channel=(\d+)|Channels/(\d+?)0[12]", mp)
    if m:
        return int(m.group(1) or m.group(2))
    return 1


def _http_opener(ip, user, pw):
    mgr = urllib.request.HTTPPasswordMgrWithDefaultRealm()
    mgr.add_password(None, f"http://{ip}", user or "", pw or "")
    return urllib.request.build_opener(
        urllib.request.HTTPDigestAuthHandler(mgr),
        urllib.request.HTTPBasicAuthHandler(mgr),
    )


def get_audio_cache():
    return _read_json(AUDIO_CACHE_FILE, {})


def is_audio_allowed(cam):
    """Regulă explicită: doar camerele de afară (192.168.1.137 / audio=True) au microfon.
    Camerele din magazin (192.168.1.108) NU au sunet."""
    if not isinstance(cam, dict):
        return False
    if "audio" in cam:
        return bool(cam.get("audio"))
    ip = str(cam.get("ip", ""))
    if ip == "192.168.1.108":
        return False
    if ip == "192.168.1.137":
        return True
    return False


def has_cam_signal(cam):
    if not isinstance(cam, dict):
        return False
    if "has_signal" in cam:
        return bool(cam.get("has_signal"))
    return "fără semnal" not in str(cam.get("name", "")).lower()


def probe_camera_audio(cam, force=False):
    key = f"{cam.get('ip')}:{cam.get('rtsp_port', 554)}{cam.get('main_path', '')}"
    if not is_audio_allowed(cam):
        return {"has_audio": False, "codec": "magazin-fara-mic", "sample_rate": "", "ts": int(time.time())}
    with _AUDIO_CACHE_LOCK:
        cache = get_audio_cache()
        if not force and key in cache and (time.time() - cache[key].get("ts", 0)) < 86400:
            return cache[key]
    url = build_rtsp(cam, sub=False)
    info = {"has_audio": False, "codec": "", "sample_rate": "", "ts": int(time.time())}
    try:
        r = subprocess.run(
            ["ffprobe", "-v", "error", "-rtsp_transport", "tcp", "-select_streams", "a:0",
             "-show_entries", "stream=codec_name,sample_rate,channels", "-of", "json", url],
            capture_output=True, text=True, timeout=3.5,
        )
        if r.returncode == 0:
            data = json.loads(r.stdout or "{}")
            streams = data.get("streams") or []
            if streams:
                s = streams[0]
                info["has_audio"] = True
                info["codec"] = s.get("codec_name", "audio")
                info["sample_rate"] = str(s.get("sample_rate", ""))
    except Exception:
        pass
    with _AUDIO_CACHE_LOCK:
        cache = get_audio_cache()
        cache[key] = info
        _write_json(AUDIO_CACHE_FILE, cache)
    return info


def scan_all_audio(force=True):
    cams = load_cams()
    out = []
    def worker(c):
        if not tcp_open(c["ip"], c.get("rtsp_port", 554), timeout=0.35):
            return c["name"], False, "offline"
        inf = probe_camera_audio(c, force=force)
        return c["name"], inf["has_audio"], inf.get("codec", "")
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as ex:
        for res in ex.map(worker, cams):
            out.append(res)
    return out


def get_dvr_storage(cam, force=False):
    ip = cam["ip"]
    cache = _read_json(DVR_CACHE_FILE, {})
    if not force and ip in cache and (time.time() - cache[ip].get("ts", 0)) < 25:
        return cache[ip]

    info = {"ip": ip, "ok": False, "model": "", "total_gb": 0.0, "used_gb": 0.0, "free_gb": 0.0,
            "pct_used": 0.0, "state": "Necunoscut", "partitions": 0, "ts": int(time.time())}
    opener = _http_opener(ip, cam.get("user", "admin"), cam.get("pass", ""))
    try:
        sys_txt = opener.open(f"http://{ip}/cgi-bin/magicBox.cgi?action=getSystemInfo", timeout=1.5).read().decode("utf-8", "ignore")
        m_mod = re.search(r"updateSerial=([^\r\n]+)", sys_txt)
        if m_mod:
            info["model"] = m_mod.group(1).strip()
    except Exception:
        pass

    try:
        st_txt = opener.open(f"http://{ip}/cgi-bin/storageDevice.cgi?action=getDeviceAllInfo", timeout=1.8).read().decode("utf-8", "ignore")
        totals = [float(x) for x in re.findall(r"\.TotalBytes=([0-9.]+)", st_txt)]
        useds = [float(x) for x in re.findall(r"\.UsedBytes=([0-9.]+)", st_txt)]
        errs = re.findall(r"\.IsError=([^\r\n]+)", st_txt)
        m_state = re.search(r"\.State=([^\r\n]+)", st_txt)
        if totals:
            tot_b = sum(totals)
            use_b = sum(useds) if len(useds) == len(totals) else tot_b
            free_b = max(0.0, tot_b - use_b)
            info["ok"] = True
            info["total_gb"] = round(tot_b / (1000**3), 1)
            info["used_gb"] = round(use_b / (1000**3), 1)
            info["free_gb"] = round(free_b / (1000**3), 1)
            info["pct_used"] = round(100.0 * use_b / tot_b, 1) if tot_b > 0 else 0.0
            info["partitions"] = len(totals)
            has_err = any(e.strip().lower() == "true" for e in errs)
            st_raw = m_state.group(1).strip() if m_state else "OK"
            if has_err:
                info["state"] = "⚠️ Eroare HDD DVR"
            elif info["pct_used"] >= 99.5:
                info["state"] = f"🟢 {st_raw} • Scriere continuă (Buclă)"
            else:
                info["state"] = f"🟢 {st_raw} • Normal"
    except Exception:
        pass

    cache[ip] = info
    _write_json(DVR_CACHE_FILE, cache)
    return info


def get_local_ssd_storage():
    st = shutil.disk_usage(VID_DIR if os.path.exists(VID_DIR) else os.path.expanduser("~"))
    rec_bytes = 0
    rec_count = 0
    for rdir, _ds, fns in os.walk(VID_DIR):
        for fn in fns:
            if fn.lower().endswith((".mp4", ".mkv")):
                try:
                    rec_bytes += os.path.getsize(os.path.join(rdir, fn))
                    rec_count += 1
                except OSError:
                    pass
    return {
        "total_tb": round(st.total / (1000**4), 2),
        "used_tb": round(st.used / (1000**4), 2),
        "free_tb": round(st.free / (1000**4), 2),
        "free_gb": round(st.free / (1000**3), 1),
        "pct_used": round(100.0 * st.used / max(1, st.total), 1),
        "rec_mb": round(rec_bytes / (1024**2), 1),
        "rec_count": rec_count,
    }


def unlim_rec_file(idx):
    return os.path.join(STATE_DIR, f"rec_{idx}.json")


def unlim_status(idx):
    p = unlim_rec_file(idx)
    st = _read_json(p, None)
    if not st:
        return None
    pid = int(st.get("pid", 0))
    alive = False
    if pid > 0:
        try:
            os.kill(pid, 0)
            alive = True
        except OSError:
            alive = False
    if not alive:
        return None
    fpath = st.get("file", "")
    sz_mb = round(os.path.getsize(fpath) / (1024**2), 1) if os.path.exists(fpath) else 0.0
    elapsed = max(0, int(time.time() - st.get("started_ts", time.time())))
    max_sec = int(st.get("max_seconds") or 0)
    st["active"] = True
    st["size_mb"] = sz_mb
    st["elapsed"] = elapsed
    h, rem = divmod(elapsed, 3600)
    m, s = divmod(rem, 60)
    st["elapsed_str"] = f"{h:02d}:{m:02d}:{s:02d}"
    if max_sec > 0:
        rem_sec = max(0, max_sec - elapsed)
        rh, rrem = divmod(rem_sec, 3600)
        rm, rs = divmod(rrem, 60)
        mh, mrem = divmod(max_sec, 3600)
        mm, ms = divmod(mrem, 60)
        st["max_str"] = f"{mh:02d}:{mm:02d}:{ms:02d}"
        st["remaining_str"] = f"{rh:02d}:{rm:02d}:{rs:02d}"
    return st


def unlim_start(idx, cam, max_seconds=0):
    cur = unlim_status(idx)
    if cur:
        return cur
    max_seconds = max(0, min(86400, int(max_seconds or 0)))
    url = build_rtsp(cam, sub=False)
    safe_name = re.sub(r"[^A-Za-z0-9_-]+", "_", cam["name"])
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    os.makedirs(VID_UNLIM_DIR, exist_ok=True)
    tag = f"_{max_seconds // 3600}h" if max_seconds >= 3600 and max_seconds % 3600 == 0 else (f"_{max_seconds // 60}m" if max_seconds > 0 else "")
    out = os.path.join(VID_UNLIM_DIR, f"{safe_name}_{ts}{tag}.mp4")
    cmd = [
        "ffmpeg", "-nostdin", "-y", "-rtsp_transport", "tcp", "-i", url,
        "-c:v", "copy",
    ]
    if is_audio_allowed(cam):
        cmd.extend(["-af", "volume=3.2,acompressor=threshold=-20dB:ratio=4:attack=5:release=100",
                    "-c:a", "aac", "-ar", "16000", "-ac", "1"])
    else:
        cmd.append("-an")
    cmd.extend(["-movflags", "+frag_keyframe+empty_moov+default_base_moof"])
    if max_seconds > 0:
        cmd.extend(["-t", str(max_seconds)])
    cmd.append(out)
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    info = {
        "pid": proc.pid,
        "file": out,
        "started_ts": int(time.time()),
        "max_seconds": max_seconds,
        "cam_name": cam["name"],
    }
    _write_json(unlim_rec_file(idx), info)
    return info


def unlim_stop(idx):
    st = unlim_status(idx)
    p = unlim_rec_file(idx)
    if not st:
        if os.path.exists(p):
            os.remove(p)
        return None
    pid = int(st["pid"])
    try:
        os.kill(pid, signal.SIGINT)
        for _ in range(30):
            time.sleep(0.1)
            try:
                os.kill(pid, 0)
            except OSError:
                break
        else:
            os.kill(pid, signal.SIGTERM)
    except OSError:
        pass
    fpath = st.get("file", "")
    sz_mb = round(os.path.getsize(fpath) / (1024**2), 1) if os.path.exists(fpath) else 0.0
    st["size_mb"] = sz_mb
    if os.path.exists(p):
        os.remove(p)
    return st


def list_local_recordings():
    rows = []
    for rdir, _ds, fns in os.walk(VID_DIR):
        for fn in fns:
            if not fn.lower().endswith((".mp4", ".mkv")):
                continue
            fp = os.path.join(rdir, fn)
            try:
                st = os.stat(fp)
            except OSError:
                continue
            rel = os.path.relpath(rdir, VID_DIR)
            tag = "Local" if rel == "." else rel
            rows.append((st.st_mtime, tag, fn, st.st_size, fp))
    rows.sort(reverse=True)
    for mtime, tag, fn, sz, fp in rows:
        dt = time.strftime("%Y-%m-%d %H:%M", time.localtime(mtime))
        sz_str = f"{sz/(1024**3):.2f} GB" if sz >= 1024**3 else f"{sz/(1024**2):.1f} MB"
        print(f"[{tag:<9}] {dt} │ {sz_str:>9} │ {fn}\t{fp}")


def search_dvr_recordings(cam, date_str=None):
    date_str = date_str or time.strftime("%Y-%m-%d")
    ip, user, pw = cam["ip"], cam.get("user", "admin"), cam.get("pass", "")
    ch = cam_channel_num(cam)
    opener = _http_opener(ip, user, pw)
    try:
        obj_resp = opener.open(f"http://{ip}/cgi-bin/mediaFileFind.cgi?action=factory.create", timeout=2.5).read().decode("utf-8", "ignore")
        if "result=" not in obj_resp:
            return []
        obj_id = obj_resp.strip().split("=", 1)[1].strip()
        q = urllib.parse.urlencode({
            "action": "findFile",
            "object": obj_id,
            "condition.Channel": str(ch),
            "condition.StartTime": f"{date_str} 00:00:00",
            "condition.EndTime": f"{date_str} 23:59:59",
        }, quote_via=urllib.parse.quote)
        opener.open(f"http://{ip}/cgi-bin/mediaFileFind.cgi?{q}", timeout=3.5).read()
        items = []
        for _ in range(16):
            nxt = opener.open(f"http://{ip}/cgi-bin/mediaFileFind.cgi?action=findNextFile&object={obj_id}&count=64", timeout=3.5).read().decode("utf-8", "ignore")
            idxs = sorted(set(int(x) for x in re.findall(r"items\[(\d+)\]\.", nxt)))
            if not idxs:
                break
            for i in idxs:
                def gf(fld):
                    m = re.search(rf"items\[{i}\]\.{fld}=([^\r\n]+)", nxt)
                    return m.group(1).strip() if m else ""
                st_t = gf("StartTime")
                en_t = gf("EndTime")
                length = int(gf("Length") or 0)
                flags = gf("Flags\\[0\\]") or gf("Type") or "Timing"
                if st_t and en_t:
                    s_fmt = st_t.replace("-", "_").replace(" ", "_").replace(":", "_")
                    e_fmt = en_t.replace("-", "_").replace(" ", "_").replace(":", "_")
                    auth = f"{urllib.parse.quote(user, safe='')}:{urllib.parse.quote(pw, safe='')}@" if user else ""
                    rtsp_pb = f"rtsp://{auth}{ip}:{int(cam.get('rtsp_port') or 554)}/cam/playback?channel={ch}&starttime={s_fmt}&endtime={e_fmt}"
                    items.append({
                        "start": st_t,
                        "end": en_t,
                        "mb": round(length / (1024**2), 1),
                        "flags": flags,
                        "url": rtsp_pb,
                    })
            if len(idxs) < 64:
                break
        try:
            opener.open(f"http://{ip}/cgi-bin/mediaFileFind.cgi?action=destroy&object={obj_id}", timeout=1.5).read()
        except Exception:
            pass
        return items
    except Exception:
        return []


def send_mpv_ipc(idx, cmd_list):
    sock_p = f"/tmp/ryoku-cam-mpv-{idx}.sock"
    if not os.path.exists(sock_p):
        return False, "Fereastra live nu este deschisă pentru această cameră."
    try:
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(1.5)
        s.connect(sock_p)
        s.sendall((json.dumps({"command": cmd_list}) + "\n").encode("utf-8"))
        resp = s.recv(4096).decode("utf-8", "ignore")
        s.close()
        return True, resp
    except Exception as e:
        return False, str(e)


def list_tui(include_no_signal=False):
    cams = load_cams()
    if not cams:
        print("⚠️  Nicio cameră DDM's salvată încă. Alege „Scanare Automată”!")
        return
    for i, c in enumerate(cams, 1):
        sig = has_cam_signal(c)
        if not include_no_signal and not sig:
            continue
        online = tcp_open(c["ip"], c.get("rtsp_port", 554), timeout=0.25)
        if not online:
            st = "\033[31m[OFFLINE]\033[0m"
        elif not sig:
            st = "\033[33m[FĂRĂ SEMNAL]\033[0m"
        else:
            st = "\033[32m[ONLINE]\033[0m"
        if is_audio_allowed(c):
            mic = " 🎤 Audio ON"
        else:
            mic = " 🔇 Fără sunet"
        rec = " \033[31m[🔴 REC]\033[0m" if unlim_status(i) else ""
        print(f"{i:<2} │ {c['name']:<38} │ {c['ip']:<14} │ {st}{mic}{rec}")


def _render_live_preview_image(cam, idx1):
    """Captează rapid un cadru LIVE HD (Main Stream 1280x720) și îl randează clar în preview-ul fzf."""
    if not shutil.which("chafa"):
        return False
    prev_path = f"/tmp/ryoku-cam-prev-hd-{idx1}.jpg"
    need_fetch = True
    try:
        if os.path.exists(prev_path) and (time.time() - os.path.getmtime(prev_path)) < 2.0 and os.path.getsize(prev_path) > 5000:
            need_fetch = False
    except OSError:
        need_fetch = True
    if need_fetch:
        fetched = False
        # 1. Calitate HD Cristal (Main Stream 1280x720 live din RTSP)
        url_hd = build_rtsp(cam, sub=False)
        tmp_p = f"{prev_path}.tmp.jpg"
        try:
            r_hd = subprocess.run(
                ["ffmpeg", "-nostdin", "-loglevel", "error", "-y",
                 "-rtsp_transport", "tcp", "-timeout", "4000000",
                 "-i", url_hd, "-frames:v", "1", "-update", "1", "-q:v", "2", tmp_p],
                stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=6.0,
            )
            if r_hd.returncode == 0 and os.path.exists(tmp_p) and os.path.getsize(tmp_p) > 5000:
                os.replace(tmp_p, prev_path)
                fetched = True
        except Exception:
            pass
        # 2. Fallback rapid CGI dacă RTSP HD a depășit timeout
        if not fetched:
            try:
                ip = cam["ip"]
                ch = cam_channel_num(cam)
                opener = _http_opener(ip, cam.get("user", "admin"), cam.get("pass", ""))
                raw = opener.open(f"http://{ip}/cgi-bin/snapshot.cgi?channel={ch}", timeout=2.5).read()
                if len(raw) > 500 and raw[:2] == b"\xff\xd8":
                    with open(tmp_p, "wb") as f:
                        f.write(raw)
                    os.replace(tmp_p, prev_path)
                    fetched = True
            except Exception:
                pass
    if not os.path.exists(prev_path) or os.path.getsize(prev_path) < 500:
        return False
    try:
        pcols = max(40, min(110, int(os.environ.get("FZF_PREVIEW_COLUMNS", "72")) - 2))
        plines = max(12, min(18, int(int(os.environ.get("FZF_PREVIEW_LINES", "40")) * 0.44)))
        in_kitty = bool(os.environ.get("KITTY_WINDOW_ID")) or os.environ.get("TERM") == "xterm-kitty"
        if in_kitty:
            cmd = [
                "chafa", "--probe=off", "--animate=off", "--format=kitty",
                "--passthrough=auto" if os.environ.get("TMUX") else "--passthrough=none",
                f"--size={pcols}x{plines}", prev_path,
            ]
        else:
            cmd = [
                "chafa", "--probe=off", "--animate=off", "--format=symbols",
                "--colors=full", "--color-space=din99d",
                "--symbols=block+border+space+quad",
                f"--size={pcols}x{plines}", prev_path,
            ]
        r = subprocess.run(cmd, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=2.5)
        if r.returncode == 0 and r.stdout:
            print(r.stdout.rstrip("\n"))
            # Pentru Kitty Graphics (1 singură linie de control), rezervăm explicit rândurile ca textul de jos să NU fie acoperit!
            if in_kitty:
                print("\n" * plines, end="")
            return True
    except Exception:
        pass
    return False


def preview_cam(cam_idx_or_line):
    cams = load_cams()
    idx = -1
    m = re.match(r"^\s*(\d+)", str(cam_idx_or_line))
    if m:
        idx = int(m.group(1)) - 1

    print("📹 RYOKU CAMERE • DVR/NVR DDM's PRO")
    print("────────────────────────────────────────────")
    dvr_ip_for_storage = None
    if 0 <= idx < len(cams):
        c = cams[idx]
        dvr_ip_for_storage = c
        online = tcp_open(c["ip"], c.get("rtsp_port", 554), timeout=0.3)
        sig = has_cam_signal(c)
        if online and sig:
            _render_live_preview_image(c, idx + 1)
            print("────────────────────────────────────────────")
        elif online and not sig:
            print("⚠️  Canal fără semnal video (niciun cablu/cameră conectată pe acest port).")
            print("────────────────────────────────────────────")
        allow_au = is_audio_allowed(c)
        au_txt = "🎤 Audio ON (Afară • Microfon activ)" if allow_au else "🔇 Fără sunet (Magazin • Fără microfon)"
        st_txt = "🟢 ONLINE (Live)" if (online and sig) else ("🟡 FĂRĂ SEMNAL" if online else "🔴 OFFLINE")
        print(f"📷 Cameră : {c['name']}")
        print(f"🌐 IP     : {c['ip']}:{c.get('rtsp_port', 554)} (ONVIF: {c.get('onvif_port', 80)})")
        print(f"⚡ Stare  : {st_txt}")
        print(f"🎤 Audio  : {au_txt}")
        print(f"🎞️  HD Main: {c.get('main_path', '/stream1')}")
        print(f"⚡ SD Sub : {c.get('sub_path', '/stream2')}")

        rec_st = unlim_status(idx + 1)
        if rec_st:
            print(f"🔴 REC Nelimitat: ACTIV ({rec_st['elapsed_str']} • {rec_st['size_mb']:.1f} MB)")

        if online and sig:
            url = build_rtsp(c, sub=False)
            try:
                r = subprocess.run(
                    ["ffprobe", "-v", "error", "-rtsp_transport", "tcp", "-select_streams", "v:0",
                     "-show_entries", "stream=width,height,r_frame_rate", "-of", "csv=p=0", url],
                    capture_output=True, text=True, timeout=2.2
                )
                if r.returncode == 0 and r.stdout.strip():
                    print(f"🖥️  Stream : {r.stdout.strip()}")
            except Exception:
                pass
    else:
        online_real = [c for c in cams if has_cam_signal(c)]
        print(f"Camere active cu imagine: {len(online_real)} / {len(cams)} canale")
        for i, c in enumerate(cams, 1):
            if dvr_ip_for_storage is None and "channel=" in c.get("main_path", ""):
                dvr_ip_for_storage = c
            if not has_cam_signal(c):
                continue
            on = "🟢" if tcp_open(c["ip"], c.get("rtsp_port", 554), 0.18) else "🔴"
            au_tag = " 🎤" if is_audio_allowed(c) else " 🔇"
            rec_tag = " 🔴REC" if unlim_status(i) else ""
            print(f"  {on} {c['name']}{au_tag}{rec_tag}")

    # Stocare HDD DVR/NVR
    if dvr_ip_for_storage:
        ds = get_dvr_storage(dvr_ip_for_storage, force=False)
        if ds.get("ok"):
            print("")
            print(f"🗄️  Stocare DVR/NVR ({ds['ip']} {ds.get('model','DDMs')}):")
            print(f"  • HDD Total : {ds['total_gb']:.1f} GB ({ds['partitions']} partiții)")
            print(f"  • Ocupat    : {ds['used_gb']:.1f} GB ({ds['pct_used']:.1f}%)")
            print(f"  • Liber     : {ds['free_gb']:.1f} GB")
            print(f"  • Status    : {ds['state']}")

    # Stocare SSD Local 4 TB
    loc = get_local_ssd_storage()
    print("")
    print(f"💽 Stocare SSD Local 4 TB ({VID_DIR}):")
    print(f"  • Liber SSD : {loc['free_tb']:.2f} TB ({loc['free_gb']:.0f} GB) din {loc['total_tb']:.2f} TB")
    print(f"  • Clipuri   : {loc['rec_count']} fișiere ({loc['rec_mb']:.1f} MB)")

    print("")
    print(f"📸 Capturi recente ({PIC_DIR}):")
    pics = sorted([f for f in os.listdir(PIC_DIR) if f.endswith(".jpg")], reverse=True)[:2] if os.path.isdir(PIC_DIR) else []
    for p in pics:
        print(f"  • {p}")
    if not pics:
        print("  (niciuna încă)")


def wsse_header(user, pw):
    nonce_raw = os.urandom(16)
    created = datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    digest = hashlib.sha1(nonce_raw + created.encode("utf-8") + pw.encode("utf-8")).digest()
    return (
        '<Security s:mustUnderstand="1" xmlns="http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-secext-1.0.xsd">'
        '<UsernameToken>'
        f'<Username>{user}</Username>'
        f'<Password Type="http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-username-token-profile-1.0#PasswordDigest">{base64.b64encode(digest).decode()}</Password>'
        f'<Nonce EncodingType="http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-base64-nonce">{base64.b64encode(nonce_raw).decode()}</Nonce>'
        f'<Created xmlns="http://docs.oasis-open.org/wss/2004/01/oasis-200401-wss-wssecurity-utility-1.0.xsd">{created}</Created>'
        '</UsernameToken></Security>'
    )


def onvif_call(cam, service_path, body_xml):
    ip = cam["ip"]
    port = int(cam.get("onvif_port") or 8899)
    user = cam.get("user") or ""
    pw = cam.get("pass") or ""
    sec = wsse_header(user, pw) if user else ""
    env = (
        '<?xml version="1.0" encoding="utf-8"?>'
        '<s:Envelope xmlns:s="http://www.w3.org/2003/05/soap-envelope">'
        f'<s:Header>{sec}</s:Header>'
        f'<s:Body>{body_xml}</s:Body>'
        '</s:Envelope>'
    ).encode("utf-8")
    for p_try in (port, 8899, 80, 8000, 8080):
        url = f"http://{ip}:{p_try}{service_path}"
        req = urllib.request.Request(url, data=env, headers={"Content-Type": "application/soap+xml; charset=utf-8"}, method="POST")
        try:
            with urllib.request.urlopen(req, timeout=2.5) as r:
                return True, r.read().decode("utf-8", errors="ignore")
        except Exception:
            continue
    return False, ""


def ptz_move(cam, pan=0.0, tilt=0.0, zoom=0.0, duration=0.45):
    body = (
        '<ContinuousMove xmlns="http://www.onvif.org/ver20/ptz/wsdl">'
        '<ProfileToken>Profile_1</ProfileToken>'
        '<Velocity>'
        f'<PanTilt x="{pan}" y="{tilt}" xmlns="http://www.onvif.org/ver10/schema"/>'
        f'<Zoom x="{zoom}" xmlns="http://www.onvif.org/ver10/schema"/>'
        '</Velocity></ContinuousMove>'
    )
    ok, _ = onvif_call(cam, "/onvif/ptz_service", body)
    if ok:
        time.sleep(duration)
        stop_body = '<Stop xmlns="http://www.onvif.org/ver20/ptz/wsdl"><ProfileToken>Profile_1</ProfileToken><PanTilt>true</PanTilt><Zoom>true</Zoom></Stop>'
        onvif_call(cam, "/onvif/ptz_service", stop_body)
    return ok


def ptz_preset(cam, preset_token, set_mode=False):
    tag = "SetPreset" if set_mode else "GotoPreset"
    body = f'<{tag} xmlns="http://www.onvif.org/ver20/ptz/wsdl"><ProfileToken>Profile_1</ProfileToken><PresetToken>{preset_token}</PresetToken></{tag}>'
    ok, _ = onvif_call(cam, "/onvif/ptz_service", body)
    return ok


def toggle_aux(cam, cmd_str):
    body = f'<SendAuxiliaryCommand xmlns="http://www.onvif.org/ver20/ptz/wsdl"><ProfileToken>Profile_1</ProfileToken><AuxiliaryData>{cmd_str}</AuxiliaryData></SendAuxiliaryCommand>'
    ok, _ = onvif_call(cam, "/onvif/ptz_service", body)
    return ok


def snapshot(cam):
    url = build_rtsp(cam, sub=False)
    safe_name = re.sub(r"[^A-Za-z0-9_-]+", "_", cam["name"])
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    out = os.path.join(PIC_DIR, f"{safe_name}_{ts}.jpg")
    r = subprocess.run(["ffmpeg", "-nostdin", "-y", "-rtsp_transport", "tcp", "-i", url, "-vframes", "1", "-q:v", "2", out],
                       stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=15)
    if r.returncode == 0 and os.path.exists(out):
        if shutil.which("notify-send"):
            subprocess.Popen(["notify-send", "📸 Captură DDM's", os.path.basename(out)])
        return out
    return ""


def record_video(cam, seconds=0, with_audio=True):
    url = build_rtsp(cam, sub=False)
    safe_name = re.sub(r"[^A-Za-z0-9_-]+", "_", cam["name"])
    ts = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    out = os.path.join(VID_DIR, f"{safe_name}_{ts}.mp4")
    seconds = max(0, min(86400, int(seconds or 0)))
    cmd = ["ffmpeg", "-y", "-rtsp_transport", "tcp", "-i", url, "-c:v", "copy"]
    if with_audio and is_audio_allowed(cam):
        cmd.extend(["-af", "volume=3.2,acompressor=threshold=-20dB:ratio=4:attack=5:release=100", "-c:a", "aac", "-ar", "16000", "-ac", "1"])
    else:
        cmd.append("-an")
    cmd.extend(["-movflags", "+frag_keyframe+empty_moov+default_base_moof"])
    if seconds > 0:
        cmd.extend(["-t", str(seconds)])
    cmd.append(out)
    dur_lbl = f"{seconds // 3600}h {(seconds % 3600) // 60}m" if seconds >= 3600 else (f"{seconds // 60}m {seconds % 60}s" if seconds > 0 else "nelimitat")
    print(f"🔴 Înregistrez ({dur_lbl}) în: {out}")
    print("   Apasă Q sau CTRL+C pentru a opri și salva curat înregistrarea.")
    subprocess.run(cmd)
    if os.path.exists(out):
        sz_mb = os.path.getsize(out) / (1024**2)
        print(f"✅ Salvat ({sz_mb:.1f} MB): {out}")


def motion_watch(cam):
    url = build_rtsp(cam, sub=True)
    safe_name = re.sub(r"[^A-Za-z0-9_-]+", "_", cam["name"])
    print(f"🚨 Monitorizez mișcarea pe {cam['name']}... (Apasă CTRL+C pentru oprire)")
    last_alert = 0
    proc = subprocess.Popen(
        ["ffmpeg", "-nostdin", "-rtsp_transport", "tcp", "-i", url, "-vf", "select='gt(scene,0.03)',showinfo", "-f", "null", "-"],
        stdin=subprocess.DEVNULL, stderr=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True
    )
    try:
        for line in proc.stderr:
            if "Parsed_showinfo" in line and (time.time() - last_alert) > 8:
                last_alert = time.time()
                ts = datetime.datetime.now().strftime("%H:%M:%S")
                print(f"⚠️ [{ts}] Mișcare detectată pe {cam['name']}! Salvez poză...")
                pic = snapshot(cam)
                if shutil.which("notify-send"):
                    subprocess.Popen(["notify-send", "-u", "critical", f"🚨 Mișcare detectată: {cam['name']}",
                                      f"Poză salvată: {os.path.basename(pic)}" if pic else "Alertă mișcare live!"])
    except KeyboardInterrupt:
        pass
    finally:
        proc.terminate()


def _make_label_yuv(text, width, height=22, bg_dark=24):
    """Creează un banner YUV420p (Y, U, V) cu numele camerei folosind Pillow."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFont
    img = Image.new("RGB", (width, height), (14, 18, 28))
    draw = ImageDraw.Draw(img)
    try:
        font = ImageFont.truetype("/usr/share/fonts/TTF/DejaVuSans-Bold.ttf", 13)
    except Exception:
        font = ImageFont.load_default()
    draw.text((8, 4), text[:42], fill=(230, 240, 255), font=font)
    ycbcr = np.asarray(img.convert("YCbCr"), dtype=np.uint8)
    y = ycbcr[:, :, 0]
    u = ycbcr[0::2, 0::2, 1]
    v = ycbcr[0::2, 0::2, 2]
    return y, u, v


def _make_placeholder_yuv(text, width, height):
    """Creează o celulă placeholder YUV420p cât timp fluxul RTSP se conectează."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFont
    img = Image.new("RGB", (width, height), (16, 20, 30))
    draw = ImageDraw.Draw(img)
    draw.rectangle([1, 1, width - 2, height - 2], outline=(46, 60, 88), width=1)
    try:
        font = ImageFont.truetype("/usr/share/fonts/TTF/DejaVuSans-Bold.ttf", 14)
    except Exception:
        font = ImageFont.load_default()
    draw.text((14, height // 2 - 10), f"⏳ Conectare: {text[:32]}", fill=(165, 200, 255), font=font)
    ycbcr = np.asarray(img.convert("YCbCr"), dtype=np.uint8)
    return (
        np.ascontiguousarray(ycbcr[:, :, 0]),
        np.ascontiguousarray(ycbcr[0::2, 0::2, 1]),
        np.ascontiguousarray(ycbcr[0::2, 0::2, 2]),
    )


def multi_grid(selected_indices=None):
    # Folosește vizualizatorul nativ Qt6 (grilă clicabilă cu TOATE camerele online + săgeți ‹ / › + mut magazin)
    viewer_bin = os.path.expanduser("~/.local/bin/ryoku-camere-viewer")
    if os.path.isfile(viewer_bin) and os.access(viewer_bin, os.X_OK):
        cmd = [viewer_bin, "--mode", "grid"]
        if selected_indices:
            cmd.extend(["--indices", ",".join(str(i) for i in selected_indices), "--all"])
        print("📺 Deschid grila interactivă Ryoku Camere (clic pe orice cameră → ecran mare cu ‹ / ›)...")
        subprocess.run(cmd)
        return

    all_cams = load_cams()
    if selected_indices:
        cams = [all_cams[i - 1] for i in selected_indices if 1 <= i <= len(all_cams)]
        cams = [c for c in cams if tcp_open(c["ip"], c.get("rtsp_port", 554), 0.35)]
    else:
        cams = [c for c in all_cams if has_cam_signal(c) and tcp_open(c["ip"], c.get("rtsp_port", 554), 0.35)]
    if not cams:
        print("❌ Nicio cameră online pentru Multi-Grid.")
        return

    n = len(cams)
    audio_af = "lavfi=[volume=3.2,acompressor=threshold=-20dB:ratio=4:attack=5:release=100]"
    if n == 1:
        u = build_rtsp(cams[0], sub=False)
        subprocess.run([
            "mpv", "--no-input-terminal", "--vo=gpu", "--hwdec=auto-safe",
            "--scale=ewa_lanczossharp", "--cscale=spline36", "--sharpen=0.55",
            "--video-aspect-override=16:9", "--demuxer-lavf-o=rtsp_transport=tcp",
            "--cache=no", "--demuxer-readahead-secs=0.25", "--untimed",
            "--audio=auto", "--volume-max=300", "--volume=190", f"--af={audio_af}",
            "--title=" + cams[0]["name"], u,
        ])
        return

    cols = 5 if n > 16 else (4 if n > 9 else (3 if n > 4 else 2))
    rows = (n + cols - 1) // cols
    cw, ch = (
        (576, 324) if n > 16 else
        ((640, 360) if n > 12 else
         ((640, 360) if n > 9 else
          ((800, 450) if n > 4 else (960, 540))))
    )
    cw -= cw % 2
    ch -= ch % 2
    W, H = cols * cw, rows * ch
    fps = 50
    has_vaapi = os.path.exists("/dev/dri/renderD128")

    # Alege prima cameră cu microfon activ din grilă pentru redarea audio live
    acache = get_audio_cache()
    audio_idx = 0
    for idx_c, cam_c in enumerate(cams):
        k_c = f"{cam_c.get('ip')}:{cam_c.get('rtsp_port', 554)}{cam_c.get('main_path', '')}"
        if acache.get(k_c, {}).get("has_audio"):
            audio_idx = idx_c
            break

    print(f"📺 Deschid Multi-Cameră Grid ({n} camere în grilă {cols}x{rows} • {W}x{H} @ {fps} FPS • VA-API={'ON' if has_vaapi else 'OFF'})...")
    print(f"🔊 Audio activ: {cams[audio_idx]['name']}  │  În fereastra mpv: [Q]/[ESC] închide")
    if n <= 9:
        print("🎛️  În terminal: [1..9] schimbă camera audio │ [M] Mute/Unmute │ [Q] Închide Grid")
    else:
        print("🎛️  În terminal: [1..9] primele 9 / [N] următoarea cameră audio │ [M] Mute │ [Q] Închide")

    import numpy as np
    frame_hdr = b"FRAME\n"
    hdr_len = len(frame_hdr)
    y_total = W * H
    uv_total = (W // 2) * (H // 2)
    canvas_buf = bytearray(hdr_len + y_total + 2 * uv_total)
    canvas_buf[:hdr_len] = frame_hdr
    y_canvas = np.frombuffer(canvas_buf, dtype=np.uint8, count=y_total, offset=hdr_len).reshape((H, W))
    u_canvas = np.frombuffer(canvas_buf, dtype=np.uint8, count=uv_total, offset=hdr_len + y_total).reshape((H // 2, W // 2))
    v_canvas = np.frombuffer(canvas_buf, dtype=np.uint8, count=uv_total, offset=hdr_len + y_total + uv_total).reshape((H // 2, W // 2))
    y_canvas.fill(16)
    u_canvas.fill(128)
    v_canvas.fill(128)

    y_sz = cw * ch
    uv_sz = (cw // 2) * (ch // 2)
    frame_bytes = y_sz + 2 * uv_sz

    banners = []
    cam_slots = []
    for i, c in enumerate(cams):
        col_i = i % cols
        row_i = i // cols
        x0, y0 = col_i * cw, row_i * ch
        cam_slots.append((x0, y0))
        try:
            ph_y, ph_u, ph_v = _make_placeholder_yuv(c["name"], cw, ch)
            y_canvas[y0:y0 + ch, x0:x0 + cw] = ph_y
            u_canvas[y0 // 2:(y0 + ch) // 2, x0 // 2:(x0 + cw) // 2] = ph_u
            v_canvas[y0 // 2:(y0 + ch) // 2, x0 // 2:(x0 + cw) // 2] = ph_v
            by, bu, bv = _make_label_yuv(f"{i + 1}. {c['name']}", cw, 24)
            bh = by.shape[0]
            y_canvas[y0:y0 + bh, x0:x0 + cw] = by
            u_canvas[y0 // 2:(y0 + bh) // 2, x0 // 2:(x0 + cw) // 2] = bu
            v_canvas[y0 // 2:(y0 + bh) // 2, x0 // 2:(x0 + cw) // 2] = bv
            banners.append(bh)
        except Exception:
            banners.append(0)

    latest_frames = [None] * n
    dirty_frames = [False] * n
    frame_locks = [threading.Lock() for _ in range(n)]
    stop_ev = threading.Event()
    sub_procs = []
    procs_lock = threading.Lock()

    def cam_worker(i, cam):
        use_sub = False
        use_hw = has_vaapi
        while not stop_ev.is_set():
            url = build_rtsp(cam, sub=use_sub)
            cmd = [
                "ffmpeg", "-nostdin", "-loglevel", "error",
                "-fflags", "+nobuffer+discardcorrupt", "-flags", "low_delay",
                "-rtsp_transport", "tcp", "-timeout", "4000000",
                "-analyzeduration", "400000", "-probesize", "400000",
            ]
            if use_hw:
                cmd += [
                    "-hwaccel", "vaapi", "-hwaccel_device", "/dev/dri/renderD128",
                    "-hwaccel_output_format", "vaapi",
                    "-i", url,
                    "-vf", f"scale_vaapi=w={cw}:h={ch}:format=nv12,hwdownload,format=nv12,format=yuv420p,setsar=1",
                ]
            else:
                cmd += [
                    "-threads", "2", "-i", url,
                    "-vf", f"scale={cw}:{ch}:flags=fast_bilinear,setsar=1",
                    "-pix_fmt", "yuv420p",
                ]
            cmd += ["-an", "-sn", "-f", "rawvideo", "-"]
            try:
                p = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, bufsize=frame_bytes * 2)
            except Exception:
                time.sleep(1.5)
                continue
            with procs_lock:
                sub_procs.append(p)
            got_any = False
            try:
                while not stop_ev.is_set():
                    buf = p.stdout.read(frame_bytes)
                    if len(buf) < frame_bytes:
                        break
                    got_any = True
                    with frame_locks[i]:
                        latest_frames[i] = buf
                        dirty_frames[i] = True
            except Exception:
                pass
            finally:
                try:
                    p.terminate()
                    p.wait(timeout=1)
                except Exception:
                    try:
                        p.kill()
                    except Exception:
                        pass
            if not got_any:
                if use_hw:
                    use_hw = False
                elif not use_sub:
                    use_sub = True
                    use_hw = has_vaapi
            if not stop_ev.is_set():
                time.sleep(0.5)

    for i, c in enumerate(cams):
        threading.Thread(target=cam_worker, args=(i, c), daemon=True).start()

    # Worker audio paralel (independent de pipe-ul video -> 0 întârziere video!)
    audio_proc = [None]
    audio_muted = [False]
    audio_lock = threading.Lock()

    def start_audio(idx_target):
        with audio_lock:
            if audio_proc[0] is not None:
                try:
                    audio_proc[0].terminate()
                    audio_proc[0].wait(timeout=1)
                except Exception:
                    try:
                        audio_proc[0].kill()
                    except Exception:
                        pass
                audio_proc[0] = None
            if audio_muted[0]:
                return
            u_a = build_rtsp(cams[idx_target], sub=False)
            audio_proc[0] = subprocess.Popen([
                "mpv", "--no-video", "--no-input-terminal", "--really-quiet",
                "--rtsp-transport=tcp", "--cache=no", "--demuxer-readahead-secs=0.2",
                "--audio=auto", "--volume-max=300", "--volume=190", f"--af={audio_af}", u_a,
            ], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    start_audio(audio_idx)

    # Control tastatură terminal fără a bloca fereastra mpv (--no-input-terminal)
    def tty_listener():
        import select, termios, tty
        try:
            fd = os.open("/dev/tty", os.O_RDONLY)
        except OSError:
            return
        old = None
        try:
            old = termios.tcgetattr(fd)
            tty.setcbreak(fd)
            cur_a = audio_idx
            while not stop_ev.is_set():
                r, _, _ = select.select([fd], [], [], 0.25)
                if not r:
                    continue
                ch_k = os.read(fd, 1).decode(errors="ignore")
                if ch_k in ("q", "Q"):
                    stop_ev.set()
                    break
                elif ch_k in ("m", "M"):
                    audio_muted[0] = not audio_muted[0]
                    start_audio(cur_a)
                    print(f"\r🔊 Audio: {'🔇 Mute' if audio_muted[0] else '🔊 ' + cams[cur_a]['name']}        ")
                elif ch_k in ("n", "N"):
                    cur_a = (cur_a + 1) % n
                    audio_muted[0] = False
                    start_audio(cur_a)
                    print(f"\r🔊 Audio mutat pe #{cur_a + 1}: {cams[cur_a]['name']}        ")
                elif ch_k.isdigit() and 1 <= int(ch_k) <= n:
                    cur_a = int(ch_k) - 1
                    audio_muted[0] = False
                    start_audio(cur_a)
                    print(f"\r🔊 Audio mutat pe #{cur_a + 1}: {cams[cur_a]['name']}        ")
        except Exception:
            pass
        finally:
            if old is not None:
                try:
                    termios.tcsetattr(fd, termios.TCSADRAIN, old)
                except Exception:
                    pass
            try:
                os.close(fd)
            except Exception:
                pass

    t_tty = threading.Thread(target=tty_listener, daemon=True)
    t_tty.start()

    mpv_cmd = [
        "mpv", "--no-input-terminal", "--profile=low-latency", "--vo=gpu",
        "--scale=spline36", "--cscale=bilinear",
        "--demuxer=lavf", "--demuxer-lavf-format=yuv4mpegpipe",
        "--no-cache", "--no-audio", "--untimed", "--video-sync=desync",
        f"--title=Ryoku Multi-Grid DDM's ({n} camere {cols}x{rows} • {W}x{H} @ {fps} FPS)", "-",
    ]
    mpv_proc = subprocess.Popen(mpv_cmd, stdin=subprocess.PIPE, bufsize=0)
    header = f"YUV4MPEG2 W{W} H{H} F{fps}:1 Ip A1:1 C420mpeg2\n".encode("ascii")
    tick = 1.0 / fps
    pipe_fd = mpv_proc.stdin.fileno()
    canvas_view = memoryview(canvas_buf)
    total_len = len(canvas_buf)

    try:
        os.write(pipe_fd, header)
        next_t = time.monotonic()
        while mpv_proc.poll() is None and not stop_ev.is_set():
            for i in range(n):
                with frame_locks[i]:
                    if not dirty_frames[i]:
                        continue
                    buf = latest_frames[i]
                    dirty_frames[i] = False
                if buf is None:
                    continue
                x0, y0 = cam_slots[i]
                bh = banners[i]
                bh_uv = bh // 2
                arr_y = np.frombuffer(buf, dtype=np.uint8, count=y_sz, offset=0).reshape((ch, cw))
                arr_u = np.frombuffer(buf, dtype=np.uint8, count=uv_sz, offset=y_sz).reshape((ch // 2, cw // 2))
                arr_v = np.frombuffer(buf, dtype=np.uint8, count=uv_sz, offset=y_sz + uv_sz).reshape((ch // 2, cw // 2))
                y_canvas[y0 + bh:y0 + ch, x0:x0 + cw] = arr_y[bh:, :]
                u_canvas[y0 // 2 + bh_uv:(y0 + ch) // 2, x0 // 2:(x0 + cw) // 2] = arr_u[bh_uv:, :]
                v_canvas[y0 // 2 + bh_uv:(y0 + ch) // 2, x0 // 2:(x0 + cw) // 2] = arr_v[bh_uv:, :]

            written = 0
            while written < total_len:
                w = os.write(pipe_fd, canvas_view[written:])
                if w <= 0:
                    raise BrokenPipeError
                written += w
            next_t += tick
            now = time.monotonic()
            if next_t > now:
                time.sleep(next_t - now)
            elif now - next_t > 0.2:
                next_t = now
    except (BrokenPipeError, OSError, KeyboardInterrupt):
        pass
    finally:
        stop_ev.set()
        with audio_lock:
            if audio_proc[0] is not None:
                try:
                    audio_proc[0].terminate()
                    audio_proc[0].wait(timeout=0.5)
                except Exception:
                    try:
                        audio_proc[0].kill()
                    except Exception:
                        pass
        with procs_lock:
            for sp in sub_procs:
                try:
                    sp.terminate()
                except Exception:
                    pass
            for sp in sub_procs:
                try:
                    sp.wait(timeout=0.3)
                except Exception:
                    try:
                        sp.kill()
                    except Exception:
                        pass
        try:
            mpv_proc.terminate()
            mpv_proc.wait(timeout=0.5)
        except Exception:
            try:
                mpv_proc.kill()
            except Exception:
                pass
        t_tty.join(timeout=0.5)
        if os.path.exists("/dev/tty"):
            try:
                with open("/dev/tty", "rb") as tty_f:
                    subprocess.run(["stty", "sane", "icrnl", "icanon", "echo"], stdin=tty_f, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=False)
            except OSError:
                pass


def main():
    cmd = sys.argv[1] if len(sys.argv) > 1 else "list"
    if cmd == "list":
        list_tui()
    elif cmd == "preview":
        preview_cam(sys.argv[2] if len(sys.argv) > 2 else "")
    elif cmd == "scan-json":
        print(json.dumps(scan_lan(), ensure_ascii=False))
    elif cmd == "auto-scan":
        creds = None
        if len(sys.argv) >= 4:
            creds = [(sys.argv[2], sys.argv[3])]
        print(json.dumps(auto_scan_and_save(custom_creds=creds), ensure_ascii=False))
    elif cmd == "discover-ip" and len(sys.argv) >= 3:
        ip = sys.argv[2]
        user = sys.argv[3] if len(sys.argv) > 3 else ""
        pw = sys.argv[4] if len(sys.argv) > 4 else ""
        ports = [p for p in (554, 80, 8000, 8080, 8899, 37777, 34567, 8554) if tcp_open(ip, p, timeout=0.35)]
        discovered, auth_req = discover_dvr_channels(ip, ports, creds=[(user, pw)] if user or pw else None)
        cams = load_cams()
        existing_keys = {(c.get("ip"), int(c.get("rtsp_port") or 554), c.get("main_path")) for c in cams}
        added = []
        for c in discovered:
            key = (c["ip"], int(c["rtsp_port"]), c["main_path"])
            if key not in existing_keys:
                cams.append(c)
                existing_keys.add(key)
                added.append(c)
        if added:
            save_cams(cams)
        print(json.dumps({"ip": ip, "ports": ports, "added": added, "auth_required": auth_req}, ensure_ascii=False))
    elif cmd == "probe" and len(sys.argv) >= 6:
        m, s = probe_rtsp_paths(sys.argv[2], int(sys.argv[3]), sys.argv[4], sys.argv[5])
        print(json.dumps({"main": m, "sub": s}))
    elif cmd == "snapshot" and len(sys.argv) > 2:
        cams = load_cams()
        idx = int(sys.argv[2]) - 1
        if 0 <= idx < len(cams):
            out = snapshot(cams[idx])
            print(f"✅ Captură salvată: {out}" if out else "❌ Eroare captură")
    elif cmd == "record" and len(sys.argv) > 4:
        cams = load_cams()
        idx = int(sys.argv[2]) - 1
        if 0 <= idx < len(cams):
            record_video(cams[idx], int(sys.argv[3]), sys.argv[4] == "1")
    elif cmd == "motion" and len(sys.argv) > 2:
        cams = load_cams()
        idx = int(sys.argv[2]) - 1
        if 0 <= idx < len(cams):
            motion_watch(cams[idx])
    elif cmd == "grid":
        sel = None
        if len(sys.argv) > 2 and sys.argv[2].strip():
            sel = [int(x) for x in sys.argv[2].split(",") if x.strip().isdigit()]
        multi_grid(sel)
    elif cmd == "ptz" and len(sys.argv) > 3:
        cams = load_cams()
        idx = int(sys.argv[2]) - 1
        act = sys.argv[3]
        if 0 <= idx < len(cams):
            c = cams[idx]
            if act == "up": ok = ptz_move(c, 0, 0.5, 0)
            elif act == "down": ok = ptz_move(c, 0, -0.5, 0)
            elif act == "left": ok = ptz_move(c, -0.5, 0, 0)
            elif act == "right": ok = ptz_move(c, 0.5, 0, 0)
            elif act == "zoom_in": ok = ptz_move(c, 0, 0, 0.5)
            elif act == "zoom_out": ok = ptz_move(c, 0, 0, -0.5)
            elif act.startswith("preset_"): ok = ptz_preset(c, act.split("_")[1], False)
            elif act.startswith("save_"): ok = ptz_preset(c, act.split("_")[1], True)
            elif act == "led_on": ok = toggle_aux(c, "tt:Lighting/On")
            elif act == "led_off": ok = toggle_aux(c, "tt:Lighting/Off")
            elif act == "siren": ok = toggle_aux(c, "tt:Siren/On")
            else: ok = False
            print("✓ OK" if ok else "⚠️ Camera nu a confirmat ONVIF PTZ")
    elif cmd == "url" and len(sys.argv) > 3:
        cams = load_cams()
        idx = int(sys.argv[2]) - 1
        if 0 <= idx < len(cams):
            print(build_rtsp(cams[idx], sub=(sys.argv[3] == "sub")))
    elif cmd == "audio-allowed" and len(sys.argv) > 2:
        cams = load_cams()
        idx = int(sys.argv[2]) - 1
        if 0 <= idx < len(cams) and is_audio_allowed(cams[idx]):
            print("1")
        else:
            print("0")
    elif cmd == "audio-scan":
        for name, has_a, codec in scan_all_audio(force=True):
            print(f"  {'🎤 Audio ON (' + codec + ')' if has_a else '🔇 Fără mic (' + codec + ')'} : {name}")
    elif cmd == "dvr-storage":
        cams = load_cams()
        seen_ips = set()
        for c in cams:
            if c["ip"] in seen_ips:
                continue
            seen_ips.add(c["ip"])
            ds = get_dvr_storage(c, force=True)
            if ds.get("ok"):
                print(f"🗄️  DVR {ds['ip']} ({ds.get('model', 'DDMs')}):")
                print(f"    Total: {ds['total_gb']:.1f} GB ({ds['partitions']} partiții) | Ocupat: {ds['used_gb']:.1f} GB ({ds['pct_used']:.1f}%) | Liber: {ds['free_gb']:.1f} GB")
                print(f"    Stare: {ds['state']}")
        loc = get_local_ssd_storage()
        print("")
        print(f"💽 SSD Local 4 TB ({VID_DIR}):")
        print(f"    Total: {loc['total_tb']:.2f} TB | Ocupat: {loc['used_tb']:.2f} TB ({loc['pct_used']:.1f}%) | Liber: {loc['free_tb']:.2f} TB ({loc['free_gb']:.0f} GB)")
        print(f"    Înregistrări locale: {loc['rec_count']} fișiere ({loc['rec_mb']:.1f} MB)")
    elif cmd == "unlim-status" and len(sys.argv) > 2:
        idx = int(sys.argv[2])
        print(json.dumps(unlim_status(idx) or {"active": False}, ensure_ascii=False))
    elif cmd == "unlim-start" and len(sys.argv) > 2:
        cams = load_cams()
        idx = int(sys.argv[2])
        max_sec = int(sys.argv[3]) if len(sys.argv) > 3 and sys.argv[3].isdigit() else 0
        if 1 <= idx <= len(cams):
            print(json.dumps(unlim_start(idx, cams[idx - 1], max_seconds=max_sec), ensure_ascii=False))
    elif cmd == "unlim-stop" and len(sys.argv) > 2:
        idx = int(sys.argv[2])
        print(json.dumps(unlim_stop(idx) or {"stopped": False}, ensure_ascii=False))
    elif cmd == "local-list":
        list_local_recordings()
    elif cmd == "dvr-search" and len(sys.argv) > 2:
        cams = load_cams()
        idx = int(sys.argv[2]) - 1
        dstr = sys.argv[3] if len(sys.argv) > 3 else None
        if 0 <= idx < len(cams):
            for it in search_dvr_recordings(cams[idx], dstr):
                print(f"📼 {it['start']} → {it['end'][11:]} │ {it['mb']:>6.1f} MB │ {it['flags']}\t{it['url']}")
    elif cmd == "mpv-ipc" and len(sys.argv) > 3:
        idx = int(sys.argv[2])
        action = sys.argv[3]
        cams = load_cams()
        if not (1 <= idx <= len(cams)):
            return
        c = cams[idx - 1]
        if action == "hd":
            ok, msg = send_mpv_ipc(idx, ["loadfile", build_rtsp(c, sub=False), "replace"])
            send_mpv_ipc(idx, ["show-text", "📺 Calitate: FULL HD (Main Stream)", 2500])
        elif action == "sd":
            ok, msg = send_mpv_ipc(idx, ["loadfile", build_rtsp(c, sub=True), "replace"])
            send_mpv_ipc(idx, ["show-text", "⚡ Calitate: RAPID SD (Sub Stream)", 2500])
        elif action == "mute":
            ok, msg = send_mpv_ipc(idx, ["cycle", "mute"])
        elif action == "vol_up":
            ok, msg = send_mpv_ipc(idx, ["add", "volume", 15])
        elif action == "vol_down":
            ok, msg = send_mpv_ipc(idx, ["add", "volume", -15])
        elif action == "vol_boost":
            ok, msg = send_mpv_ipc(idx, ["set_property", "volume", 230])
            send_mpv_ipc(idx, ["show-text", "🔊 Audio Boost Microfon: 230%", 2000])
        else:
            ok, msg = False, "necunoscut"
        print("✓ OK" if ok else f"⚠️ {msg}")
    elif cmd == "remote-status":
        cfg = load_remote_cfg()
        cams = load_cams()
        seen = {}
        for c in cams:
            ip = str(c.get("ip", "")).strip()
            if ip and ip not in seen:
                seen[ip] = (int(c.get("rtsp_port") or 554), c.get("location", "local"))
        mode = cfg.get("mode", "auto")
        print(f"🌐 Mod acces camere: {mode.upper()}  (config: {REMOTE_CONF_FILE})")
        ts_path = shutil.which("tailscale")
        if ts_path:
            r = subprocess.run(["tailscale", "status", "--peers=false"], capture_output=True, text=True, timeout=3)
            print(f"🔒 Tailscale: {'ACTIV' if r.returncode == 0 else 'instalat dar neconectat'}")
        else:
            print("🔒 Tailscale: neinstalat (opțional pentru VPN fără porturi deschise)")
        print("━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━")
        if not seen:
            print("⚠️ Nu există încă DVR-uri / camere salvate.")
        for ip, (port, loc) in seen.items():
            entry = (cfg.get("hosts") or {}).get(ip) or {}
            rem_h = entry.get("remote_host", "")
            rem_p = int(entry.get("remote_port") or port)
            lan_ok = tcp_open(ip, port, timeout=0.5)
            rem_ok = tcp_open(rem_h, rem_p, timeout=0.9) if rem_h else False
            sel_ip, sel_port, via = resolve_endpoint({"ip": ip, "rtsp_port": port})
            rem_txt = f"{rem_h}:{rem_p} ({'ONLINE' if rem_ok else 'indisponibil'})" if rem_h else "neconfigurat"
            print(f"• DVR {ip}:{port} [{loc}]")
            print(f"    LAN: {'ONLINE' if lan_ok else 'nu răspunde'} │ Distanță: {rem_txt} │ Activ acum: {via.upper()}")
    elif cmd == "remote-list-dvrs":
        cams = load_cams()
        seen = {}
        for c in cams:
            ip = str(c.get("ip", "")).strip()
            if ip and ip not in seen:
                seen[ip] = (int(c.get("rtsp_port") or 554), c.get("location", "local"))
        for ip, (port, loc) in seen.items():
            print(f"{ip}\t{port}\t{loc}")
    elif cmd == "remote-set-mode" and len(sys.argv) > 2:
        m = sys.argv[2].lower()
        if m not in ("auto", "lan", "remote"):
            print("Mod invalid (folosește: auto, lan sau remote)", file=sys.stderr)
            sys.exit(2)
        cfg = load_remote_cfg()
        cfg["mode"] = m
        save_remote_cfg(cfg)
        print(f"✅ Mod acces setat la: {m.upper()}")
    elif cmd == "remote-set-host" and len(sys.argv) >= 4:
        lan_ip = sys.argv[2].strip()
        rem_host = sys.argv[3].strip()
        rem_port = int(sys.argv[4]) if len(sys.argv) > 4 and str(sys.argv[4]).isdigit() else 554
        cfg = load_remote_cfg()
        cfg.setdefault("hosts", {})[lan_ip] = {"remote_host": rem_host, "remote_port": rem_port}
        save_remote_cfg(cfg)
        print(f"✅ Adresă de la distanță salvată pentru {lan_ip} -> {rem_host}:{rem_port}")
    elif cmd == "remote-clear-host" and len(sys.argv) >= 3:
        lan_ip = sys.argv[2].strip()
        cfg = load_remote_cfg()
        (cfg.setdefault("hosts", {})).pop(lan_ip, None)
        save_remote_cfg(cfg)
        print(f"🗑️  Mapare de la distanță ștearsă pentru {lan_ip}")


if __name__ == "__main__":
    main()
