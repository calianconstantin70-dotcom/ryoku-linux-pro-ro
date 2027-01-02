#!/usr/bin/env python3
"""Helper meteo stil telefon (Samsung Weather) pentru ryoku-vreme."""
import datetime
import json
import math
import os
import sys
import time
import urllib.parse
import urllib.request

STATE_DIR = os.path.expanduser("~/.local/state/ryoku-vreme")
FAV_FILE = os.path.join(STATE_DIR, "favorites.json")
CACHE_DIR = os.path.join(STATE_DIR, "cache")
os.makedirs(CACHE_DIR, exist_ok=True)

DEFAULT_FAVS = [
    {"name": "Valea Budului", "admin": "Mărgineni, Bacău", "country": "România", "lat": 46.5962, "lon": 26.81901, "tz": "Europe/Bucharest"},
    {"name": "Mărgineni", "admin": "Bacău", "country": "România", "lat": 46.5876, "lon": 26.85095, "tz": "Europe/Bucharest"},
    {"name": "Bacău", "admin": "Bacău", "country": "România", "lat": 46.5670, "lon": 26.9150, "tz": "Europe/Bucharest"},
    {"name": "Grays", "admin": "Essex, England", "country": "United Kingdom", "lat": 51.4754, "lon": 0.3249, "tz": "Europe/London"},
]

WMO_RO = {
    0: ("☀️ ", "Cer senin"),
    1: ("🌤️ ", "Predominant senin"),
    2: ("⛅ ", "Parțial noros"),
    3: ("☁️ ", "Noros / Înnorat"),
    45: ("🌫️ ", "Ceață"),
    48: ("🌫️ ", "Ceață cu chiciură"),
    51: ("🌦️ ", "Burniță slabă"),
    53: ("🌦️ ", "Burniță moderată"),
    55: ("🌧️ ", "Burniță deasă"),
    56: ("🌧️ ", "Burniță înghețată"),
    57: ("🌧️ ", "Burniță înghețată"),
    61: ("🌦️ ", "Ploaie slabă"),
    63: ("🌧️ ", "Ploaie moderată"),
    65: ("🌧️ ", "Ploaie torențială"),
    66: ("🧊 ", "Ploaie înghețată"),
    67: ("🧊 ", "Ploaie înghețată"),
    71: ("🌨️ ", "Ninsoare slabă"),
    73: ("🌨️ ", "Ninsoare moderată"),
    75: ("❄️ ", "Ninsoare abundentă"),
    77: ("❄️ ", "Grăunți de zăpadă"),
    80: ("🌦️ ", "Averse slabe"),
    81: ("🌧️ ", "Averse moderate"),
    82: ("⛈️ ", "Averse puternice"),
    85: ("🌨️ ", "Averse de ninsoare"),
    86: ("❄️ ", "Ninsoare puternică"),
    95: ("⛈️ ", "Furtună electrică"),
    96: ("⛈️ ", "Furtună cu grindină"),
    99: ("⛈️ ", "Furtună cu grindină"),
}

DIRS_RO = ["N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE", "S", "SSV", "SV", "VSV", "V", "VNV", "NV", "NNV"]

# ANSI Culori pentru afișaj stil aplicație telefon
RST = "\033[0m"
BOLD = "\033[1m"
DIM = "\033[2m"
CYAN = "\033[38;5;81m"
BLUE = "\033[38;5;75m"
YELLOW = "\033[38;5;221m"
ORANGE = "\033[38;5;208m"
GREEN = "\033[38;5;114m"
RED = "\033[38;5;203m"
GRAY = "\033[38;5;244m"
WHITE = "\033[38;5;255m"


def temp_color(t):
    if t is None:
        return WHITE
    v = float(t)
    if v <= 0:
        return BLUE
    if v <= 10:
        return CYAN
    if v <= 20:
        return GREEN
    if v <= 28:
        return YELLOW
    return ORANGE


def wmo_info(code):
    return WMO_RO.get(int(code) if code is not None else -1, ("🌡️ ", "Necunoscut"))


def wind_dir_ro(deg):
    if deg is None:
        return "?"
    return DIRS_RO[int((deg + 11.25) / 22.5) % 16]


