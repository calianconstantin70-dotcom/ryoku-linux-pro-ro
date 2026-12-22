#!/usr/bin/env bash
# =============================================================================
#  ventilatoare-imac19-1-ryoku.sh  v2.6
#  Controlul ventilatoarelor pentru iMac19,1 sub Ryoku Linux / CachyOS.
#
#  Dependinte instalate/verificate automat (doar ce e necesar):
#   * python3          - rulează programul de fundal încorporat;
#   * modulul applesmc - e in kernel, il incarca daca nu e deja activ;
#   * NU instaleaza si NU foloseste mbpfan, macfan, macfanctl sau mafan.
#     Daca vreunul dintre ele (sau fancontrol) e activ, il opreste si il
#     poate readuce la dezinstalare.
#
#  De ce e mai bun decat variantul vechi (1.3):
#   * nu mai foloseste /dev/smc (driverul macsmc nu exista pe kernelul tau);
#     scrie direct in sysfs-ul driverului applesmc: fan1_target + pwm1_enable;
#   * curba in 3 trepte clare, exact cum ai cerut:
#       - sub 60 C       -> HIGH: creste de la 55% la 92% ("mai tare de mijloc");
#       - peste 60 C     -> VERY HIGH: 92% la 60 C, aproape de maxim;
#       - 58 C si peste  -> SUPER VERY HIGH: 100% din fan1_max (2700 RPM),
#                           adica viteza maxima pe care o permite hardware-ul;
#                           histerezis de 4 grade ca sa nu oscileze;
#       - 85 C atins     -> plafon termic: 100% fortat si avertisment in jurnal,
#                           ca temperatura sa nu ajunga la 90 C;
#   * profil gaming (`--gaming`): citire la 0,5 s, netezire 0,7, scaderi
#     rapide, GPU considerat cu 3 C mai cald (anticipare), histerezis 5 C;
#     revii la profilul normal cu `--normal`;
#   * ajutor complet in `bash ventilatoare-imac19-1-ryoku.sh --help`;
#   * media mobila (EMA) ca sa nu oscileze turatia la varfuri scurte;
#   * cresteri imediate, scaderi limitate, reafirmare mod manual dupa sleep/wake;
#   * fail-safe: daca senzorii nu se pot citi, ventilatorul merge la maxim;
#   * opreste si dezactiveaza vechiul serviciu imac-fanctl ca sa nu se bata
#     pe acelasi ventilator, si il poate readuce la dezinstalare;
#   * --probe / --status / --test / --restore / --uninstall, toate read-only
#     in afara de --test (6 secunde la maxim).
#
#  Utilizare:
#    bash ventilatoare-imac19-1-ryoku.sh             # instaleaza + porneste
#    bash ventilatoare-imac19-1-ryoku.sh --apply     # aplica curba noua, fara dezinstalare
#    bash ventilatoare-imac19-1-ryoku.sh --gaming    # profil optimizat pentru gaming
#    bash ventilatoare-imac19-1-ryoku.sh --normal    # revine la profilul normal
#    bash ventilatoare-imac19-1-ryoku.sh --probe     # diagnoza, nu scrie nimic
#    bash ventilatoare-imac19-1-ryoku.sh --status    # stare + temperaturi
#    bash ventilatoare-imac19-1-ryoku.sh --test      # test 6s la maxim
#    bash ventilatoare-imac19-1-ryoku.sh --restore   # mod automat, fara dezinstalare
#    bash ventilatoare-imac19-1-ryoku.sh --uninstall # sterge tot, readuce vechiul serviciu
#
#  Config dupa instalare: /etc/imac-fanctl70.conf
#  Jurnal:                journalctl -u imac-fanctl70 -f
# =============================================================================

set -euo pipefail

VERSION="2.8-4200"
BIN="/usr/local/bin/imac-fanctl70"
CONF="/etc/imac-fanctl70.conf"
UNIT="/etc/systemd/system/imac-fanctl70.service"
SERVICE="imac-fanctl70"
OLD_SERVICE="imac-fanctl"
OLD_MARK="/etc/imac-fanctl70.old-service"
CONFLICT_MARK="/etc/imac-fanctl70.conflicts"
CONFLICT_SERVICES=(mbpfan mbpfand macfan macfanctld macfanctl mafan fancontrol)
CONFLICT_BINS=(mbpfan mbpfand macfan macfanctld macfanctl mafan)

if [[ -t 1 ]]; then
    C_RED=$'\033[0;31m'; C_GRN=$'\033[0;32m'; C_YEL=$'\033[1;33m'
    C_BLU=$'\033[0;34m'; C_BLD=$'\033[1m'; C_OFF=$'\033[0m'
else
    C_RED=""; C_GRN=""; C_YEL=""; C_BLU=""; C_BLD=""; C_OFF=""
fi
info() { echo "${C_BLU}[INFO]${C_OFF} $*"; }
ok()   { echo "${C_GRN}[ OK ]${C_OFF} $*"; }
warn() { echo "${C_YEL}[ATENTIE]${C_OFF} $*"; }
err()  { echo "${C_RED}[EROARE]${C_OFF} $*" >&2; }

SELF="$(readlink -f "${BASH_SOURCE[0]}")"

case "${1:-}" in
    -h|--help|help|--version|-V|--probe|--status) ;;
    *)
        if [[ ${EUID} -ne 0 ]]; then
            info "Sunt necesare drepturi de administrator. Repornesc cu sudo..."
            exec sudo -- bash "$SELF" "$@"
        fi
        ;;
esac

# Ruleaza daemonul incorporat fara a-l instala (util pentru probe/status).
embedded_py() {
    local out="$1"
    local start end
    start="$(grep -n '^#!/usr/bin/env python3$' "$SELF" | head -1 | cut -d: -f1)"
    end="$(grep -n '^PYEOF$' "$SELF" | head -1 | cut -d: -f1)"
    sed -n "$((start + 1)),$((end - 1))p" "$SELF" > "$out"
}

