#!/usr/bin/env python3
"""Backend Wi-Fi Smart TV pentru ryoku-telecomanda (Sony Bravia, Android TV, Samsung, LG, Philips)."""
import base64
import hashlib
import ipaddress
import json
import os
import re
import socket
import ssl
import struct
import subprocess
import sys
import urllib.parse
from concurrent.futures import ThreadPoolExecutor

try:
    import requests
    requests.packages.urllib3.disable_warnings()
except ImportError:
    requests = None

CONF_DIR = os.path.expanduser("~/.config/ryoku-telecomanda")
TVS_FILE = os.path.join(CONF_DIR, "tvs.json")
os.makedirs(CONF_DIR, exist_ok=True)

SONY_IRCC = {
    "POWER": "AAAAAQAAAAEAAAAVAw==",
    "POWER_OFF": "AAAAAQAAAAEAAAAvAw==",
    "VOL_UP": "AAAAAQAAAAEAAAASAw==",
    "VOL_DOWN": "AAAAAQAAAAEAAAATAw==",
    "MUTE": "AAAAAQAAAAEAAAAUAw==",
    "CH_UP": "AAAAAQAAAAEAAAAQAw==",
    "CH_DOWN": "AAAAAQAAAAEAAAARAw==",
    "UP": "AAAAAQAAAAEAAAB0Aw==",
    "DOWN": "AAAAAQAAAAEAAAB1Aw==",
    "LEFT": "AAAAAQAAAAEAAAB0Aw==",
    "LEFT_REAL": "AAAAAQAAAAEAAAA0Aw==",
    "RIGHT": "AAAAAQAAAAEAAAAzAw==",
    "OK": "AAAAAQAAAAEAAABlAw==",
    "BACK": "AAAAAgAAAJcAAAAjAw==",
    "HOME": "AAAAAQAAAAEAAABgAw==",
    "MENU": "AAAAAgAAAJcAAAA2Aw==",
    "TV": "AAAAAQAAAAEAAAAkAw==",
    "INPUT": "AAAAAQAAAAEAAAAlAw==",
    "HDMI1": "AAAAAgAAABoAAABaAw==",
    "HDMI2": "AAAAAgAAABoAAABbAw==",
    "HDMI3": "AAAAAgAAABoAAABcAw==",
    "HDMI4": "AAAAAgAAABoAAABdAw==",
}
SONY_IRCC["LEFT"] = "AAAAAQAAAAEAAAA0Aw=="

SAMSUNG_KEYS = {
    "POWER": "KEY_POWER",
    "POWER_OFF": "KEY_POWEROFF",
    "VOL_UP": "KEY_VOLUP",
    "VOL_DOWN": "KEY_VOLDOWN",
    "MUTE": "KEY_MUTE",
    "CH_UP": "KEY_CHUP",
    "CH_DOWN": "KEY_CHDOWN",
    "UP": "KEY_UP",
    "DOWN": "KEY_DOWN",
    "LEFT": "KEY_LEFT",
    "RIGHT": "KEY_RIGHT",
    "OK": "KEY_ENTER",
    "BACK": "KEY_RETURN",
    "HOME": "KEY_HOME",
    "MENU": "KEY_MENU",
    "INPUT": "KEY_SOURCE",
    "HDMI1": "KEY_HDMI1",
    "HDMI2": "KEY_HDMI2",
    "HDMI3": "KEY_HDMI3",
    "HDMI4": "KEY_HDMI4",
    "TV": "KEY_TV",
}

ADB_KEYS = {
    "POWER": "KEYCODE_POWER",
    "POWER_OFF": "KEYCODE_SLEEP",
    "VOL_UP": "KEYCODE_VOLUME_UP",
    "VOL_DOWN": "KEYCODE_VOLUME_DOWN",
    "MUTE": "KEYCODE_VOLUME_MUTE",
    "CH_UP": "KEYCODE_CHANNEL_UP",
    "CH_DOWN": "KEYCODE_CHANNEL_DOWN",
    "UP": "KEYCODE_DPAD_UP",
    "DOWN": "KEYCODE_DPAD_DOWN",
    "LEFT": "KEYCODE_DPAD_LEFT",
    "RIGHT": "KEYCODE_DPAD_RIGHT",
    "OK": "KEYCODE_DPAD_CENTER",
    "BACK": "KEYCODE_BACK",
    "HOME": "KEYCODE_HOME",
    "MENU": "KEYCODE_SETTINGS",
    "INPUT": "KEYCODE_TV_INPUT",
    "HDMI1": "KEYCODE_TV_INPUT_HDMI_1",
    "HDMI2": "KEYCODE_TV_INPUT_HDMI_2",
    "HDMI3": "KEYCODE_TV_INPUT_HDMI_3",
    "HDMI4": "KEYCODE_TV_INPUT_HDMI_4",
    "TV": "KEYCODE_TV",
}

