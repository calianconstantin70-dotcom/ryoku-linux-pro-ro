#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LIST="${SCRIPT_DIR}/plugins.txt"
ENABLED_LIST="${SCRIPT_DIR}/enabled-plugins.txt"
NOMARCHY_DIR="${HOME}/.config/ryoku/subshells/nomarchy"

# Pe Ryoku Linux 2 folosim mereu subshell-ul Nomarchy (chiar dacă folderul încă nu există!)
if pacman -Q ryoku-shell >/dev/null 2>&1 || [[ -d "${NOMARCHY_DIR}" ]]; then
  mkdir -p "${NOMARCHY_DIR}/plugins"
  PLUG_DIR="${NOMARCHY_DIR}/plugins"
else
  mkdir -p "${HOME}/.config/omarchy/plugins"
  PLUG_DIR="${HOME}/.config/omarchy/plugins"
fi

[[ -f "${LIST}" ]] || { echo "Lipsește plugins.txt"; exit 1; }

echo "📦 Instalez pluginurile Omarchy/Nomarchy în ${PLUG_DIR}..."
while IFS=$'\t' read -r pid url; do
  [[ -z "${pid}" || "${pid}" == \#* ]] && continue
  if [[ -d "${PLUG_DIR}/${pid}" ]]; then
    echo "  [OK] deja prezent: ${pid}"
    continue
  fi
  echo "  [+] clonez: ${pid}"
  if ! GIT_TERMINAL_PROMPT=0 git clone --depth 1 --quiet "${url}" "${PLUG_DIR}/${pid}" 2>/dev/null; then
    echo "  [WARN] nu s-a putut clona: ${pid} (${url})"
  fi
done < "${LIST}"

# Aplică traducerile complete 100% în limba română pentru toate cele 48 pluginuri Omarchy/Nomarchy!
if [[ -d "${SCRIPT_DIR}/ro-overrides" ]]; then
  echo "🇷🇴 Aplic traducerile românești pe toate pluginurile Omarchy/Nomarchy..."
  RO_CNT=0
  while IFS= read -r -d '' srcf; do
    rel="${srcf#${SCRIPT_DIR}/ro-overrides/}"
    dstf="${PLUG_DIR}/${rel}"
    mkdir -p "$(dirname "${dstf}")"
    if grep -q "__RYOKU_HOME__" "${srcf}" 2>/dev/null; then
      sed "s|__RYOKU_HOME__|${HOME}|g" "${srcf}" > "${dstf}"
    else
      cp -a "${srcf}" "${dstf}"
    fi
    RO_CNT=$((RO_CNT + 1))
  done < <(find "${SCRIPT_DIR}/ro-overrides" -type f -print0)
  echo "  [OK] Aplicat ${RO_CNT} fișiere traduse în română peste pluginurile Omarchy/Nomarchy!"
fi

# Copiază pluginurile locale care nu au repo git (flea-shelf, omabroadcast, panelbtn.omaconvert)
if [[ -d "${SCRIPT_DIR}/local-plugins" ]]; then
  for lp in "${SCRIPT_DIR}/local-plugins"/*; do
    [[ -d "$lp" ]] || continue
    pid="$(basename "$lp")"
    mkdir -p "${PLUG_DIR}/${pid}"
    cp -a "${lp}/"* "${PLUG_DIR}/${pid}/"
    echo "  [OK] instalat plugin local: ${pid}"
  done
fi

# Aplică versiunea îmbunătățită io.github.linuts.desktop-icons (Drag & Drop + RO + snapToGrid)
if [[ -d "${SCRIPT_DIR}/io.github.linuts.desktop-icons" ]]; then
  mkdir -p "${PLUG_DIR}/io.github.linuts.desktop-icons"
  cp -a "${SCRIPT_DIR}/io.github.linuts.desktop-icons/"* "${PLUG_DIR}/io.github.linuts.desktop-icons/"
  echo "  [OK] aplicat io.github.linuts.desktop-icons (Drag & Drop + RO)"
fi

# Copiază extensia meniului Nomarchy "Start... -> Programe, Aspect, Acțiuni rapide, Stil & Aspect"
if [[ -f "${SCRIPT_DIR}/extensions/omarchy-menu.jsonc" ]]; then
  mkdir -p "${NOMARCHY_DIR}/extensions" "${HOME}/.config/omarchy/extensions"
  cp -a "${SCRIPT_DIR}/extensions/omarchy-menu.jsonc" "${NOMARCHY_DIR}/extensions/omarchy-menu.jsonc"
  cp -a "${SCRIPT_DIR}/extensions/omarchy-menu.jsonc" "${HOME}/.config/omarchy/extensions/omarchy-menu.jsonc"
  echo "  [OK] aplicat omarchy-menu.jsonc (meniul Nomarchy Start... / Programe în română!)"
fi

# Copiază configurația completă a barei Nomarchy (cu toate widget-urile active exact ca pe iMac!)
if [[ -d "${NOMARCHY_DIR}" && -f "${SCRIPT_DIR}/nomarchy-shell.json" ]]; then
  if [[ -f "${NOMARCHY_DIR}/shell.json" && ! -f "${NOMARCHY_DIR}/shell.json.pre-pro-ro.bak" ]]; then
    cp -a "${NOMARCHY_DIR}/shell.json" "${NOMARCHY_DIR}/shell.json.pre-pro-ro.bak"
  fi
  sed "s|__RYOKU_HOME__|${HOME}|g" "${SCRIPT_DIR}/nomarchy-shell.json" > "${NOMARCHY_DIR}/shell.json"
  printf 'ro\n' > "${NOMARCHY_DIR}/language"
  echo "  [OK] layout bară Nomarchy (stânga/centru/dreapta + dock) și limba RO aplicate!"
fi

# Activează subshell-ul Nomarchy, dock-ul Nomarchy, lansatorul și limba RO în ~/.config/ryoku/shell.json
if [[ -f "${HOME}/.config/ryoku/shell.json" ]]; then
  python3 - <<'PY'
import json, os
p = os.path.expanduser("~/.config/ryoku/shell.json")
try:
    d = json.load(open(p, encoding="utf-8"))
    d["subshell"] = "nomarchy"
    d["barStyle"] = "nomarchy"
    d["language"] = "ro"
    d["launcherTarget"] = "studio"
    dock = d.get("dock") if isinstance(d.get("dock"), dict) else {}
    dock.update({
        "autohide": False,
        "design": "nomarchy-dock",
        "enabled": True,
        "frost": True,
        "labels": True,
        "magnify": True,
        "shadow": True,
        "style": "ledger",
    })
    d["dock"] = dock
    designs = d.get("designs") if isinstance(d.get("designs"), dict) else {}
    designs.update({
        "notification": "nomarchy-notifications",
        "osd": "nomarchy-osd",
        "powerMenu": "nomarchy-system",
    })
    d["designs"] = designs
    if isinstance(d.get("qsbar"), dict):
        d["qsbar"]["workspaceMode"] = "6"
    with open(p, "w", encoding="utf-8") as f:
        json.dump(d, f, ensure_ascii=False, indent=2)
    print('  [OK] ~/.config/ryoku/shell.json: subshell=nomarchy, barStyle=nomarchy, dock=nomarchy-dock, designs=nomarchy, workspaces=6, language=ro')
except Exception as e:
    print(f"  [WARN] shell.json: {e}")
PY
fi

# Rescan + activare efectivă a tuturor pluginurilor active în bara Nomarchy
export PATH="${HOME}/.local/share/ryoku/nomarchy-user/bin:${HOME}/.local/bin:${PATH}"
if command -v omarchy-shell >/dev/null 2>&1; then
  omarchy-shell -q nomarchy rescanPlugins >/dev/null 2>&1 || true
fi

if command -v omarchy >/dev/null 2>&1 && [[ -f "${ENABLED_LIST}" ]]; then
  echo "🔌 Activez pluginurile în bara Nomarchy..."
  while IFS= read -r pid; do
    [[ -z "${pid}" || "${pid}" == \#* ]] && continue
    if [[ -d "${PLUG_DIR}/${pid}" ]]; then
      omarchy plugin enable "${pid}" --no-restart >/dev/null 2>&1 || true
    fi
  done < "${ENABLED_LIST}"
  echo "  [OK] $(grep -vc '^#' "${ENABLED_LIST}") pluginuri activate în bara Nomarchy!"
fi

echo "✅ Gata instalarea și activarea pluginurilor Omarchy/Nomarchy!"