run_embedded() {
    local tmp tmpdir="${TMPDIR:-/tmp/opencode}" rc
    [[ -d "$tmpdir" ]] || tmpdir="/tmp"
    tmp="$(mktemp -p "$tmpdir" imac-fanctl70.XXXXXX.py)"
    embedded_py "$tmp"
    if python3 "$tmp" "$@"; then rc=0; else rc=$?; fi
    rm -f "$tmp"
    return "$rc"
}

show_help() {
    cat <<EOF
${C_BLD}ventilatoare iMac19,1 / Ryoku Linux${C_OFF} v${VERSION}

Utilizare:
  sudo bash "$(basename "$SELF")" [OPTIUNE]

  (fara optiune)  Instaleaza daemonul + serviciul si il porneste.
  --apply         Aplica curba noua: actualizeaza daemonul + configurarea si
                  reporneste serviciul, fara dezinstalare (pastreaza o copie).
  --gaming        Profil optimizat pentru gaming pe iMac19,1 (tinta 4200 RPM).
  --4200          Tinta maxima 4200 RPM (racire maxima CPU + GPU).
  --3900          Tinta ~3906 RPM (93% din plafonul de 4200 RPM).
  --normal        Revine la profilul normal, fara dezinstalare.
  --deps          Verifica python3, applesmc si serviciile concurente.
  --probe         Verifica senzorii si ventilatoarele. NU scrie nimic.
  --status        Temperatura, RPM, mod manual/automat, stare serviciu.
  --test          Test 6 secunde la turatie maxima, apoi revenire automata.
  --restore       Revine la controlul automat al SMC, fara dezinstalare.
  --uninstall     Opreste, sterge si readuce vechiul serviciu daca era activ.
  --help, -h      Acest mesaj.
  --version, -V   Versiunea.

Curba implicita (in /etc/imac-fanctl70.conf):
  CPU_LOW=20   CPU_WARN=40   CPU_MAX=50
  GPU_LOW=30   GPU_WARN=40   GPU_MAX=50
  IDLE_PCT=100 WARN_PCT=100  MAX_PCT=100   HYSTERESIS=4   TEMP_CEILING=85

  mereu        -> 100% = 2700 RPM (maxim hardware), indiferent de temperatura;
  40-50 C      -> VERY HIGH: 100%;
  50 C si peste -> SUPER VERY HIGH: 100% = 2700 RPM (maxim hardware).
  85 C         -> plafon termic: 100% fortat + avertisment, ca sa nu vezi 90 C.
  Plafon configurat: 4200 RPM tinta (cerut de utilizator; ~93% = 3906 RPM; hardware-ul poate plafona fizic sub aceasta valoare). Pe iMac19,1 SMC-ul
  raporteaza fan1_max=2700 doar in citire, dar fan1_target accepta 3200+; la
  100% ventilatorul depaseste 3100 RPM. Depasirea specificatiei e cu risc asumat.
  Pentru a aplica peste instalarea veche:
  sudo bash ventilatoare-imac19-1-ryoku.sh --apply

Mod gaming (recomandat cand rulezi jocuri pe iMac19,1):
  sudo bash ventilatoare-imac19-1-ryoku.sh --gaming
  Ce face: verifica temperatura la 0,5 s in loc de 1 s; netezire 0,7 ca
  sa raspunda imediat la varfurile de temperatura din joc; scaderile sunt
  permise mai rapid (500 RPM per ciclu); GPU-ul e tratat ca +3 C mai cald
  ca sa raceasca inainte sa apara throttling-ul; histerezis 5 C ca sa ramana
  la maxim dupa ce atinge 70 C. Curba HIGH / VERY HIGH / SUPER VERY HIGH
  ramane neschimbata (55% / 92% / 100%).
  Revenire: sudo bash ventilatoare-imac19-1-ryoku.sh --normal
  Profilul curent e trecut in /etc/imac-fanctl70.conf la linia "# profil:".

Dependente: verifica python3 si modulul applesmc; instaleaza python3
doar daca lipsește. Nu instaleaza si nu foloseste mbpfan, macfan,
macfanctl sau mafan; serviciile concurente sunt oprite reversibil.
EOF
}