PHILIPS_KEYS = {
    "POWER": "Standby",
    "POWER_OFF": "Standby",
    "VOL_UP": "VolumeUp",
    "VOL_DOWN": "VolumeDown",
    "MUTE": "Mute",
    "CH_UP": "ChannelStepUp",
    "CH_DOWN": "ChannelStepDown",
    "UP": "CursorUp",
    "DOWN": "CursorDown",
    "LEFT": "CursorLeft",
    "RIGHT": "CursorRight",
    "OK": "Confirm",
    "BACK": "Back",
    "HOME": "Home",
    "MENU": "Options",
    "INPUT": "Source",
}


def load_tvs():
    if not os.path.exists(TVS_FILE):
        return {"active": "", "tvs": []}
    with open(TVS_FILE, encoding="utf-8") as fh:
        return json.load(fh)


def save_tvs(data):
    with open(TVS_FILE, "w", encoding="utf-8") as fh:
        json.dump(data, fh, ensure_ascii=False, indent=2)


def get_active_tv():
    data = load_tvs()
    tvs = data.get("tvs", [])
    act = data.get("active", "")
    for t in tvs:
        if t.get("id") == act:
            return t, data
    return (tvs[0] if tvs else None), data


def send_wol(mac):
    if not mac:
        return False
    cleaned = re.sub(r"[^0-9a-fA-F]", "", mac)
    if len(cleaned) != 12:
        return False
    payload = b"\xff" * 6 + bytes.fromhex(cleaned) * 16
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
        s.sendto(payload, ("255.255.255.255", 9))
    return True


def arp_table():
    res = {}
    try:
        out = subprocess.check_output(["ip", "neigh"], text=True, stderr=subprocess.DEVNULL)
        for line in out.splitlines():
            m = re.match(r"^(\S+)\s+.*lladdr\s+([0-9a-fA-F:]{17})", line)
            if m:
                res[m.group(1)] = m.group(2).upper()
    except Exception:
        pass
    return res


def check_port(ip, port, timeout=0.35):
    try:
        with socket.create_connection((ip, port), timeout=timeout):
            return True
    except Exception:
        return False


def local_subnet():
    try:
        out = subprocess.check_output(["ip", "-4", "route", "get", "1.1.1.1"], text=True, stderr=subprocess.DEVNULL)
        m = re.search(r"src\s+(\d+\.\d+\.\d+\.\d+)", out)
        if m:
            net = ipaddress.ip_network(f"{m.group(1)}/24", strict=False)
            return [str(ip) for ip in net.hosts()]
    except Exception:
        pass
    return []


def ssdp_discover(timeout=1.8):
    msg = (
        "M-SEARCH * HTTP/1.1\r\n"
        "HOST: 239.255.255.250:1900\r\n"
        'MAN: "ssdp:discover"\r\n'
        "MX: 1\r\n"
        "ST: ssdp:all\r\n\r\n"
    ).encode()
    found = {}
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM, socket.IPPROTO_UDP) as s:
            s.settimeout(timeout)
            s.sendto(msg, ("239.255.255.250", 1900))
            while True:
                try:
                    data, addr = s.recvfrom(4096)
                    txt = data.decode("utf-8", errors="ignore")
                    found.setdefault(addr[0], "")
                    found[addr[0]] += "\n" + txt
                except socket.timeout:
                    break
    except Exception:
        pass
    return found


