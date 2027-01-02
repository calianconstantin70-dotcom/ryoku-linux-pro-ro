#!/usr/bin/env bash
set -euo pipefail

# Instalator universal Ryoku Linux Pro RO (Andrei & Agy Edition — v3.5.11)
# Compatibil cu Ryoku Linux 2 (CachyOS + Arch) și Omarchy 4.6.x.
# NU atinge opencl-amd, /boot/limine.conf și NU include camere private!

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BACKUP_DIR="${HOME}/.ryoku-backup/install-$(date +%Y%m%d-%H%M%S)"
MODE="menu"
DRY_RUN=0
SKIP_PLUGINS_CLONE=0
INSTALL_DEPS=0

for arg in "$@"; do
  case "$arg" in
    --dry-run) DRY_RUN=1 ;;
    --all) MODE="all" ;;
    --ro) MODE="ro" ;;
    --tools) MODE="tools" ;;
    --plugins) MODE="plugins" ;;
    --gaming) MODE="gaming" ;;
    --no-clone) SKIP_PLUGINS_CLONE=1 ;;
    --install-deps) INSTALL_DEPS=1 ;;
    -h|--help)
      echo "Utilizare: $0 [--all|--ro|--tools|--plugins|--gaming|--dry-run|--no-clone|--install-deps]"
      exit 0
      ;;
  esac
done

check_deps() {
  local missing_pkgs=()
  local check_pairs=(
    "fzf:fzf"
    "rsync:rsync"
    "mpv:mpv"
    "ffmpeg:ffmpeg"
    "magick:imagemagick"
    "vips:libvips"
    "jq:jq"
    "git:git"
    "python3:python"
    "curl:curl"
  )
  for pair in "${check_pairs[@]}"; do
    local bin="${pair%%:*}"
    local pkg="${pair##*:}"
    if ! command -v "${bin}" >/dev/null 2>&1; then
      missing_pkgs+=("${pkg}")
    fi
  done
  if (( ${#missing_pkgs[@]} > 0 )); then
    echo "  [INFO] Pachete opționale/recomandate lipsă: ${missing_pkgs[*]}"
    if [[ "${INSTALL_DEPS}" == "1" ]]; then
      if [[ "${EUID}" -eq 0 ]]; then
        pacman -S --needed --noconfirm "${missing_pkgs[@]}" || true
      elif sudo -n true 2>/dev/null; then
        sudo pacman -S --needed --noconfirm "${missing_pkgs[@]}" || true
      else
        echo "         Rulează manual: sudo pacman -S --needed ${missing_pkgs[*]}"
      fi
    else
      echo "         Pentru funcții complete (fzf, media, camere, capturi), rulează:"
      echo "         sudo pacman -S --needed ${missing_pkgs[*]}"
    fi
  else
    echo "  [OK] Toate dependențele recomandate sunt instalate!"
  fi
}

if pacman -Q ryoku-shell >/dev/null 2>&1; then
  PLATFORM="Ryoku Linux 2"
elif [[ -d "${HOME}/.local/share/omarchy" ]] || command -v omarchy >/dev/null 2>&1; then
  PLATFORM="Omarchy 4.6.x"
else
  PLATFORM="Arch / CachyOS"
fi

echo "========================================================================"
echo "  RYOKU LINUX PRO RO v3.5.11 (Andrei & Agy Edition)"
echo "  Platformă detectată: ${PLATFORM}  │  Utilizator: ${USER} (${HOME})"
echo "========================================================================"

if [[ "${DRY_RUN}" == "1" ]]; then
  echo "[DRY-RUN] Backup -> ${BACKUP_DIR}"
  echo "[DRY-RUN] Verificare pachete repo:"
  echo "  • Unelte ryoku-* fzf: $(find "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf" -maxdepth 1 -type f | wc -l) fișiere"
  echo "  • Traduceri i18n:     $(find "${SCRIPT_DIR}/traduceri-romana-i18n" -maxdepth 1 -type f | wc -l) fișiere"
  echo "  • Pluginuri Omarchy:  $(grep -vc '^#' "${SCRIPT_DIR}/pluginuri-omarchy/plugins.txt" 2>/dev/null || echo 0) intrări"
  echo "  • Configs/keybinds:   $(find "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming" -maxdepth 1 -type f | wc -l) fișiere"
  check_deps
  exit 0
fi

if [[ "${MODE}" == "menu" ]]; then
  OPTS=(
    "1) Instalare Completă (RO + Hook pacman/ryoku + Unelte fzf + Keybinds + Pluginuri Omarchy + Gaming)"
    "2) Doar Traducere 100% Română (Găsește / Program) + Protecție sudo pacman -Syu & ryoku update"
    "3) Doar Unelte ryoku-* (fzf: webprog, media-convert MP, camere generic, zen-watch, stop-record)"
    "4) Doar Pluginuri Omarchy/Nomarchy + Desktop Icons Drag & Drop"
    "5) Doar Keybinds + Gaming (Steam Vulkan, OmaEdit software, recording 1080p@60, vkBasalt)"
    "6) Restaurare / Info Backup (~/.ryoku-backup/)"
  )
  if command -v fzf >/dev/null 2>&1 && [[ -t 0 ]]; then
    CHOICE="$(printf '%s\n' "${OPTS[@]}" | fzf --height=55% --layout=reverse --border=rounded --prompt="Ryoku Pro RO > ")" || exit 0
  else
    printf '%s\n' "${OPTS[@]}"
    read -rp "Alege [1-6]: " idx
    CHOICE="${OPTS[$((idx-1))]}"
  fi
  case "${CHOICE}" in
    1*) MODE="all" ;;
    2*) MODE="ro" ;;
    3*) MODE="tools" ;;
    4*) MODE="plugins" ;;
    5*) MODE="gaming" ;;
    6*) echo "Backup-urile sunt în ${HOME}/.ryoku-backup/"; exit 0 ;;
  esac