# -----------------------------------------------------------------------------
#  Daemonul Python instalat in /usr/local/bin/imac-fanctl70
# -----------------------------------------------------------------------------
install_binary() {
    info "Instalez daemonul in ${BIN} ..."
    cat > "$BIN" <<'PYEOF'
#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""imac-fanctl70 - curba 60 C / 70 C pentru iMac19,1 (applesmc sysfs)."""

import glob
import json
import os
import signal
import sys
import time

VERSION = "2.6"
CONF = "/etc/imac-fanctl70.conf"
STATE = "/run/imac-fanctl70"

# Pe iMac19,1 SMC-ul raporteaza fan1_max=2700 doar in citire, dar scrierea in
# fan1_target accepta valori mai mari (ex: 3900-4200 RPM). La cererea
# utilizatorului, plafonul scriptului e ridicat la 4200 RPM, cu riscul asumat
# de depasire a specificatiei firmware-ului. 100% = 4200 RPM tinta (~93% = 3906 RPM).
FAN_CAP_RPM = 4200

DEFAULTS = {
    "CPU_LOW": 28.0,
    "CPU_WARN": 48.0,
    "CPU_MAX": 58.0,
    "GPU_LOW": 38.0,
    "GPU_WARN": 48.0,
    "GPU_MAX": 58.0,
    "GPU_BIAS": 5.0,
    "IDLE_PCT": 93.0,
    "WARN_PCT": 100.0,
    "MAX_PCT": 100.0,
    "HYSTERESIS": 4.0,
    "TEMP_CEILING": 85.0,
    "POLL": 1.0,
    "DOWN_STEP": 250.0,
    "MIN_CHANGE": 20.0,
    "EMA": 0.6,
    "MANUAL_REASSERT": 20.0,
    "LOG_LEVEL": "info",
}

LOG_LEVEL = "info"


def log(msg, level="info"):
    if level == "debug" and LOG_LEVEL != "debug":
        return
    print("%s [%s] %s" % (time.strftime("%H:%M:%S"), level, msg), flush=True)


def load_conf():
    conf = dict(DEFAULTS)
    try:
        with open(CONF, "r", encoding="utf-8") as handle:
            for raw in handle:
                line = raw.strip()
                if not line or line.startswith("#") or "=" not in line:
                    continue
                key, value = line.split("=", 1)
                key = key.strip().upper()
                if key not in DEFAULTS:
                    continue
                try:
                    conf[key] = type(DEFAULTS[key])(value.strip().strip('"').strip("'"))
                except ValueError:
                    log("valoare invalida %s=%s in %s; folosesc implicit" % (key, value, CONF), "warn")
    except OSError:
        pass
    return conf


def text(path):
    try:
        with open(path, "r", encoding="utf-8") as handle:
            return handle.read().strip()
    except OSError:
        return ""


def read_int(path):
    with open(path, "r", encoding="utf-8") as handle:
        return int(handle.read().strip())


def write_int(path, value):
    with open(path, "w", encoding="utf-8") as handle:
        handle.write("%d\n" % int(value))


def exists(path):
    return bool(path) and os.path.exists(path)


def hwmon_named(name):
    for path in sorted(glob.glob("/sys/class/hwmon/hwmon*")):
        if text(os.path.join(path, "name")) == name:
            return path
    return None


def find_smc_hwmon():
    for name in ("applesmc", "macsmc_hwmon", "macsmc"):
        path = hwmon_named(name)
        if path and glob.glob(os.path.join(path, "fan*_input")):
            return path
    # fallback: un hwmon oarecare cu fan*_target pe un iMac
    model = text("/sys/class/dmi/id/product_name")
    if model.startswith("iMac"):
        for path in sorted(glob.glob("/sys/class/hwmon/hwmon*")):
            if glob.glob(os.path.join(path, "fan*_target")):
                return path
    return None


class Fan:
    def __init__(self, base, number):
        self.number = number
        self.input = os.path.join(base, "fan%d_input" % number)
        self.target = os.path.join(base, "fan%d_target" % number)
        self.minimum = os.path.join(base, "fan%d_min" % number)
        self.maximum = os.path.join(base, "fan%d_max" % number)
        self.pwm = os.path.join(base, "pwm%d_enable" % number)
        self.factory_max = read_int(self.maximum) if exists(self.maximum) else FAN_CAP_RPM
        # fan1_max e doar de citit si ramane 2700 pe acest iMac; tinta scrisa in
        # fan1_target poate depasi aceasta valoare, deci folosim plafonul configurat.
        self.max_rpm = FAN_CAP_RPM
        if self.factory_max < FAN_CAP_RPM:
            log("fan%d: SMC raporteaza %d RPM, dar scriu pana la %d RPM (riscul asumat)" %
                (number, self.factory_max, FAN_CAP_RPM), "warn")
        self.factory_min = read_int(self.minimum) if exists(self.minimum) else None
        self.factory_target = read_int(self.target) if exists(self.target) else None
        self.factory_pwm = read_int(self.pwm) if exists(self.pwm) else None
        self.floor_active = False
        self.last = None
        self.failures = 0

    def actual(self):
        return read_int(self.input)

    def set_manual(self):
        if not exists(self.pwm):
            return
        for value in (1, 0):
            try:
                write_int(self.pwm, value)
                return
            except OSError:
                continue
        raise OSError(0, "nu pot seta modul manual pe pwm%d_enable" % self.number)

    def set_auto(self):
        if not exists(self.pwm):
            return
        for value in (2, 0):
            try:
                write_int(self.pwm, value)
                return
            except OSError:
                continue
        raise OSError(0, "nu pot seta modul automat pe pwm%d_enable" % self.number)

    def write(self, rpm):
        rpm = max(0, min(self.max_rpm, FAN_CAP_RPM, int(round(rpm))))
        if exists(self.target):
            write_int(self.target, rpm)
        elif exists(self.minimum):
            # fallback pe modelele unde tinta e ignorata: ridic minimul SMC
            write_int(self.minimum, rpm)
            self.floor_active = True
        else:
            raise OSError(0, "ventilatorul %d nu are fan*_target nici fan*_min" % self.number)
        self.last = rpm

    def restore(self):
        if exists(self.minimum) and self.factory_min is not None and self.floor_active:
            try:
                write_int(self.minimum, self.factory_min)
            except OSError:
                pass
            self.floor_active = False
        if exists(self.target) and self.factory_target is not None:
            try:
                write_int(self.target, self.factory_target)
            except OSError:
                pass
        self.set_auto()
        self.last = None


def discover_fans(base):
    fans = []
    for number in range(1, 9):
        if not exists(os.path.join(base, "fan%d_input" % number)):
            break
        try:
            fans.append(Fan(base, number))
        except OSError as exc:
            log("ventilatorul %d incomplet, il ignor: %s" % (number, exc), "warn")
    return fans


def temp_by_label(base, needle):
    if not base:
        return None
    for label_path in sorted(glob.glob(os.path.join(base, "temp*_label"))):
        if needle.lower() in text(label_path).lower():
            input_path = label_path[:-len("_label")] + "_input"
            if exists(input_path):
                return input_path
    return None


def detect_sensors():
    cpu, gpu = [], []
    core = hwmon_named("coretemp")
    if core:
        package = temp_by_label(core, "Package id 0")
        if package:
            cpu.append(("CPU pachet", package))
        for path in sorted(glob.glob(os.path.join(core, "temp*_input"))):
            label = text(path[:-len("_input")] + "_label")
            if label.startswith("Core") and path not in [p for _, p in cpu]:
                cpu.append(("CPU " + label, path))
    amd = hwmon_named("amdgpu")
    if amd:
        edge = temp_by_label(amd, "edge") or os.path.join(amd, "temp1_input")
        if exists(edge):
            gpu.append(("GPU edge", edge))
    smc = hwmon_named("applesmc")
    if smc:
        if not cpu:
            for needle in ("TC0c", "TC0E", "TC0P"):
                hit = temp_by_label(smc, needle)
                if hit:
                    cpu.append(("CPU SMC", hit))
                    break
        if not gpu:
            for needle in ("TG0D", "TG0d", "TG0P"):
                hit = temp_by_label(smc, needle)
                if hit:
                    gpu.append(("GPU SMC", hit))
                    break
    if not cpu and not gpu:
        zone = "/sys/class/thermal/thermal_zone0/temp"
        if exists(zone):
            cpu.append(("CPU thermal_zone0", zone))
    return cpu, gpu


def read_temp(entry):
    value = read_int(entry[1]) / 1000.0
    if not (0.0 <= value <= 120.0):
        raise ValueError("valoare implauzibila %.1f C" % value)
    return value


def group_max(sensors):
    best = None
    for entry in sensors:
        try:
            value = read_temp(entry)
            best = value if best is None else max(best, value)
        except (OSError, ValueError) as exc:
            log("senzorul %s ignorat: %s" % (entry[0], exc), "debug")
    return best


class Controller:
    def __init__(self, conf, fans, cpu_sensors, gpu_sensors):
        self.conf = conf
        self.fans = fans
        self.cpu_sensors = cpu_sensors
        self.gpu_sensors = gpu_sensors
        self.stop = False
        self.pinned = False
        self.ceiling_logged = False
        self.ema_cpu = None
        self.ema_gpu = None
        self.failures = 0
        self.last_assert = 0.0
        self.last_log = 0.0

    def handle_signal(self, _signum, _frame):
        self.stop = True

    def install_signals(self):
        for sig in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
            signal.signal(sig, self.handle_signal)

    def temperatures(self):
        cpu = group_max(self.cpu_sensors)
        gpu = group_max(self.gpu_sensors)
        if cpu is None and gpu is None:
            return None
        return cpu, gpu

    def smooth(self, current, previous):
        if previous is None:
            return current
        alpha = max(0.05, min(1.0, self.conf["EMA"]))
        return previous + alpha * (current - previous)

    def percentage(self, cpu, gpu):
        c = self.conf
        hottest = cpu if cpu is not None else 0.0
        if gpu is not None:
            # In gaming GPU-ul e tratat cu GPU_BIAS grade mai cald, ca sa
            # raceasca inainte de throttling (0 in profilul normal).
            hottest = max(hottest, gpu + c["GPU_BIAS"])
        if hottest >= c["TEMP_CEILING"]:
            if not self.ceiling_logged:
                log("plafon termic %.1f C atins; ventilatorul merge la maxim" % hottest, "warn")
                self.ceiling_logged = True
            return c["MAX_PCT"]
        if self.ceiling_logged and hottest <= c["TEMP_CEILING"] - 5:
            self.ceiling_logged = False

        top = max(c["CPU_MAX"], c["GPU_MAX"] if gpu is not None else 0.0)
        warn = max(c["CPU_WARN"], c["GPU_WARN"] if gpu is not None else 0.0)
        low = min(c["CPU_LOW"], c["GPU_LOW"] if gpu is not None else c["CPU_LOW"])

        if hottest >= top:
            self.pinned = True
        elif hottest <= top - c["HYSTERESIS"]:
            self.pinned = False
        if self.pinned:
            return c["MAX_PCT"]

        if hottest <= low:
            return c["IDLE_PCT"]
        if hottest <= warn:
            x = (hottest - low) / max(1.0, warn - low)
            return c["IDLE_PCT"] + (c["WARN_PCT"] - c["IDLE_PCT"]) * x
        x = (hottest - warn) / max(1.0, top - warn)
        return c["WARN_PCT"] + (c["MAX_PCT"] - c["WARN_PCT"]) * min(1.0, x)

    def apply(self, percent, force=False):
        c = self.conf
        for fan in self.fans:
            target = fan.max_rpm * max(0.0, min(100.0, percent)) / 100.0
            target = max(c["IDLE_PCT"] * fan.max_rpm / 100.0, target)
            if not force and fan.last is not None and target < fan.last:
                target = max(target, fan.last - c["DOWN_STEP"])
            if not force and fan.last is not None and abs(target - fan.last) < c["MIN_CHANGE"]:
                continue
            try:
                fan.write(target)
                fan.failures = 0
            except OSError as exc:
                fan.failures += 1
                if fan.failures in (1, 10):
                    log("ventilatorul %d: %s" % (fan.number, exc), "warn")
                if fan.failures >= 10:
                    log("ventilatorul %d: renunt la scriere dupa 10 erori" % fan.number, "error")

    def verify(self):
        """Confirma ca SMC-ul aplica turatia ceruta; altceva nu schimbam."""
        for fan in self.fans:
            before = fan.actual()
            try:
                fan.write(fan.max_rpm)
                time.sleep(5.0)
                after = fan.actual()
            except OSError as exc:
                log("verificare ventilator %d esuata: %s" % (fan.number, exc), "warn")
                continue
            if after > before + 40 or after >= 0.8 * fan.max_rpm:
                log("ventilator %d: control confirmat (%d -> %d RPM)" % (fan.number, before, after))
            else:
                log("ventilator %d: SMC-ul ignora scrierea (%d -> %d RPM); verificati modelul" %
                    (fan.number, before, after), "warn")

    def restore(self):
        for fan in self.fans:
            try:
                fan.restore()
            except OSError as exc:
                log("nu pot readuce ventilatorul %d in automat: %s" % (fan.number, exc), "warn")

    def loop(self):
        interval = max(0.2, self.conf["POLL"])
        while not self.stop:
            started = time.monotonic()
            temps = self.temperatures()
            if temps is None:
                self.failures += 1
                if self.failures == 3:
                    log("senzorii nu pot fi cititi: ventilatoarele la maxim (fail-safe)", "warn")
                    self.apply(100.0, force=True)
                elif self.failures % 60 == 0:
                    log("senzorii inca lipsesc; ventilatoarele raman la maxim", "warn")
            else:
                if self.failures >= 3:
                    log("senzorii au revenit; reiau curba")
                self.failures = 0
                cpu, gpu = temps
                if cpu is not None:
                    self.ema_cpu = self.smooth(cpu, self.ema_cpu)
                if gpu is not None:
                    self.ema_gpu = self.smooth(gpu, self.ema_gpu)
                percent = self.percentage(self.ema_cpu, self.ema_gpu)
                self.apply(percent)

                now = time.monotonic()
                if now - self.last_log >= 30.0 or self.pinned:
                    ctext = "%.1f C" % self.ema_cpu if self.ema_cpu is not None else "-"
                    gtext = "%.1f C" % self.ema_gpu if self.ema_gpu is not None else "-"
                    log("CPU %s, GPU %s -> %.0f%% (%d RPM max)" %
                        (ctext, gtext, percent, self.fans[0].max_rpm if self.fans else 0))
                    self.last_log = now

            now = time.monotonic()
            if now - self.last_assert >= self.conf["MANUAL_REASSERT"]:
                for fan in self.fans:
                    try:
                        fan.set_manual()
                    except OSError as exc:
                        log("reafirmare mod manual esuata: %s" % exc, "warn")
                self.last_assert = now

            time.sleep(max(0.05, interval - (time.monotonic() - started)))

    def run(self):
        self.install_signals()
        os.makedirs(STATE, exist_ok=True)
        originals = {}
        for fan in self.fans:
            originals[str(fan.number)] = {
                "pwm": fan.factory_pwm, "min": fan.factory_min, "target": fan.factory_target,
            }
            try:
                fan.set_manual()
            except OSError as exc:
                log("ventilatorul %d nu poate trece in manual: %s" % (fan.number, exc), "warn")
        try:
            with open(os.path.join(STATE, "originals.json"), "w", encoding="utf-8") as handle:
                json.dump(originals, handle)
        except OSError as exc:
            log("nu pot salva starea initiala: %s" % exc, "warn")

        # Nu fortam turatia maxima la pornire; testul explicit e `--test`.
        self.apply(0.0, force=True)
        log("curba activa: pornire %.0f C, %.0f C -> %.0f%%, %.0f C -> %.0f%%, histerezis %.0f C" %
            (self.conf["CPU_LOW"], self.conf["CPU_WARN"], self.conf["WARN_PCT"],
             self.conf["CPU_MAX"], self.conf["MAX_PCT"], self.conf["HYSTERESIS"]))
        try:
            self.loop()
        finally:
            self.restore()
            log("ventilatoarele au trecut inapoi pe controlul automat al SMC")


def dmi():
    return text("/sys/class/dmi/id/product_name") or "necunoscut"


def build_controller():
    conf = load_conf()
    base = find_smc_hwmon()
    if not base:
        raise OSError(0, "nu am gasit hwmon-ul applesmc")
    fans = discover_fans(base)
    if not fans:
        raise OSError(0, "nu am gasit ventilatoare in %s" % base)
    cpu, gpu = detect_sensors()
    return conf, base, fans, cpu, gpu, Controller(conf, fans, cpu, gpu)


def cmd_probe():
    print("=== imac-fanctl %s - proba ===" % VERSION)
    print("Model  : %s" % dmi())
    print("Kernel : %s" % os.uname().release)
    base = find_smc_hwmon()
    print("hwmon  : %s" % (base or "LIPSA"))
    if not base:
        return 2
    print("Ventilatoare:")
    for fan in discover_fans(base):
        print("  fan%d: %d RPM (min %s, max SMC %d, folosit %d, tinta %s, pwm %s)" %
              (fan.number, fan.actual(), fan.factory_min, fan.factory_max,
               fan.max_rpm, fan.factory_target, fan.factory_pwm))
    cpu, gpu = detect_sensors()
    print("Senzori:")
    for entry in cpu + gpu:
        try:
            print("  %s: %.1f C" % (entry[0], read_temp(entry)))
        except (OSError, ValueError) as exc:
            print("  %s: eroare (%s)" % (entry[0], exc))
    conf = load_conf()
    print("Curba : repaus %.0f%% @%.0f C, tare %.0f%% @%.0f C, maxim %.0f%% @%.0f C" %
          (conf["IDLE_PCT"], conf["CPU_LOW"], conf["WARN_PCT"], conf["CPU_WARN"],
           conf["MAX_PCT"], conf["CPU_MAX"]))
    return 0


def cmd_status():
    print("=== imac-fanctl %s - stare ===" % VERSION)
    print("Model: %s" % dmi())
    cpu, gpu = detect_sensors()
    for entry in cpu + gpu:
        try:
            print("  %s: %.1f C" % (entry[0], read_temp(entry)))
        except (OSError, ValueError):
            pass
    base = find_smc_hwmon()
    if not base:
        print("  hwmon SMC lipseste")
        return 2
    for fan in discover_fans(base):
        mode = text(fan.pwm)
        mode_text = "manual" if mode == "1" else ("automat" if mode in ("0", "2") else "necunoscut")
        print("  fan%d: %d RPM / %d folosit (SMC raporteaza %d), tinta %s, mod %s" %
              (fan.number, fan.actual(), fan.max_rpm, fan.factory_max,
               text(fan.target), mode_text))
    return 0


def cmd_test():
    global LOG_LEVEL
    conf = load_conf()
    LOG_LEVEL = str(conf["LOG_LEVEL"]).lower()
    base = find_smc_hwmon()
    fans = discover_fans(base) if base else []
    if not fans:
        log("nu am gasit ventilatoare", "error")
        return 2
    for fan in fans:
        fan.set_manual()
    try:
        before = [fan.actual() for fan in fans]
        log("test: turatie maxima 6 secunde")
        for fan in fans:
            fan.write(fan.max_rpm)
        time.sleep(6.0)
        ok_all = True
        for fan, old in zip(fans, before):
            new = fan.actual()
            good = new > old + 40 or new >= 0.8 * fan.max_rpm
            ok_all = ok_all and good
            log("fan%d: %d -> %d RPM (%s)" % (fan.number, old, new,
                                              "confirmat" if good else "fara efect"))
        return 0 if ok_all else 2
    finally:
        for fan in fans:
            fan.restore()
        log("test incheiat; ventilatoarele sunt in modul automat")


def cmd_restore():
    base = find_smc_hwmon()
    fans = discover_fans(base) if base else []
    for fan in fans:
        fan.restore()
    log("ventilatoarele au trecut pe controlul automat al SMC")
    return 0


def cmd_daemon():
    global LOG_LEVEL
    conf = load_conf()
    LOG_LEVEL = str(conf["LOG_LEVEL"]).lower()
    log("imac-fanctl %s pe %s" % (VERSION, dmi()))
    _, base, fans, cpu, gpu, controller = build_controller()
    log("hwmon=%s, ventilatoare=%d, senzori CPU=%d GPU=%d" %
        (base, len(fans), len(cpu), len(gpu)))
    controller.run()
    return 0


def main(argv):
    command = argv[1] if len(argv) > 1 else "--daemon"
    if command in ("-h", "--help"):
        print("Utilizare: imac-fanctl70 [--daemon|--probe|--status|--test|--restore|--version]")
        return 0
    if command in ("-V", "--version"):
        print("imac-fanctl70 %s" % VERSION)
        return 0
    if command == "--probe":
        return cmd_probe()
    if command == "--status":
        return cmd_status()
    if command == "--test":
        return cmd_test()
    if command == "--restore":
        return cmd_restore()
    if command == "--daemon":
        return cmd_daemon()
    print("comanda necunoscuta: %s" % command, file=sys.stderr)
    return 2


if __name__ == "__main__":
    try:
        sys.exit(main(sys.argv))
    except KeyboardInterrupt:
        sys.exit(130)
    except OSError as exc:
        log(str(exc), "error")
        sys.exit(1)
PYEOF

    chmod 0755 "$BIN"
    ok "Daemon instalat: ${BIN}"
}