def probe_tv(ip):
    info = None
    # 1. Sony Bravia REST
    if requests and check_port(ip, 80, 0.35):
        try:
            r = requests.post(
                f"http://{ip}/sony/system",
                json={"method": "getInterfaceInformation", "params": [], "id": 1, "version": "1.0"},
                timeout=1.2,
            )
            if r.status_code == 200 and "result" in r.text:
                res = r.json().get("result", [{}])[0]
                model = res.get("modelName") or res.get("productName") or "Sony Bravia"
                return {"id": ip, "name": f"Sony {model}", "brand": "sony", "ip": ip, "psk": "0000"}
        except Exception:
            pass

    # 2. Samsung Tizen REST
    if requests and (check_port(ip, 8001, 0.35) or check_port(ip, 8002, 0.35)):
        try:
            r = requests.get(f"http://{ip}:8001/api/v2/", timeout=1.2)
            if r.status_code == 200:
                d = r.json().get("device", {})
                return {"id": ip, "name": d.get("name") or "Samsung Smart TV", "brand": "samsung", "ip": ip, "port": 8002 if check_port(ip, 8002, 0.3) else 8001}
        except Exception:
            return {"id": ip, "name": f"Samsung TV ({ip})", "brand": "samsung", "ip": ip, "port": 8001}

    # 3. LG webOS
    if check_port(ip, 3000, 0.35) or check_port(ip, 3001, 0.35):
        return {"id": ip, "name": f"LG webOS TV ({ip})", "brand": "lg", "ip": ip, "port": 3000}

    # 4. Philips JointSpace
    if check_port(ip, 1925, 0.35):
        return {"id": ip, "name": f"Philips TV ({ip})", "brand": "philips", "ip": ip}

    # 5. Android TV / Google TV (ADB 5555 or Cast 8008)
    if check_port(ip, 5555, 0.35):
        return {"id": ip, "name": f"Android/Google TV ({ip})", "brand": "android", "ip": ip}
    if requests and check_port(ip, 8008, 0.35):
        try:
            r = requests.get(f"http://{ip}:8008/setup/eureka_info", timeout=1.0)
            if r.status_code == 200:
                name = r.json().get("name") or f"Google TV ({ip})"
                return {"id": ip, "name": name, "brand": "android", "ip": ip}
        except Exception:
            pass
    return info