fi

mkdir -p "${BACKUP_DIR}" \
  "${HOME}/.local/bin" \
  "${HOME}/.local/lib" \
  "${HOME}/.config/ryoku/i18n" \
  "${HOME}/.config/quickshell/keys" \
  "${HOME}/.config/systemd/user" \
  "${HOME}/.config/fish" \
  "${HOME}/.config/vkBasalt" \
  "${HOME}/.config/hypr" \
  "${HOME}/.ryoku"

[[ -d "${HOME}/.config/hypr" ]] && cp -a "${HOME}/.config/hypr" "${BACKUP_DIR}/" 2>/dev/null || true
[[ -d "${HOME}/.config/ryoku/i18n" ]] && cp -a "${HOME}/.config/ryoku/i18n" "${BACKUP_DIR}/" 2>/dev/null || true
[[ -f "${HOME}/.config/quickshell/keys/user-binds.json" ]] && cp -a "${HOME}/.config/quickshell/keys/user-binds.json" "${BACKUP_DIR}/" 2>/dev/null || true

install_ro_and_hooks() {
  echo "→ Instalez traducerile 100% RO (Program / Găsește) și protecția la update..."
  cp -a "${SCRIPT_DIR}/traduceri-romana-i18n/ro.json" "${HOME}/.config/ryoku/i18n/ro.json"
  mkdir -p "${HOME}/.local/share/ryoku/i18n"
  cp -a "${SCRIPT_DIR}/traduceri-romana-i18n/ro.json" "${HOME}/.local/share/ryoku/i18n/ro.json"
  if [[ -f "${SCRIPT_DIR}/traduceri-romana-i18n/ryoku-aplica-romana" ]]; then
    cp -a "${SCRIPT_DIR}/traduceri-romana-i18n/ryoku-aplica-romana" "${HOME}/.local/bin/ryoku-aplica-romana"
    chmod +x "${HOME}/.local/bin/ryoku-aplica-romana"
  fi
  for unit in ryoku-ro-guard.path ryoku-ro-guard.service; do
    [[ -f "${SCRIPT_DIR}/traduceri-romana-i18n/${unit}" ]] && cp -a "${SCRIPT_DIR}/traduceri-romana-i18n/${unit}" "${HOME}/.config/systemd/user/${unit}"
  done
  if [[ -f "${SCRIPT_DIR}/traduceri-romana-i18n/user.fish" ]]; then
    cp -a "${SCRIPT_DIR}/traduceri-romana-i18n/user.fish" "${HOME}/.config/fish/user.fish"
  fi
  # Instalează wrapper-ul omarchy (--no-restart la operații plugin)
  if [[ -f "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf/omarchy-wrapper" ]]; then
    mkdir -p "${HOME}/.local/share/ryoku/nomarchy-user/bin"
    cp -a "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf/omarchy-wrapper" "${HOME}/.local/share/ryoku/nomarchy-user/bin/omarchy"
    chmod +x "${HOME}/.local/share/ryoku/nomarchy-user/bin/omarchy"
    ln -sf "${HOME}/.local/share/ryoku/nomarchy-user/bin/omarchy" "${HOME}/.local/bin/omarchy"
  fi
  # Hook pacman (doar dacă avem sudo fără parolă sau interactiv; altfel afișează comanda exactă)
  if [[ -f "${SCRIPT_DIR}/traduceri-romana-i18n/ryoku-romana-pacman-hook" && -f "${SCRIPT_DIR}/traduceri-romana-i18n/99-ryoku-romana.hook" ]]; then
    if [[ "${EUID}" -eq 0 ]]; then
      install -m755 "${SCRIPT_DIR}/traduceri-romana-i18n/ryoku-romana-pacman-hook" /usr/local/bin/ryoku-romana-pacman-hook
      install -Dm644 "${SCRIPT_DIR}/traduceri-romana-i18n/99-ryoku-romana.hook" /etc/pacman.d/hooks/99-ryoku-romana.hook
      echo "  [OK] Hook pacman instalat în /etc/pacman.d/hooks/99-ryoku-romana.hook"
    elif sudo -n true 2>/dev/null; then
      sudo install -m755 "${SCRIPT_DIR}/traduceri-romana-i18n/ryoku-romana-pacman-hook" /usr/local/bin/ryoku-romana-pacman-hook
      sudo install -Dm644 "${SCRIPT_DIR}/traduceri-romana-i18n/99-ryoku-romana.hook" /etc/pacman.d/hooks/99-ryoku-romana.hook
      echo "  [OK] Hook pacman instalat cu sudo!"
    else
      echo "  [INFO] Pentru protecție automată la sudo pacman -Syu, rulează o dată:"
      echo "         sudo install -m755 '${SCRIPT_DIR}/traduceri-romana-i18n/ryoku-romana-pacman-hook' /usr/local/bin/ryoku-romana-pacman-hook"
      echo "         sudo install -Dm644 '${SCRIPT_DIR}/traduceri-romana-i18n/99-ryoku-romana.hook' /etc/pacman.d/hooks/99-ryoku-romana.hook"
    fi
  fi
  # Activează guard-ul systemd user (dacă rulează sesiunea grafică)
  if systemctl --user daemon-reload >/dev/null 2>&1; then
    systemctl --user enable --now ryoku-ro-guard.path >/dev/null 2>&1 || true
    echo "  [OK] ryoku-ro-guard.path activat"
  fi
}