def moon_phase_ro():
    ref = datetime.datetime(2000, 1, 6, 18, 14, tzinfo=datetime.timezone.utc)
    now = datetime.datetime.now(datetime.timezone.utc)
    synodic = 29.53058867
    age = ((now - ref).total_seconds() / 86400.0) % synodic
    illum = int(round((1 - math.cos(2 * math.pi * (age / synodic))) * 50))
    if age < 1.85:
        icon, name = "🌑", "Lună Nouă"
    elif age < 5.54:
        icon, name = "🌒", "Semilună în creștere"
    elif age < 9.23:
        icon, name = "🌓", "Primul Pătrar"
    elif age < 12.92:
        icon, name = "🌔", "Giboasă în creștere"
    elif age < 16.61:
        icon, name = "🌕", "Lună Plină"
    elif age < 20.30:
        icon, name = "🌖", "Giboasă în descreștere"
    elif age < 23.99:
        icon, name = "🌗", "Ultimul Pătrar"
    elif age < 27.68:
        icon, name = "🌘", "Semilună în descreștere"
    else:
        icon, name = "🌑", "Lună Nouă"
    return icon, name, illum


def aqi_bar(eu_aqi):
    if eu_aqi is None:
        return f"{GRAY}Indisponibil{RST}"
    v = float(eu_aqi)
    blocks = max(1, min(10, int(round(v / 12))))
    if v <= 20:
        col, lbl = GREEN, "Excelent"
    elif v <= 40:
        col, lbl = GREEN, "Bun"
    elif v <= 60:
        col, lbl = YELLOW, "Moderat"
    elif v <= 80:
        col, lbl = ORANGE, "Poluat"
    else:
        col, lbl = RED, "Ridicat"
    bar = col + ("█" * blocks) + GRAY + ("░" * (10 - blocks)) + RST
    return f"[{bar}] {int(v)} ({lbl})"


def pollen_bar(val):
    v = float(val or 0)
    blocks = 0 if v < 0.5 else max(1, min(8, int(round(math.log1p(v) * 1.4))))
    if v < 1:
        col, lbl = GREEN, "Foarte scăzut"
    elif v < 15:
        col, lbl = GREEN, "Scăzut"
    elif v < 50:
        col, lbl = YELLOW, "Moderat"
    elif v < 150:
        col, lbl = ORANGE, "Ridicat"
    else:
        col, lbl = RED, "Foarte ridicat"
    bar = col + ("█" * blocks) + GRAY + ("░" * (8 - blocks)) + RST
    return f"[{bar}] {v:.1f} ({lbl})"


def load_favs():
    if not os.path.exists(FAV_FILE):
        save_favs(DEFAULT_FAVS)
    with open(FAV_FILE, encoding="utf-8") as fh:
        return json.load(fh)


def save_favs(favs):
    with open(FAV_FILE, "w", encoding="utf-8") as fh:
        json.dump(favs, fh, ensure_ascii=False, indent=2)


def fetch_json(url, timeout=8):
    req = urllib.request.Request(url, headers={"User-Agent": "ryoku-vreme/2.0 github.com/ryoku"})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        return json.loads(resp.read().decode("utf-8"))