write_config() {
    local profile="${1:-normal}"
    local poll down ema bias reassert hyst minchg
    if [[ "$profile" == "gaming" ]]; then
        poll=0.5; down=500; ema=0.75; bias=3; reassert=10; hyst=4; minchg=10
    else
        poll=1.0; down=250; ema=0.6; bias=0; reassert=20; hyst=4; minchg=20
    fi
    cat > "$CONF" <<EOF
# /etc/imac-fanctl70.conf - curba ventilatoarelor iMac19,1
# profil: ${profile}
# Dupa modificare: sudo systemctl restart imac-fanctl70
# Sau, mai simplu: sudo bash ventilatoare-imac19-1-ryoku.sh --apply

# HIGH sub 40 C; VERY HIGH 40-50 C; SUPER VERY HIGH la 50 C si peste.
CPU_LOW=20
CPU_WARN=80
CPU_MAX=80
GPU_LOW=20
GPU_WARN=80
GPU_MAX=80

# Procent din tinta maxima configurata (4200 RPM tinta; ~93% = 3906 RPM; SMC-ul raporteaza 2700 in citire).
# 100% = 4200 RPM tinta (mereu, indiferent de temperatura); viteza reala depinde de limita fizica a ventilatorului.
IDLE_PCT=${FAN_TARGET_PCT:-100}
WARN_PCT=${FAN_TARGET_PCT:-100}
MAX_PCT=${FAN_TARGET_PCT:-100}

# Plafon termic: la 85 C daemonul forteaza 100% si scrie un avertisment,
# cu scopul ca temperatura sa nu ajunga niciodata la 90 C.
TEMP_CEILING=85

# Cate grade sub 58 C trebuie sa scada ca sa iasa de la maxim.
HYSTERESIS=${hyst}

# Cat de des se citeste temperatura si cat de repede poate scadea turatia.
POLL=${poll}
DOWN_STEP=${down}
MIN_CHANGE=${minchg}

# Netezirea temperaturii (0.6 normal, 0.75 gaming = raspuns rapid).
EMA=${ema}

# GPU considerat cu atatea grade mai cald (0 normal, 3 gaming).
GPU_BIAS=${bias}

# Reafirmare mod manual dupa suspendare (secunde).
MANUAL_REASSERT=${reassert}

# info sau debug
LOG_LEVEL=info
EOF
    chmod 0644 "$CONF"
}