install_tools() {
  echo "→ Instalez toate uneltele ryoku-* (fzf), ryoku-webprog, ryoku-media-convert, ryoku-camere generic..."
  for f in "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf"/ryoku* "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf"/_ryoku*; do
    [[ -f "$f" ]] || continue
    base="$(basename "$f")"
    if [[ "$base" == "ryoku-camere-core.py" ]]; then
      cp -a "$f" "${HOME}/.local/lib/ryoku-camere-core.py"
      chmod +x "${HOME}/.local/lib/ryoku-camere-core.py"
    else
      cp -a "$f" "${HOME}/.local/bin/${base}"
      chmod +x "${HOME}/.local/bin/${base}"
    fi
  done
  [[ -f "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf/RYOKU-SKILL.md" ]] && cp -a "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf/RYOKU-SKILL.md" "${HOME}/.ryoku/RYOKU-SKILL.md"
  # Wrapper OmaEdit software decode + Steam Vulkan
  for pair in "omaedit-wrapper:omaedit" "steam-wrapper:steam"; do
    src="${SCRIPT_DIR}/toate-uneltele-ryoku-fzf/${pair%%:*}"
    dst="${HOME}/.local/bin/${pair##*:}"
    if [[ -f "$src" ]]; then
      cp -a "$src" "$dst"
      chmod +x "$dst"
    fi
  done
  echo "  [OK] $(find "${HOME}/.local/bin" -maxdepth 1 -name 'ryoku*' | wc -l) unelte instalate în ~/.local/bin/"
  # Elimină modulul UPTIME din fastfetch (terminal) și regenerează cache-ul
  local ff_cfg="${HOME}/.config/fastfetch/config.jsonc"
  if [[ ! -f "${ff_cfg}" && -f /usr/share/ryoku/config/fastfetch/config.jsonc ]]; then
    mkdir -p "${HOME}/.config/fastfetch"
    cp -a /usr/share/ryoku/config/fastfetch/config.jsonc "${ff_cfg}"
  fi
  if [[ -f "${ff_cfg}" ]]; then
    python3 - "${ff_cfg}" <<'PY'
import re, sys
p = sys.argv[1]
txt = open(p, encoding="utf-8").read()
new = re.sub(r'[ \t]*\{[^{}]*"type"\s*:\s*"uptime"[^{}]*\}\s*,?[ \t]*\r?\n?', '', txt)
if new != txt:
    open(p, "w", encoding="utf-8").write(new)
PY
    rm -f "${HOME}/.cache/ryoku/fastfetch-effective.jsonc"
    echo "  [OK] Modulul UPTIME eliminat din ~/.config/fastfetch/config.jsonc"
  fi
  # Sincronizare automată a bazei pacman pe instalări proaspete (evită lista 0/0 în ryoku-pkg-install)
  if ! compgen -G "/var/lib/pacman/sync/*.db" >/dev/null; then
    if sudo -n pacman -Sy >/dev/null 2>&1; then
      echo "  [OK] Baza de date pacman sincronizată automat (sudo pacman -Sy)!"
    else
      echo "  [INFO] Baza de date pacman nu e sincronizată încă — ryoku-pkg-install va rula automat 'sudo pacman -Sy' la prima deschidere."
    fi
  fi
}