def get_weather(lat, lon, tz="auto"):
    key = f"{float(lat):.4f}_{float(lon):.4f}_v2"
    cpath = os.path.join(CACHE_DIR, f"{key}.json")
    if os.path.exists(cpath) and (time.time() - os.path.getmtime(cpath) < 480):
        with open(cpath, encoding="utf-8") as fh:
            return json.load(fh)

    w_url = (
        f"https://api.open-meteo.com/v1/forecast?"
        f"latitude={lat}&longitude={lon}"
        f"&models=best_match"
        f"&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,precipitation,weather_code,pressure_msl,wind_speed_10m,wind_direction_10m,wind_gusts_10m"
        f"&hourly=temperature_2m,apparent_temperature,precipitation_probability,precipitation,weather_code,dew_point_2m,visibility,uv_index,wind_speed_10m"
        f"&daily=weather_code,temperature_2m_max,temperature_2m_min,sunrise,sunset,uv_index_max,precipitation_sum,precipitation_probability_max,wind_speed_10m_max"
        f"&timezone={urllib.parse.quote(tz)}&forecast_days=15"
    )
    aq_url = (
        f"https://air-quality-api.open-meteo.com/v1/air-quality?"
        f"latitude={lat}&longitude={lon}"
        f"&current=european_aqi,us_aqi,pm10,pm2_5,alder_pollen,birch_pollen,grass_pollen,mugwort_pollen,olive_pollen,ragweed_pollen"
        f"&timezone={urllib.parse.quote(tz)}"
    )
    w_data = fetch_json(w_url)
    try:
        aq_data = fetch_json(aq_url)
    except Exception:
        aq_data = {}

    metno_temp = None
    try:
        m_url = f"https://api.met.no/weatherapi/locationforecast/2.0/compact?lat={float(lat):.4f}&lon={float(lon):.4f}"
        m_data = fetch_json(m_url, timeout=4)
        ts0 = m_data["properties"]["timeseries"][0]["data"]["instant"]["details"]
        metno_temp = ts0.get("air_temperature")
    except Exception:
        pass

    bundle = {"weather": w_data, "air": aq_data, "metno_temp": metno_temp, "fetched_at": int(time.time())}
    with open(cpath, "w", encoding="utf-8") as fh:
        json.dump(bundle, fh, ensure_ascii=False)
    return bundle


def current_hour_index(hourly_times, current_time):
    target = current_time[:13]
    for i, t in enumerate(hourly_times):
        if t.startswith(target):
            return i
    return 0


def temp_range_bar(lo, hi, g_lo, g_hi, width=12):
    span = max(1.0, g_hi - g_lo)
    s = int(round((lo - g_lo) / span * (width - 1)))
    e = int(round((hi - g_lo) / span * (width - 1)))
    s = max(0, min(width - 1, s))
    e = max(s, min(width - 1, e))
    chars = []
    for i in range(width):
        if s <= i <= e:
            t_here = g_lo + (i / max(1, width - 1)) * span
            chars.append(f"{temp_color(t_here)}━{RST}")
        else:
            chars.append(f"{GRAY}─{RST}")
    return "".join(chars)


