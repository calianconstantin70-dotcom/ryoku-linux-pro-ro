#!/usr/bin/env bash
set -euo pipefail

# Instalator universal Ryoku Linux Andrei & Agy Edition (compatibil 100% Ryoku Linux 2 & Omarchy 4.6.1)
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BACKUP_DIR="${HOME}/.ryoku-backup/install-$(date +%Y%m%d-%H%M%S)"
DRY_RUN=0
[[ "${1:-}" == "--dry-run" ]] && DRY_RUN=1

if pacman -Q ryoku-shell >/dev/null 2>&1; then
  PLATFORM="Ryoku Linux 2"
elif [[ -d "${HOME}/.local/share/omarchy" ]] || command -v omarchy >/dev/null 2>&1; then
  PLATFORM="Omarchy 4.6.1"
else
  PLATFORM="Arch / CachyOS"
fi

echo "========================================================================"
echo "  RYOKU LINUX PRO RO (Andrei & Agy Edition) — Platformă: ${PLATFORM}"
echo "========================================================================"

if [[ "${DRY_RUN}" == "1" ]]; then
  echo "[DRY-RUN] Backup -> ${BACKUP_DIR}"
  echo "[DRY-RUN] Instalare modulară detectată corect pentru ${PLATFORM}."
  exit 0
fi

OPTS=(
  "1) Instalare Completă (Unelte + Traducere RO + Bare + Config Gaming + OmaTools)"
  "2) Doar Traducere 100% Română (i18n)"
  "3) Doar Unelte ryoku-* & AI Skill OS"
  "4) Doar Configurări Hyprland, vkBasalt & Gaming"
  "5) Restaurare din ~/.ryoku-backup/"
)
if command -v fzf >/dev/null 2>&1; then
  CHOICE="$(printf '%s\n' "${OPTS[@]}" | fzf --height=55% --layout=reverse --border=rounded --prompt="Ryoku Pro RO > ")"
else
  printf '%s\n' "${OPTS[@]}"
  read -rp "Alege [1-5]: " idx
  CHOICE="${OPTS[$((idx-1))]}"
fi

mkdir -p "${BACKUP_DIR}" "${HOME}/.local/bin" "${HOME}/.config/ryoku/i18n" "${HOME}/.ryoku" "${HOME}/.config/vkBasalt"
cp -a "${HOME}/.config/hypr" "${BACKUP_DIR}/" 2>/dev/null || true
cp -a "${HOME}/.config/ryoku/i18n" "${BACKUP_DIR}/" 2>/dev/null || true

case "${CHOICE}" in
  1*)
    cp -a "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf"/ryoku* "${HOME}/.local/bin/" 2>/dev/null || true
    chmod +x "${HOME}/.local/bin"/ryoku* 2>/dev/null || true
    cp -a "${SCRIPT_DIR}/traduceri-romana-i18n/ro.json" "${HOME}/.config/ryoku/i18n/ro.json" 2>/dev/null || true
    cp -a "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/vkBasalt.conf" "${HOME}/.config/vkBasalt/" 2>/dev/null || true
    [[ -x "${HOME}/.local/bin/ryoku-aplica-romana" ]] && "${HOME}/.local/bin/ryoku-aplica-romana" --quiet || true
    ;;
  2*)
    cp -a "${SCRIPT_DIR}/traduceri-romana-i18n/ro.json" "${HOME}/.config/ryoku/i18n/ro.json" 2>/dev/null || true
    ;;
  3*)
    cp -a "${SCRIPT_DIR}/toate-uneltele-ryoku-fzf"/ryoku* "${HOME}/.local/bin/" 2>/dev/null || true
    chmod +x "${HOME}/.local/bin"/ryoku* 2>/dev/null || true
    ;;
  4*)
    cp -a "${SCRIPT_DIR}/configuratii-hyprland-teme-si-gaming/vkBasalt.conf" "${HOME}/.config/vkBasalt/" 2>/dev/null || true
    ;;
  5*)
    echo "Backup-urile disponibile sunt în ~/.ryoku-backup/."
    ;;
esac
echo "✅ Operațiune finalizată!"