install_plugins() {
  echo "→ Instalez pluginurile Omarchy/Nomarchy + desktop-icons (Drag & Drop)..."
  if [[ "${SKIP_PLUGINS_CLONE}" == "1" ]]; then
    local targets=()
    [[ -d "${HOME}/.config/ryoku/subshells/nomarchy" ]] && targets+=("${HOME}/.config/ryoku/subshells/nomarchy/plugins")
    if [[ -d "${HOME}/.config/omarchy" || ${#targets[@]} -eq 0 ]]; then
      targets+=("${HOME}/.config/omarchy/plugins")
    fi
    for pd in "${targets[@]}"; do
      mkdir -p "${pd}/io.github.linuts.desktop-icons"
      cp -a "${SCRIPT_DIR}/pluginuri-omarchy/io.github.linuts.desktop-icons/"* "${pd}/io.github.linuts.desktop-icons/"
      echo "  [OK] aplicat io.github.linuts.desktop-icons în ${pd} (mod --no-clone)"
    done
  else
    bash "${SCRIPT_DIR}/pluginuri-omarchy/install-plugins.sh"
  fi
}

install_gaming_and_binds() {
  echo "→ Instalez keybinds (user-binds.json + ryoku-unelte-pro-binds.lua), reguli Hyprland, vkBasalt și profilul gaming..."
  for fn in user-binds.json; do
    src="${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/${fn}"
    if [[ -f "$src" ]]; then
      sed "s|__RYOKU_HOME__|${HOME}|g" "$src" > "${HOME}/.config/quickshell/keys/${fn}"
    fi
  done
  if [[ -f "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/vkBasalt.conf" ]]; then
    sed "s|__RYOKU_HOME__|${HOME}|g" "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/vkBasalt.conf" > "${HOME}/.config/vkBasalt/vkBasalt.conf"
  fi
  if [[ -f "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/recording.json" && ! -f "${HOME}/.config/ryoku/recording.json" ]]; then
    cp -a "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/recording.json" "${HOME}/.config/ryoku/recording.json"
  fi
  # Setează Lansatorul Programe = Nomarchy ("variant": "nomarchy") exact ca pe iMac!
  if [[ -f "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/launcher.json" ]]; then
    [[ -f "${HOME}/.config/ryoku/launcher.json" ]] && cp -a "${HOME}/.config/ryoku/launcher.json" "${BACKUP_DIR}/launcher.json.bak" 2>/dev/null || true
    cp -a "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/launcher.json" "${HOME}/.config/ryoku/launcher.json"
    echo "  [OK] Lansator Programe setat pe Nomarchy (launcher.json: variant=nomarchy)"
  fi
  if [[ -f "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/ryoku-game-launch" ]]; then
    cp -a "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/ryoku-game-launch" "${HOME}/.local/bin/ryoku-game-launch"
    chmod +x "${HOME}/.local/bin/ryoku-game-launch"
  fi
  # Copiază și ACTIVEAZĂ automat toate keybind-urile Ryoku Unelte Pro în ~/.config/hypr/user.lua!
  if [[ -f "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/ryoku-unelte-pro-binds.lua" ]]; then
    cp -a "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/ryoku-unelte-pro-binds.lua" "${HOME}/.config/hypr/ryoku-unelte-pro-binds.lua"
    touch "${HOME}/.config/hypr/user.lua"
    if ! grep -q "ryoku-linux-pro-ro:binds" "${HOME}/.config/hypr/user.lua"; then
      printf '\n-- >>> ryoku-linux-pro-ro:binds >>>\npcall(dofile, (os.getenv("HOME") or "") .. "/.config/hypr/ryoku-unelte-pro-binds.lua")\n-- <<< ryoku-linux-pro-ro:binds <<<\n' >> "${HOME}/.config/hypr/user.lua"
    fi
    echo "  [OK] Keybind-uri Ryoku Unelte Pro activate în ~/.config/hypr/user.lua"
  fi
  # Fix automat pentru eroarea Hyprland 0.57+ `input.accel_profile = ""` din Ryoku 2.1.0
  for sfile in "${HOME}/.config/hypr/settings.lua" "${HOME}/.config/hypr/settings"*.lua; do
    [[ -f "$sfile" ]] || continue
    if grep -q 'accel_profile = ""' "$sfile"; then
      sed -i 's/accel_profile = ""/accel_profile = "flat"/g' "$sfile"
      echo "  [OK] Reparat accel_profile = \"\" -> \"flat\" în $(basename "$sfile")"
    fi
  done
  # Referință completă user.lua păstrată intactă
  if [[ -f "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/user.lua" ]]; then
    sed "s|__RYOKU_HOME__|${HOME}|g" "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/user.lua" > "${HOME}/.config/hypr/user-ryoku-pro-ro.lua.ref"
    echo "  [OK] Referință completă salvată în ~/.config/hypr/user-ryoku-pro-ro.lua.ref"
  fi
  # Setează automat limba română ("language": "ro") în ~/.config/ryoku/shell.json (păstrând celelalte chei!)
  if [[ -f "${HOME}/.config/ryoku/shell.json" ]]; then
    cp -a "${HOME}/.config/ryoku/shell.json" "${BACKUP_DIR}/shell.json.bak" 2>/dev/null || true
    python3 - <<'PY'
import json, os
p = os.path.expanduser("~/.config/ryoku/shell.json")
try:
    d = json.load(open(p, encoding="utf-8"))
    if d.get("language") != "ro":
        d["language"] = "ro"
        with open(p, "w", encoding="utf-8") as f:
            json.dump(d, f, ensure_ascii=False, indent=2)
        print('  [OK] Setat "language": "ro" în ~/.config/ryoku/shell.json')
    else:
        print('  [OK] Limba "ro" era deja activă în ~/.config/ryoku/shell.json')
except Exception as e:
    print(f"  [WARN] Nu s-a putut actualiza shell.json: {e}")
PY
  fi
  if [[ -f "${SCRIPT_DIR}/bare-widgeturi-si-ryoku-hub/patch_bars_ro.py" ]]; then
    python3 "${SCRIPT_DIR}/bare-widgeturi-si-ryoku-hub/patch_bars_ro.py" >/dev/null 2>&1 || true
    echo "  [OK] Aplicat patch_bars_ro.py pentru bare/widget-uri RO"
  fi
  if [[ -x "${HOME}/.local/bin/ryoku-aplica-romana" ]]; then
    "${HOME}/.local/bin/ryoku-aplica-romana" --quiet || true
  fi
  # Reîncarcă Hyprland live ca keybind-urile să meargă INSTANT (fără reboot!)
  if command -v hyprctl >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
    hyprctl reload >/dev/null 2>&1 || true
    ERRS="$(hyprctl configerrors 2>/dev/null || true)"
    if [[ -z "${ERRS}" ]]; then
      echo "  [OK] Hyprland reîncărcat — zero erori de configurare!"
    else
      echo "  [WARN] Erori Hyprland: ${ERRS}"
    fi
  fi
  # Activează/reîncarcă subshell-ul Nomarchy și aplică launcher.json ("variant": "nomarchy") o singură dată
  if [[ "${MODE}" == "all" ]] && command -v ryoku-shell >/dev/null 2>&1 && [[ -n "${HYPRLAND_INSTANCE_SIGNATURE:-}" ]]; then
    ryoku-shell bar nomarchy >/dev/null 2>&1 || true
    ryoku-shell restart >/dev/null 2>&1 || ryoku-shell reload >/dev/null 2>&1 || true
    echo "  [OK] Ryoku Shell / bara & lansatorul Nomarchy reîncărcate!"
  fi
}

case "${MODE}" in
  all)
    check_deps
    install_tools
    install_ro_and_hooks
    install_plugins
    install_gaming_and_binds
    ;;
  ro) install_ro_and_hooks ;;
  tools)
    check_deps
    install_tools
    ;;
  plugins) install_plugins ;;
  gaming) install_gaming_and_binds ;;
esac

echo ""
echo "✅ Instalare Ryoku Linux Pro RO v3.5.11 finalizată! Backup salvat în: ${BACKUP_DIR}"
echo "ℹ️  Notă confidențialitate: ryoku-camere este 100% generic (nu conține camere/parole private)."