def format_phone_preview(loc, bundle):
    w = bundle["weather"]
    aq = bundle.get("air", {}).get("current", {})
    cur = w.get("current", {})
    hr = w.get("hourly", {})
    dy = w.get("daily", {})

    idx = current_hour_index(hr.get("time", []), cur.get("time", ""))
    icon, desc = wmo_info(cur.get("weather_code"))
    temp = cur.get("temperature_2m", 0)
    app = cur.get("apparent_temperature", 0)
    tmin = dy.get("temperature_2m_min", [0])[0]
    tmax = dy.get("temperature_2m_max", [0])[0]
    sunrise = (dy.get("sunrise", [""])[0] or "")[-5:]
    sunset = (dy.get("sunset", [""])[0] or "")[-5:]
    uv_now = (hr.get("uv_index") or ["?"])[idx] if idx < len(hr.get("uv_index", [])) else "?"
    uv_max = (dy.get("uv_index_max") or ["?"])[0]
    dew = (hr.get("dew_point_2m") or ["?"])[idx] if idx < len(hr.get("dew_point_2m", [])) else "?"
    vis_m = (hr.get("visibility") or [None])[idx] if idx < len(hr.get("visibility", [])) else None
    vis_km = f"{vis_m/1000:.1f} km" if isinstance(vis_m, (int, float)) else "N/A"
    m_icon, m_name, m_illum = moon_phase_ro()

    tcol = temp_color(temp)
    metno = bundle.get("metno_temp")
    metno_str = f" │ MET Norway: {metno:.1f}°C" if isinstance(metno, (int, float)) else ""

    lines = [
        f"{BOLD}{WHITE}📍 {loc['name']}{RST} {GRAY}({loc.get('admin','')}, {loc.get('country','')}){RST}",
        f"{GRAY}──────────────────────────────────────────────────────────────{RST}",
        f"  {icon}  {BOLD}{tcol}{temp:.1f}°C{RST}   {BOLD}{WHITE}{desc}{RST}",
        f"       {CYAN}Se simte ca: {app:.1f}°C{RST}  │  ↑ {temp_color(tmax)}{tmax:.1f}°{RST} / ↓ {temp_color(tmin)}{tmin:.1f}°{metno_str}",
        "",
        f"{BOLD}{CYAN}⏰ URMĂTOARELE ORE (ca pe telefon){RST}",
    ]

    # Bandă orară orizontală (8 ore)
    times = hr.get("time", [])
    h_head, h_ico, h_tmp, h_pop = [], [], [], []
    for k in range(idx, min(idx + 8, len(times))):
        hh = times[k][11:16]
        ic, _ = wmo_info(hr["weather_code"][k])
        tp = hr["temperature_2m"][k]
        pp = hr["precipitation_probability"][k]
        h_head.append(f"{GRAY}{hh:^7}{RST}")
        h_ico.append(f"  {ic} ")
        h_tmp.append(f"{temp_color(tp)}{tp:>5.1f}° {RST}")
        h_pop.append(f"{BLUE}{pp:>3}%💧 {RST}")
    lines.extend(["  " + "".join(h_head), "  " + "".join(h_ico), "  " + "".join(h_tmp), "  " + "".join(h_pop), ""])

    # Card 5 zile rapid + bare temperatură
    d_times = dy.get("time", [])[:6]
    if d_times:
        g_lo = min(dy["temperature_2m_min"][:6])
        g_hi = max(dy["temperature_2m_max"][:6])
        days_ro = ["Lun", "Mar", "Mie", "Joi", "Vin", "Sâm", "Dum"]
        lines.append(f"{BOLD}{CYAN}📅 PROGNOZĂ RAPIDĂ (ENTER = 48 Ore & 15 Zile Complet){RST}")
        for i, dstr in enumerate(d_times):
            z = "Azi" if i == 0 else days_ro[datetime.date.fromisoformat(dstr).weekday()]
            ic, _ = wmo_info(dy["weather_code"][i])
            lo = dy["temperature_2m_min"][i]
            hi = dy["temperature_2m_max"][i]
            pp = dy["precipitation_probability_max"][i]
            bar = temp_range_bar(lo, hi, g_lo, g_hi, 12)
            lines.append(f"  {WHITE}{z:<4}{RST} {ic} {BLUE}{pp:>2}%💧{RST} {temp_color(lo)}{lo:>4.0f}°{RST} {bar} {temp_color(hi)}{hi:>4.0f}°C{RST}")
        lines.append("")

    tree_p = max(float(aq.get("alder_pollen") or 0), float(aq.get("birch_pollen") or 0), float(aq.get("olive_pollen") or 0))
    grass_p = float(aq.get("grass_pollen") or 0)
    rag_p = max(float(aq.get("ragweed_pollen") or 0), float(aq.get("mugwort_pollen") or 0))

    lines.extend([
        f"{BOLD}{CYAN}📊 DETALII ATMOSFERICE (SAMSUNG WEATHER STYLE){RST}",
        f"  💧 Umiditate  : {WHITE}{cur.get('relative_humidity_2m','?')}%{RST}        🌫️ Punct rouă  : {WHITE}{dew}°C{RST}",
        f"  💨 Vânt       : {WHITE}{cur.get('wind_speed_10m','?')} km/h {wind_dir_ro(cur.get('wind_direction_10m'))}{RST}  🧭 Presiune    : {WHITE}{cur.get('pressure_msl','?')} mb{RST}",
        f"  ☀️ Indice UV  : {WHITE}{uv_now} (Max {uv_max}){RST}   👁️ Vizibilitate: {WHITE}{vis_km}{RST}",
        f"  🌅 Răsărit/Apus: {WHITE}{sunrise} / {sunset}{RST}   {m_icon} Lună: {WHITE}{m_name} ({m_illum}%){RST}",
        f"  🌿 Aer (ICA)  : {aqi_bar(aq.get('european_aqi'))} │ PM2.5: {aq.get('pm2_5','?')} µg/m³",
        f"  🌾 Polen      : Copaci {tree_p:.1f} │ Iarbă {grass_p:.1f} │ Ambrozie {rag_p:.1f}",
    ])
    return "\n".join(lines)