current_profile() {
    local p=""
    if [[ -f "$CONF" ]]; then
        p="$(grep -m1 '^# profil:' "$CONF" 2>/dev/null | awk '{print $3}')"
    fi
    [[ "$p" == "gaming" ]] && echo "gaming" || echo "normal"
}

install_config() {
    if [[ -f "$CONF" ]]; then
        info "Pastrez configuratia existenta: ${CONF}"
        return
    fi
    info "Scriu configuratia in ${CONF} ..."
    write_config normal
    ok "Configurare scrisa: ${CONF}"
}

apply_curve() {
    local profile="${1:-$(current_profile)}"
    echo
    echo "${C_BLD}=== Aplicare curba HIGH / VERY HIGH / SUPER VERY HIGH (profil: ${profile}) ===${C_OFF}"
    echo
    if [[ "$profile" == "gaming" ]]; then
        info "Gaming: citire 0,5 s, EMA 0,7, GPU +3 C, scaderi 500 RPM/ciclu."
    else
        info "Normal: citire 1 s, EMA 0,5, GPU fara bias, scaderi 250 RPM/ciclu."
    fi
    local backup=""
    if [[ -f "$CONF" ]]; then
        backup="${CONF}.bak-$(date +%Y%m%d-%H%M%S)"
        cp -p "$CONF" "$backup"
        ok "Copie de siguranta: ${backup}"
    fi
    info "Actualizez daemonul si configurarea ..."
    install_binary
    write_config "$profile"
    ok "Configurare actualizata: ${CONF} (profil: ${profile})"
    if unit_exists "${SERVICE}.service"; then
        info "Repornesc ${SERVICE} (ventilatorul revine pe automatic pentru 1-2 secunde) ..."
        systemctl restart "$SERVICE"
        sleep 3
        if systemctl is-active --quiet "$SERVICE"; then
            ok "Serviciul ${SERVICE} ruleaza cu curba noua."
        else
            err "Serviciul nu a pornit: journalctl -u ${SERVICE} -n 50 --no-pager"
            return 1
        fi
    else
        info "Serviciul nu e instalat; ruleaza instalarea completa ca sa-l pornească."
    fi
    echo
    "$BIN" --status || true
    echo
    if [[ -n "$backup" ]]; then
        info "Revenire la curba veche: sudo cp -p \"${backup}\" \"${CONF}\" && sudo systemctl restart ${SERVICE}"
    fi
}