def scan_wifi():
    ssdp = ssdp_discover()
    candidates = set(ssdp.keys())

    # Nmap ping sweep dacă există (foarte rapid în rețeaua locală)
    hosts = local_subnet()
    if hosts and subprocess.run(["which", "nmap"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0:
        try:
            net = f"{hosts[0].rsplit('.', 1)[0]}.0/24"
            out = subprocess.check_output(["nmap", "-sn", "-T4", net], text=True, stderr=subprocess.DEVNULL, timeout=10)
            for m in re.finditer(r"Nmap scan report for .*?(\d+\.\d+\.\d+\.\d+)", out):
                candidates.add(m.group(1))
        except Exception:
            pass
    elif hosts:
        candidates.update(hosts)

    discovered = []
    with ThreadPoolExecutor(max_workers=48) as ex:
        for tv in ex.map(probe_tv, sorted(candidates)):
            if tv:
                discovered.append(tv)

    arps = arp_table()
    # Verifică și indicii SSDP pentru Sony/LG dacă porturile nu au răspuns complet
    seen_ips = {t["ip"] for t in discovered}
    for ip, blob in ssdp.items():
        if ip in seen_ips:
            continue
        low = blob.lower()
        if "bravia" in low or "sony" in low:
            discovered.append({"id": ip, "name": f"Sony Bravia ({ip})", "brand": "sony", "ip": ip, "psk": "0000"})
        elif "webos" in low or "lge" in low:
            discovered.append({"id": ip, "name": f"LG webOS ({ip})", "brand": "lg", "ip": ip, "port": 3000})
        elif "samsung" in low:
            discovered.append({"id": ip, "name": f"Samsung TV ({ip})", "brand": "samsung", "ip": ip, "port": 8001})

    data = load_tvs()
    existing = {t["ip"]: t for t in data.get("tvs", [])}
    for tv in discovered:
        ip = tv["ip"]
        mac = arps.get(ip, existing.get(ip, {}).get("mac", ""))
        tv["mac"] = mac
        if ip in existing:
            merged = {**existing[ip], **tv}
            if existing[ip].get("psk"):
                merged["psk"] = existing[ip]["psk"]
            if existing[ip].get("client_key"):
                merged["client_key"] = existing[ip]["client_key"]
            if existing[ip].get("token"):
                merged["token"] = existing[ip]["token"]
            existing[ip] = merged
        else:
            existing[ip] = tv

    data["tvs"] = list(existing.values())
    if not data.get("active") and data["tvs"]:
        data["active"] = data["tvs"][0]["id"]
    save_tvs(data)
    return discovered


# Client WebSocket minimal RFC 6455 (fără dependențe externe, pt Samsung Tizen & LG webOS)
def ws_send_recv(ip, port, path, messages, use_ssl=False, timeout=2.5):
    raw_sock = socket.create_connection((ip, port), timeout=timeout)
    if use_ssl:
        ctx = ssl.create_default_context()
        ctx.check_hostname = False
        ctx.verify_mode = ssl.CERT_NONE
        sock = ctx.wrap_socket(raw_sock, server_hostname=ip)
    else:
        sock = raw_sock
    sock.settimeout(timeout)

    key = base64.b64encode(os.urandom(16)).decode()
    req = (
        f"GET {path} HTTP/1.1\r\n"
        f"Host: {ip}:{port}\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        f"Sec-WebSocket-Key: {key}\r\n"
        "Sec-WebSocket-Version: 13\r\n\r\n"
    ).encode()
    sock.sendall(req)

    buf = b""
    while b"\r\n\r\n" not in buf:
        chunk = sock.recv(4096)
        if not chunk:
            break
        buf += chunk

    def send_frame(text):
        payload = text.encode("utf-8")
        mask = os.urandom(4)
        header = bytearray([0x81])
        ln = len(payload)
        if ln < 126:
            header.append(0x80 | ln)
        elif ln < 65536:
            header.append(0x80 | 126)
            header.extend(struct.pack("!H", ln))
        else:
            header.append(0x80 | 127)
            header.extend(struct.pack("!Q", ln))
        header.extend(mask)
        masked = bytes(b ^ mask[i % 4] for i, b in enumerate(payload))
        sock.sendall(bytes(header) + masked)

    def recv_frame():
        hdr = sock.recv(2)
        if len(hdr) < 2:
            return None
        ln = hdr[1] & 0x7F
        if ln == 126:
            ln = struct.unpack("!H", sock.recv(2))[0]
        elif ln == 127:
            ln = struct.unpack("!Q", sock.recv(8))[0]
        data = b""
        while len(data) < ln:
            chunk = sock.recv(ln - len(data))
            if not chunk:
                break
            data += chunk
        return data.decode("utf-8", errors="ignore")

    replies = []
    for m in messages:
        send_frame(json.dumps(m))
        try:
            r = recv_frame()
            if r:
                replies.append(r)
        except Exception:
            pass
    sock.close()
    return replies


def sony_auth_attempts(tv):
    attempts = []
    cookie = (tv.get("cookie") or "").strip()
    psk = (tv.get("psk") or "").strip()
    if cookie:
        attempts.append({"Cookie": f"auth={cookie}"})
    if psk:
        attempts.append({"X-Auth-PSK": psk})
    if cookie and psk:
        attempts.append({"Cookie": f"auth={cookie}", "X-Auth-PSK": psk})
    if not attempts:
        attempts.append({"X-Auth-PSK": "0000"})
    return attempts


def sony_pair_start(ip):
    if not requests:
        return False, "Lipsește python-requests"
    payload = {
        "method": "actRegister",
        "params": [
            {"clientid": "Ryoku:1", "nickname": "Ryoku PC", "level": "private"},
            [{"value": "yes", "function": "WOL"}],
        ],
        "id": 8,
        "version": "1.0",
    }
    try:
        r = requests.post(f"http://{ip}/sony/accessControl", json=payload, timeout=5)
        if r.status_code == 200:
            auth_ck = r.cookies.get("auth", "")
            if auth_ck:
                return True, f"ALREADY:{auth_ck}"
            return True, "OK"
        if r.status_code == 401 or "Unauthorized" in r.text:
            return True, "PIN_SHOWN"
        return False, f"HTTP {r.status_code}: {r.text[:160]}"
    except Exception as e:
        return False, str(e)


def sony_pair_finish(ip, pin):
    if not requests:
        return False, "Lipsește python-requests"
    payload = {
        "method": "actRegister",
        "params": [
            {"clientid": "Ryoku:1", "nickname": "Ryoku PC", "level": "private"},
            [{"value": "yes", "function": "WOL"}],
        ],
        "id": 8,
        "version": "1.0",
    }
    token = base64.b64encode(f":{pin.strip()}".encode("utf-8")).decode("ascii")
    try:
        r = requests.post(
            f"http://{ip}/sony/accessControl",
            json=payload,
            headers={"Authorization": f"Basic {token}"},
            timeout=5,
        )
        auth_ck = r.cookies.get("auth", "")
        if not auth_ck:
            sc = r.headers.get("Set-Cookie", "")
            m = re.search(r"auth=([^;]+)", sc)
            if m:
                auth_ck = m.group(1)
        if r.status_code == 200 and auth_ck:
            d = load_tvs()
            for item in d.get("tvs", []):
                if item.get("ip") == ip:
                    item["cookie"] = auth_ck
            save_tvs(d)
            return True, "Asociere Sony reușită! Cookie salvat permanent."
        if r.status_code == 200:
            return True, "Asociere acceptată de televizor."
        return False, f"Cod PIN respins (HTTP {r.status_code})"
    except Exception as e:
        return False, str(e)


def sony_send_ircc(ip, psk, code, tv=None):
    if not requests:
        return False, "Lipsește python-requests"
    tv = tv or {"psk": psk or "0000"}
    body = f'''<?xml version="1.0"?>
<s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" s:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/">
  <s:Body><u:X_SendIRCC xmlns:u="urn:schemas-sony-com:service:IRCC:1"><IRCCCode>{code}</IRCCCode></u:X_SendIRCC></s:Body>
</s:Envelope>'''
    last_code = "403"
    for auth_hdr in sony_auth_attempts(tv):
        headers = {
            "Content-Type": "text/xml; charset=UTF-8",
            "SOAPACTION": '"urn:schemas-sony-com:service:IRCC:1#X_SendIRCC"',
            **auth_hdr,
        }
        for path in ("/sony/ircc", "/sony/IRCC"):
            try:
                r = requests.post(f"http://{ip}{path}", data=body, headers=headers, timeout=2.5)
                last_code = str(r.status_code)
                if r.status_code == 200:
                    return True, "HTTP 200"
                if r.status_code != 404:
                    break
            except Exception as e:
                last_code = str(e)
    if last_code == "403":
        return False, "HTTP 403 (Necesită Asociere PIN pe ecran sau Pre-Shared Key)"
    return False, f"HTTP {last_code}"


def sony_rpc(ip, psk, endpoint, method, params=None, tv=None):
    tv = tv or {"psk": psk or "0000"}
    last_json = {}
    for auth_hdr in sony_auth_attempts(tv):
        headers = {"Content-Type": "application/json", **auth_hdr}
        r = requests.post(
            f"http://{ip}/sony/{endpoint}",
            json={"method": method, "params": params or [], "id": 1, "version": "1.0"},
            headers=headers,
            timeout=2.5,
        )
        try:
            last_json = r.json()
        except Exception:
            last_json = {"error": [r.status_code, r.text]}
        if r.status_code == 200 and "error" not in last_json:
            return last_json
    return last_json


def cmd_key(tv, action):
    brand = tv.get("brand", "")
    ip = tv["ip"]

    if action == "POWER_ON":
        if tv.get("mac"):
            send_wol(tv["mac"])
            return True, f"Magic Packet Wake-on-LAN trimis către {tv['mac']}"
        action = "POWER"

    if brand == "sony":
        if action == "POWER" and tv.get("mac"):
            send_wol(tv["mac"])
        code = SONY_IRCC.get(action)
        if not code:
            return False, f"Acțiune nesuportată Sony: {action}"
        ok, msg = sony_send_ircc(ip, tv.get("psk", "0000"), code, tv=tv)
        if not ok and action == "POWER" and tv.get("mac"):
            return True, "Wake-on-LAN trimis"
        return ok, msg

    if brand == "android":
        subprocess.run(["adb", "connect", f"{ip}:5555"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=3)
        kc = ADB_KEYS.get(action)
        if not kc:
            return False, f"Acțiune necunoscută ADB: {action}"
        r = subprocess.run(["adb", "-s", f"{ip}:5555", "shell", "input", "keyevent", kc], timeout=3)
        return (r.returncode == 0), kc

    if brand == "samsung":
        k = SAMSUNG_KEYS.get(action)
        if not k:
            return False, f"Acțiune necunoscută Samsung: {action}"
        port = int(tv.get("port", 8001))
        name_b64 = base64.b64encode(b"RyokuRemote").decode()
        tok = f"&token={tv['token']}" if tv.get("token") else ""
        path = f"/api/v2/channels/samsung.remote.control?name={name_b64}{tok}"
        msg = {"method": "ms.remote.control", "params": {"Cmd": "Click", "DataOfCmd": k, "Option": "false", "TypeOfRemote": "SendRemoteKey"}}
        replies = ws_send_recv(ip, port, path, [msg], use_ssl=(port == 8002))
        for r in replies:
            try:
                j = json.loads(r)
                t = (j.get("data") or {}).get("token")
                if t and t != tv.get("token"):
                    tv["token"] = t
                    d = load_tvs()
                    for item in d["tvs"]:
                        if item["ip"] == ip:
                            item["token"] = t
                    save_tvs(d)
            except Exception:
                pass
        return True, k

    if brand == "lg":
        port = int(tv.get("port", 3000))
        ck = tv.get("client_key", "")
        reg = {
            "type": "register",
            "id": "reg1",
            "payload": {
                "client-key": ck,
                "manifest": {"permissions": ["CONTROL_AUDIO", "CONTROL_INPUT_MEDIA_PLAYBACK", "CONTROL_POWER", "LAUNCH", "CONTROL_INPUT_TEXT", "WRITE_NOTIFICATION_TOAST"]},
            },
        }
        uri_map = {
            "VOL_UP": "ssap://audio/volumeUp",
            "VOL_DOWN": "ssap://audio/volumeDown",
            "MUTE": "ssap://audio/setMute",
            "CH_UP": "ssap://tv/channelUp",
            "CH_DOWN": "ssap://tv/channelDown",
            "POWER_OFF": "ssap://system/turnOff",
            "POWER": "ssap://system/turnOff",
            "HOME": "ssap://system.launcher/open",
        }
        uri = uri_map.get(action)
        if not uri:
            return False, f"Comanda {action} necesită pointer socket LG (sau folosește apps/vol/power)"
        cmd_msg = {"type": "request", "id": "c1", "uri": uri, "payload": {"mute": True} if action == "MUTE" else {}}
        replies = ws_send_recv(ip, port, "/", [reg, cmd_msg], use_ssl=(port == 3001))
        for r in replies:
            try:
                j = json.loads(r)
                new_ck = (j.get("payload") or {}).get("client-key")
                if new_ck and new_ck != ck:
                    d = load_tvs()
                    for item in d["tvs"]:
                        if item["ip"] == ip:
                            item["client_key"] = new_ck
                    save_tvs(d)
            except Exception:
                pass
        return True, uri

    if brand == "philips":
        pk = PHILIPS_KEYS.get(action)
        if not pk or not requests:
            return False, "Necunoscut Philips"
        r = requests.post(f"http://{ip}:1925/6/input/key", json={"key": pk}, timeout=2.0)
        return (r.status_code == 200), pk

    return False, "Brand nesuportat"


def cmd_text(tv, text):
    brand = tv.get("brand", "")
    ip = tv["ip"]
    if brand == "sony" and requests:
        last_err = ""
        for auth_hdr in sony_auth_attempts(tv):
            r = requests.post(
                f"http://{ip}/sony/appControl",
                json={"method": "setTextForm", "params": [text], "id": 1, "version": "1.0"},
                headers=auth_hdr,
                timeout=2.5,
            )
            last_err = f"HTTP {r.status_code}"
            if r.status_code == 200 and "error" not in r.text:
                return True, f"Text trimis către Sony TV"
        return False, f"Sony setTextForm -> {last_err}"
    if brand == "android":
        subprocess.run(["adb", "connect", f"{ip}:5555"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=3)
        safe = text.replace(" ", "%s")
        r = subprocess.run(["adb", "-s", f"{ip}:5555", "shell", "input", "text", safe], timeout=3)
        return (r.returncode == 0), "Text trimis prin ADB"
    if brand == "samsung":
        port = int(tv.get("port", 8001))
        name_b64 = base64.b64encode(b"RyokuRemote").decode()
        tok = f"&token={tv['token']}" if tv.get("token") else ""
        path = f"/api/v2/channels/samsung.remote.control?name={name_b64}{tok}"
        b64_txt = base64.b64encode(text.encode()).decode()
        msg = {"method": "ms.remote.control", "params": {"Cmd": b64_txt, "DataOfCmd": "base64", "TypeOfRemote": "SendInputString"}}
        ws_send_recv(ip, port, path, [msg], use_ssl=(port == 8002))
        return True, "Text trimis către Samsung TV"
    return False, f"Trimiterea de text nu este suportată direct pentru {brand}"


def cmd_app(tv, app_name):
    brand = tv.get("brand", "")
    ip = tv["ip"]
    if brand == "sony" and requests:
        res = sony_rpc(ip, tv.get("psk", "0000"), "appControl", "getApplicationList", tv=tv)
        apps = (res.get("result") or [[]])[0]
        target = next((a for a in apps if app_name.lower() in (a.get("title", "") + a.get("uri", "")).lower()), None)
        if not target:
            return False, f"Nu am găsit aplicația {app_name} pe Sony Bravia (verifică Asocierea PIN/PSK)"
        sony_rpc(ip, tv.get("psk", "0000"), "appControl", "setActiveApp", [{"uri": target["uri"]}], tv=tv)
        return True, f"Deschis {target.get('title')} pe Sony Bravia"

    if brand == "android":
        pkgs = {
            "youtube": "com.google.android.youtube.tv",
            "netflix": "com.netflix.ninja",
            "prime": "com.amazon.amazonvideo.livingroom",
            "disney": "com.disney.disneyplus",
            "spotify": "com.spotify.tv.android",
            "browser": "com.tcl.browser",
        }
        pkg = pkgs.get(app_name.lower(), app_name)
        subprocess.run(["adb", "connect", f"{ip}:5555"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=3)
        r = subprocess.run(["adb", "-s", f"{ip}:5555", "shell", "monkey", "-p", pkg, "-c", "android.intent.category.LAUNCHER", "1"], timeout=4)
        return (r.returncode == 0), pkg

    if brand == "samsung" and requests:
        ids = {"youtube": "111299001912", "netflix": "3201907018807", "prime": "3201910019365", "disney": "3201901017640", "spotify": "3201606009684", "browser": "org.tizen.browser"}
        aid = ids.get(app_name.lower())
        if not aid:
            return False, "Aplicație necunoscută Samsung"
        r = requests.post(f"http://{ip}:8001/api/v2/applications/{aid}", timeout=2.5)
        return (r.status_code in (200, 201)), f"Samsung app {app_name} -> HTTP {r.status_code}"

    if brand == "lg":
        ids = {"youtube": "youtube.leanback.v4", "netflix": "netflix", "prime": "amazon", "disney": "com.disney.disneyplus-prod", "spotify": "spotify-beehive", "browser": "com.webos.app.browser"}
        aid = ids.get(app_name.lower())
        if not aid:
            return False, "Aplicație necunoscută LG"
        port = int(tv.get("port", 3000))
        reg = {"type": "register", "id": "reg1", "payload": {"client-key": tv.get("client_key", "")}}
        launch = {"type": "request", "id": "l1", "uri": "ssap://system.launcher/launch", "payload": {"id": aid}}
        ws_send_recv(ip, port, "/", [reg, launch], use_ssl=(port == 3001))
        return True, f"LG app {app_name}"

    return False, "Nesuportat"


def main():
    cmd = sys.argv[1] if len(sys.argv) > 1 else "status"
    if cmd == "scan":
        found = scan_wifi()
        print(f"Am descoperit {len(found)} televizoare Smart pe Wi-Fi.")
        for t in found:
            print(f" • {t['name']} [{t['brand']}] IP={t['ip']} MAC={t.get('mac','?')}")
    elif cmd == "list":
        data = load_tvs()
        act = data.get("active", "")
        for t in data.get("tvs", []):
            mark = "★" if t.get("id") == act else "•"
            print(f"{mark} {t['name']} │ {t['brand'].upper()} │ {t['ip']} │ MAC:{t.get('mac','-')} │ {t['id']}")
    elif cmd == "add":
        name, brand, ip, mac, psk = sys.argv[2:7]
        data = load_tvs()
        tvs = [t for t in data.get("tvs", []) if t.get("ip") != ip]
        tv = {"id": ip, "name": name, "brand": brand, "ip": ip, "mac": mac.upper(), "psk": psk or "0000"}
        tvs.insert(0, tv)
        data["tvs"] = tvs
        data["active"] = tv["id"]
        save_tvs(data)
    elif cmd == "set_active":
        tid = sys.argv[2]
        data = load_tvs()
        data["active"] = tid
        save_tvs(data)
    elif cmd == "set_psk":
        psk = sys.argv[2]
        tv, data = get_active_tv()
        if tv:
            tv["psk"] = psk
            save_tvs(data)
    elif cmd == "status":
        tv, data = get_active_tv()
        if not tv:
            print("⚠️  Niciun TV configurat încă.\nApasă 'Scanează Televizoare Smart pe Wi-Fi' sau 'Adaugă TV Manual'.")
            return
        online = check_port(tv["ip"], 80 if tv["brand"] == "sony" else (5555 if tv["brand"] == "android" else (8001 if tv["brand"] == "samsung" else (3000 if tv["brand"] == "lg" else 1925))), 0.25)
        st = "🟢 ONLINE (Conectat Wi-Fi)" if online else "🟡 STANDBY / OFFLINE (Poți porni cu Wake-on-LAN)"
        print(f"📺 TV Activ  : {tv['name']}")
        print(f"🏷️ Marcă     : {tv['brand'].upper()}")
        print(f"🌐 IP        : {tv['ip']} │ MAC: {tv.get('mac') or 'necunoscut'}")
        print(f"📡 Stare     : {st}")
        if tv["brand"] == "sony":
            ck_st = "Cookie PIN salvat ✅" if tv.get("cookie") else "Fără Cookie PIN ⚠️"
            print(f"🔑 Sony Auth : PSK={tv.get('psk', '0000')} │ {ck_st}")
        print(f"💾 Salvat în : {TVS_FILE} ({len(data.get('tvs', []))} TV-uri)")
    elif cmd == "sony_pair_start":
        tv, _ = get_active_tv()
        if not tv:
            print("❌ Niciun TV activ.")
            sys.exit(1)
        ok, msg = sony_pair_start(tv["ip"])
        print(msg)
        sys.exit(0 if ok else 1)
    elif cmd == "sony_pair_finish":
        tv, _ = get_active_tv()
        if not tv:
            print("❌ Niciun TV activ.")
            sys.exit(1)
        ok, msg = sony_pair_finish(tv["ip"], sys.argv[2])
        print(("✓ " if ok else "✗ ") + msg)
        sys.exit(0 if ok else 1)
    elif cmd == "key":
        tv, _ = get_active_tv()
        if not tv:
            print("❌ Niciun TV activ.")
            sys.exit(1)
        ok, msg = cmd_key(tv, sys.argv[2])
        print(("✓ " if ok else "✗ ") + msg)
    elif cmd == "text":
        tv, _ = get_active_tv()
        if not tv:
            print("❌ Niciun TV activ.")
            sys.exit(1)
        ok, msg = cmd_text(tv, sys.argv[2])
        print(("✓ " if ok else "✗ ") + msg)
    elif cmd == "app":
        tv, _ = get_active_tv()
        if not tv:
            print("❌ Niciun TV activ.")
            sys.exit(1)
        ok, msg = cmd_app(tv, sys.argv[2])
        print(("✓ " if ok else "✗ ") + msg)


if __name__ == "__main__":
    main()