def format_hourly_48(loc, bundle):
    w = bundle["weather"]
    cur = w.get("current", {})
    hr = w.get("hourly", {})
    times = hr.get("time", [])
    start = current_hour_index(times, cur.get("time", ""))
    out = [
        f"{BOLD}{CYAN}⏰ PROGNOZĂ PE 48 DE ORE — {loc['name']}{RST}",
        f"{GRAY}{'─'*70}{RST}",
        f"{'Data / Ora':<17} {'Stare':<23} {'Temp':>6} {'Simț':>6} {'Ploaie':>7} {'Vânt':>9} {'UV':>4}",
        f"{GRAY}{'─'*70}{RST}",
    ]
    for i in range(start, min(start + 48, len(times))):
        t = times[i].replace("T", " ")
        ic, desc = wmo_info(hr["weather_code"][i])
        temp = hr["temperature_2m"][i]
        app = hr["apparent_temperature"][i]
        pop = hr["precipitation_probability"][i]
        wnd = hr["wind_speed_10m"][i]
        uv = hr["uv_index"][i]
        out.append(f"{t:<17} {ic} {desc[:19]:<20} {temp_color(temp)}{temp:>5.1f}°{RST} {app:>5.1f}° {BLUE}{str(pop)+'%':>6}{RST} {wnd:>6.1f}km/h {uv:>4.1f}")
    return "\n".join(out)


def format_daily_15(loc, bundle):
    dy = bundle["weather"].get("daily", {})
    times = dy.get("time", [])[:15]
    g_lo = min(dy["temperature_2m_min"][:15]) if times else 0
    g_hi = max(dy["temperature_2m_max"][:15]) if times else 10
    days_ro = ["Lun", "Mar", "Mie", "Joi", "Vin", "Sâm", "Dum"]
    out = [
        f"{BOLD}{CYAN}📅 PROGNOZĂ PE 15 ZILE — {loc['name']}{RST}",
        f"{GRAY}{'─'*78}{RST}",
    ]
    for i, dstr in enumerate(times):
        dt = datetime.date.fromisoformat(dstr)
        zname = "Azi " if i == 0 else days_ro[dt.weekday()] + " "
        ic, desc = wmo_info(dy["weather_code"][i])
        lo = dy["temperature_2m_min"][i]
        hi = dy["temperature_2m_max"][i]
        pop = dy["precipitation_probability_max"][i]
        psum = dy["precipitation_sum"][i]
        wmax = dy["wind_speed_10m_max"][i]
        bar = temp_range_bar(lo, hi, g_lo, g_hi, 14)
        out.append(f"{zname}{dstr}  {ic} {desc[:18]:<18} {BLUE}{pop:>3}%💧({psum:.1f}mm){RST} {temp_color(lo)}{lo:>4.0f}°{RST} {bar} {temp_color(hi)}{hi:>4.0f}°C{RST}  💨{wmax:>4.0f}km/h")
    return "\n".join(out)


def format_air_pollen(loc, bundle):
    aq = bundle.get("air", {}).get("current", {})
    m_icon, m_name, m_illum = moon_phase_ro()
    return "\n".join([
        f"{BOLD}{CYAN}🌿 CALITATE AER (ICA), POLEN & LUNĂ — {loc['name']}{RST}",
        f"{GRAY}{'─'*64}{RST}",
        f"🫁 Indice European ICA  : {aqi_bar(aq.get('european_aqi'))}",
        f"🇺🇸 Indice US AQI        : {aq.get('us_aqi','?')}",
        f"🌫️ Particule PM2.5      : {aq.get('pm2_5','?')} µg/m³",
        f"🌫️ Particule PM10       : {aq.get('pm10','?')} µg/m³",
        "",
        f"{BOLD}🌾 Nivel Polen (grains/m³):{RST}",
        f"   • Arin (Alder)       : {pollen_bar(aq.get('alder_pollen'))}",
        f"   • Mesteacăn (Birch)  : {pollen_bar(aq.get('birch_pollen'))}",
        f"   • Iarbă (Grass)      : {pollen_bar(aq.get('grass_pollen'))}",
        f"   • Pelin (Mugwort)    : {pollen_bar(aq.get('mugwort_pollen'))}",
        f"   • Ambrozie (Ragweed) : {pollen_bar(aq.get('ragweed_pollen'))}",
        f"   • Măslin (Olive)     : {pollen_bar(aq.get('olive_pollen'))}",
        "",
        f"{m_icon} Faza Lunii astăzi    : {m_name} ({m_illum}% iluminată)",
    ])