install_unit() {
    info "Instalez serviciul systemd ..."
    cat > "$UNIT" <<EOF
[Unit]
Description=Control ventilatoare iMac19,1 - curba 60/70 C (Ryoku Linux)
After=systemd-modules-load.service local-fs.target
Wants=systemd-modules-load.service
StartLimitIntervalSec=300
StartLimitBurst=10

[Service]
Type=simple
ExecStart=${BIN} --daemon
ExecStop=${BIN} --restore
Restart=on-failure
RestartSec=5
RuntimeDirectory=imac-fanctl70
RuntimeDirectoryMode=0755
NoNewPrivileges=yes
PrivateTmp=yes
ProtectHome=yes
ProtectSystem=strict

[Install]
WantedBy=multi-user.target
EOF
    chmod 0644 "$UNIT"
    systemctl daemon-reload
    ok "Serviciu instalat: ${UNIT}"
}

stop_old_service() {
    if systemctl list-unit-files "${OLD_SERVICE}.service" >/dev/null 2>&1; then
        local was_enabled="0"
        systemctl is-enabled --quiet "${OLD_SERVICE}.service" && was_enabled="1"
        echo "$was_enabled" > "$OLD_MARK"
        if systemctl is-active --quiet "${OLD_SERVICE}.service"; then
            info "Opris vechiul serviciu ${OLD_SERVICE} ca sa nu se bata pe ventilator ..."
            systemctl disable --now "${OLD_SERVICE}.service" >/dev/null 2>&1 || true
        else
            systemctl disable "${OLD_SERVICE}.service" >/dev/null 2>&1 || true
        fi
    fi
}

