#!/usr/bin/env python3
"""Asigură prezența celor 4 bare/subshell-uri native RO în Shells.qml și shells.json fără scrieri inutile."""
import json
import pathlib

HOME = pathlib.Path.home()
BARS = [
    ("noctalia-ro", "Stil Noctalia (Minimal Glass)", "Bară plutitoare Minimal Glass & Capsulă, media animat și panou rapid RO"),
    ("cyber-litic-ro", "Stil Cyber/Litic Pro (Telemetry)", "Bară Litic cu margini drepte, riglă tehnică și telemetrie live AppleSMC & RX 580X"),
    ("dynamic-liquid-ro", "Ryoku Dynamic Island & Liquid Glass", "Insulă dinamică interactivă Quickshell GPU cu luciu lichid, audio, AI și TV Sony"),
    ("hyperion-command-ro", "Ryoku Hyperion Command Bar", "Bară Pro 5K all-in-one: ferestre live, Gaming FPS Maxim, SSD 4TB, VRAM și OmaTools"),
]
IDS = {b[0] for b in BARS}

shells_json = HOME / ".local/state/ryoku/store/shells.json"
if shells_json.exists():
    raw = shells_json.read_text(encoding="utf-8")
    d = json.loads(raw)
    items = [it for it in d.get("items", []) if it.get("id") not in IDS]
    for cid, cname, csum in BARS:
        items.append({
            "id": cid, "category": "subshells", "source": "shipped",
            "name": cname, "version": "1.0.0", "summary": csum,
            "dir": f"subshells/{cid}", "entry": f"subshells/{cid}/qml/Scene.qml",
            "inUse": False, "prepared": True, "standaloneBar": True,
            "componentsOnly": False, "frameHost": "each", "owns": [],
            "ownsSetting": {}, "modules": [], "settings": {},
            "provides": {"dock": [], "launcher": [], "desktopWidgets": []},
            "lifecycle": {}, "runtime": {},
        })
    d["items"] = items
    new_raw = json.dumps(d, indent=2, ensure_ascii=False)
    if raw != new_raw:
        shells_json.write_text(new_raw, encoding="utf-8")

shells_qml = HOME / ".config/quickshell/shell/services/Shells.qml"
if shells_qml.exists():
    txt = shells_qml.read_text(encoding="utf-8")
    if '"noctalia-ro"' not in txt and "items: [" in txt:
        snippet = "items: [\n" + "\n".join(
            f'            {{ id: "{cid}", category: "subshells", source: "shipped", name: "{cname}", version: "1.0.0", summary: "{csum}", dir: "subshells/{cid}", entry: "subshells/{cid}/qml/Scene.qml", inUse: false, prepared: true, standaloneBar: true, componentsOnly: false, frameHost: "each", owns: [], ownsSetting: ({{}}), modules: [], settings: ({{}}), provides: ({{ dock: [], launcher: [], desktopWidgets: [] }}), lifecycle: ({{}}), runtime: ({{}}) }},'
            for cid, cname, csum in BARS
        )
        shells_qml.write_text(txt.replace("items: [", snippet, 1), encoding="utf-8")