def find_loc(lat, lon):
    for f in load_favs():
        if abs(float(f["lat"]) - float(lat)) < 0.002 and abs(float(f["lon"]) - float(lon)) < 0.002:
            return f
    return {"name": f"{lat},{lon}", "admin": "", "country": "", "lat": float(lat), "lon": float(lon), "tz": "auto"}


def main():
    cmd = sys.argv[1] if len(sys.argv) > 1 else "list"
    if cmd == "list":
        for i, f in enumerate(load_favs()):
            star = "★" if i == 0 else "•"
            print(f"{star} {f['name']} │ {f.get('admin','')}, {f.get('country','')} │ {f['lat']},{f['lon']}")
    elif cmd == "preview":
        coords = sys.argv[2]
        lat, lon = coords.split(",")
        loc = find_loc(lat, lon)
        bundle = get_weather(float(lat), float(lon), loc.get("tz", "auto"))
        print(format_phone_preview(loc, bundle))
    elif cmd == "view":
        mode, lat, lon, name, admin, country, tz = sys.argv[2:9]
        loc = find_loc(lat, lon)
        if name:
            loc = {"name": name, "admin": admin, "country": country, "lat": float(lat), "lon": float(lon), "tz": loc.get("tz", tz or "auto")}
        bundle = get_weather(float(lat), float(lon), loc.get("tz", "auto"))
        if mode == "summary":
            print(format_phone_preview(loc, bundle))
        elif mode == "hourly":
            print(format_hourly_48(loc, bundle))
        elif mode == "daily":
            print(format_daily_15(loc, bundle))
        elif mode == "air":
            print(format_air_pollen(loc, bundle))
        elif mode == "full":
            print(format_phone_preview(loc, bundle))
            print("\n")
            print(format_air_pollen(loc, bundle))
            print("\n")
            print(format_hourly_48(loc, bundle))
            print("\n")
            print(format_daily_15(loc, bundle))
    elif cmd == "search":
        q = sys.argv[2]
        url = f"https://geocoding-api.open-meteo.com/v1/search?name={urllib.parse.quote(q)}&count=15&language=ro&format=json"
        data = fetch_json(url)
        for r in data.get("results", []):
            adm = ", ".join([x for x in [r.get("admin2"), r.get("admin1")] if x])
            print(f"{r['name']} │ {adm}, {r.get('country','')} │ {r['latitude']},{r['longitude']},{r.get('timezone','auto')}")
    elif cmd == "add_fav":
        name, admin, country, lat, lon, tz = sys.argv[2:8]
        favs = load_favs()
        entry = {"name": name, "admin": admin, "country": country, "lat": float(lat), "lon": float(lon), "tz": tz}
        favs = [f for f in favs if not (f["name"] == name and abs(f["lat"] - float(lat)) < 0.01)]
        favs.append(entry)
        save_favs(favs)
    elif cmd == "set_default":
        lat, lon = float(sys.argv[2]), float(sys.argv[3])
        favs = load_favs()
        for i, f in enumerate(favs):
            if abs(f["lat"] - lat) < 0.002 and abs(f["lon"] - lon) < 0.002:
                item = favs.pop(i)
                favs.insert(0, item)
                save_favs(favs)
                break
    elif cmd == "del_fav":
        lat, lon = float(sys.argv[2]), float(sys.argv[3])
        favs = [f for f in load_favs() if not (abs(f["lat"] - lat) < 0.002 and abs(f["lon"] - lon) < 0.002)]
        if favs:
            save_favs(favs)


if __name__ == "__main__":
    main()