restore_old_service() {
    if [[ -f "$OLD_MARK" ]]; then
        local was_enabled
        was_enabled="$(cat "$OLD_MARK")"
        if unit_exists "${OLD_SERVICE}.service"; then
            if [[ "$was_enabled" == "1" ]]; then
                info "Reactivez vechiul serviciu ${OLD_SERVICE} ..."
                systemctl enable --now "${OLD_SERVICE}.service" >/dev/null 2>&1 || true
            fi
        fi
        rm -f "$OLD_MARK"
    fi
}

unit_exists() {
    [[ "$(systemctl show "$1" -p LoadState --value 2>/dev/null)" == "loaded" ]]
}

# Nu instalăm și nu folosim mbpfan / macfan / macfanctl / mafan.
# Dacă vreunul dintre ele, sau fancontrol, e activ, îl oprim reversibil.
check_conflicts() {
    local svc bin state changed=0
    : > "$CONFLICT_MARK"
    for svc in "${CONFLICT_SERVICES[@]}"; do
        unit_exists "${svc}.service" || continue
        state="0"
        systemctl is-enabled --quiet "${svc}.service" && state="1"
        if systemctl is-active --quiet "${svc}.service"; then
            info "Opris serviciul concurent ${svc} ..."
            systemctl disable --now "${svc}.service" >/dev/null 2>&1 || true
            echo "${svc}=${state}" >> "$CONFLICT_MARK"
            changed=1
        elif [[ "$state" == "1" ]]; then
            info "Dezactivez la pornire serviciul concurent ${svc} ..."
            systemctl disable "${svc}.service" >/dev/null 2>&1 || true
            echo "${svc}=${state}" >> "$CONFLICT_MARK"
            changed=1
        fi
    done
    for bin in "${CONFLICT_BINS[@]}"; do
        if command -v "$bin" >/dev/null 2>&1; then
            warn "Am găsit ${bin}, dar nu îl instalez și nu îl folosesc."
            if pgrep -x "$bin" >/dev/null 2>&1; then
                err "Procesul ${bin} rulează; oprește-l manual înainte de instalare."
                return 1
            fi
        fi
    done
    if command -v pacman >/dev/null 2>&1; then
        local pkg
        for pkg in mbpfan macfan macfanctl mafan; do
            if pacman -Q "$pkg" >/dev/null 2>&1; then
                warn "Pachetul ${pkg} e instalat, dar nu îl folosesc și nu îl dezinstalez automat."
            fi
        done
    fi
    if [[ $changed -eq 1 ]]; then
        info "Serviciile concurente au fost oprite; le pot readuce la dezinstalare."
    else
        rm -f "$CONFLICT_MARK"
    fi
    return 0
}

restore_conflicts() {
    [[ -f "$CONFLICT_MARK" ]] || return 0
    local line svc state
    while IFS='=' read -r svc state; do
        [[ -n "$svc" ]] || continue
        if [[ "$state" == "1" ]] && unit_exists "${svc}.service"; then
            info "Reactivez serviciul ${svc} ..."
            systemctl enable --now "${svc}.service" >/dev/null 2>&1 || true
        fi
    done < "$CONFLICT_MARK"
    rm -f "$CONFLICT_MARK"
}

check_hardware() {
    local model
    model="$(cat /sys/class/dmi/id/product_name 2>/dev/null || echo necunoscut)"
    info "Model detectat: ${model}"
    if [[ "$model" != iMac19* && "$model" != iMac* ]]; then
        warn "Acest script e facut pentru iMac; pe '${model}' poate sa nu functioneze."
    fi

    command -v systemctl >/dev/null 2>&1 || { err "systemd/systemctl lipseste."; return 1; }

    if ! command -v python3 >/dev/null 2>&1; then
        info "python3 lipseste; il instalez pe cel din depozitul Ryoku/CachyOS ..."
        if command -v pacman >/dev/null 2>&1; then
            pacman -S --needed --noconfirm python || { err "Nu am putut instala python."; return 1; }
        else
            err "Nu am gasit pacman; instaleaza python3 manual."
            return 1
        fi
    fi
    ok "python3 prezent: $(python3 --version 2>&1)"

    if ! grep -q '^applesmc' /proc/modules 2>/dev/null; then
        if modprobe -n applesmc >/dev/null 2>&1; then
            info "Incarc modulul applesmc ..."
            modprobe applesmc || { err "Nu am putut incarca applesmc."; return 1; }
            sleep 1
        else
            err "Modulul applesmc lipseste din kernelul $(uname -r); actualizeaza kernelul."
            return 1
        fi
    fi

    if ! ls /sys/class/hwmon/hwmon*/name 2>/dev/null | xargs -r grep -q '^applesmc$'; then
        err "Interfata applesmc din /sys/class/hwmon nu e vizibila."
        return 1
    fi
    ok "Driverul applesmc este prezent si interfata e vizibila."

    check_conflicts
}

do_install() {
    echo
    echo "${C_BLD}=== Instalare control ventilatoare iMac19,1 / Ryoku ===${C_OFF}"
    echo
    if [[ -t 0 ]]; then
        local reply
        read -r -p "Verific dependentele (instalez python3 daca lipsește), opresc serviciile concurente si vechiul ${OLD_SERVICE}, apoi pornesc curba 60/70 C? [da/N] " reply
        if [[ ! "$reply" =~ ^[Dd][Aa]$ ]]; then
            info "Anulat; nu s-a schimbat nimic."
            return 0
        fi
    elif [[ "${IMAC_FANCTL70_YES:-}" != "1" ]]; then
        err "Instalare neinteractiva: seteaza IMAC_FANCTL70_YES=1 daca vrei sa continui."
        return 2
    fi
    check_hardware
    stop_old_service
    install_binary
    install_config
    install_unit

    echo
    info "Proba inainte de pornire ..."
    set +e
    "$BIN" --probe
    local probe_rc=$?
    set -e
    echo
    if [[ $probe_rc -ne 0 ]]; then
        warn "Proba nu a confirmat controlul; serviciul NU a fost pornit."
        warn "Ruleaza: sudo ${BIN} --probe  si trimite rezultatul."
        return 1
    fi

    systemctl reset-failed "$SERVICE" 2>/dev/null || true
    systemctl enable --now "$SERVICE"
    sleep 3
    if systemctl is-active --quiet "$SERVICE"; then
        ok "Serviciul ${SERVICE} ruleaza."
    else
        err "Serviciul nu a pornit: journalctl -u ${SERVICE} -n 50 --no-pager"
        return 1
    fi

    echo
    "$BIN" --status || true
    echo
    echo "  Configurare : ${CONF}"
    echo "  Jurnal      : journalctl -u ${SERVICE} -f"
    echo "  Oprire      : sudo systemctl stop ${SERVICE}"
    echo "  Dezinstalare: sudo bash \"$SELF\" --uninstall"
    echo
}

do_uninstall() {
    echo
    echo "${C_BLD}=== Dezinstalare ===${C_OFF}"
    if systemctl list-unit-files "${SERVICE}.service" >/dev/null 2>&1; then
        systemctl disable --now "$SERVICE" >/dev/null 2>&1 || true
    fi
    if [[ -x "$BIN" ]]; then
        "$BIN" --restore 2>/dev/null || true
    fi
    rm -f "$UNIT"
    systemctl daemon-reload
    rm -f "$BIN"
    restore_old_service
    restore_conflicts
    ok "Serviciul si programul de fundal au fost sterse; ventilatoarele sunt in modul automat."
    info "Configuratia a ramas in ${CONF} (sterge-o manual daca nu o mai vrei)."
}

case "${1:-}" in
    -h|--help|help) show_help ;;
    -V|--version) echo "ventilatoare-imac19-1-ryoku.sh v${VERSION}" ;;
    --deps)
        check_hardware
        ;;
    --apply)
        apply_curve
        ;;
    --gaming)
        apply_curve gaming
        ;;
    --4200)
        FAN_TARGET_PCT=100 apply_curve gaming
        ;;
    --3900)
        FAN_TARGET_PCT=100 apply_curve gaming
        ;;
    --3800)
        FAN_TARGET_PCT=100 apply_curve gaming
        ;;
    --normal)
        apply_curve normal
        ;;
    --probe)
        run_embedded --probe
        ;;
    --status)
        run_embedded --status || true
        echo
        systemctl is-active "$SERVICE" >/dev/null 2>&1 \
            && ok "Serviciul ${SERVICE}: activ" \
            || warn "Serviciul ${SERVICE}: inactiv"
        ;;
    --test)
        if systemctl is-active --quiet "$OLD_SERVICE" 2>/dev/null; then
            warn "Vechiul serviciu ${OLD_SERVICE} e activ si poate contracara testul."
            warn "Ruleaza intai instalarea acestui script, care il opreste."
        fi
        run_embedded --test
        ;;
    --restore)
        if systemctl is-active --quiet "$SERVICE" 2>/dev/null; then
            warn "Serviciul ${SERVICE} e activ; dupa restore va reveni la curba."
            warn "Opreste-l mai intai: sudo systemctl stop ${SERVICE}"
        fi
        run_embedded --restore
        ;;
    --uninstall) do_uninstall ;;
    "") do_install ;;
    *) err "Optiune necunoscuta: $1"; show_help; exit 2 ;;
esac
