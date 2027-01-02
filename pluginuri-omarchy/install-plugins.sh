#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
LIST="${SCRIPT_DIR}/plugins.txt"

if [[ -d "${HOME}/.config/ryoku/subshells/nomarchy" ]]; then
  PLUG_DIR="${HOME}/.config/ryoku/subshells/nomarchy/plugins"
else
  PLUG_DIR="${HOME}/.config/omarchy/plugins"
fi
mkdir -p "${PLUG_DIR}"

[[ -f "${LIST}" ]] || { echo "Lipsește plugins.txt"; exit 1; }

echo "📦 Instalez pluginurile Omarchy/Nomarchy în ${PLUG_DIR}..."
while IFS=$'\t' read -r pid url; do
  [[ -z "${pid}" || "${pid}" == \#* ]] && continue
  if [[ -d "${PLUG_DIR}/${pid}" ]]; then
    echo "  [OK] deja prezent: ${pid}"
    continue
  fi
  echo "  [+] clonez: ${pid} (${url})"
  if ! GIT_TERMINAL_PROMPT=0 git clone --depth 1 --quiet "${url}" "${PLUG_DIR}/${pid}" 2>/dev/null; then
    echo "  [WARN] nu s-a putut clona: ${pid}"
  fi
done < "${LIST}"

# Aplică versiunea îmbunătățită io.github.linuts.desktop-icons (Drag & Drop + RO + snapToGrid)
if [[ -d "${SCRIPT_DIR}/io.github.linuts.desktop-icons" ]]; then
  mkdir -p "${PLUG_DIR}/io.github.linuts.desktop-icons"
  cp -a "${SCRIPT_DIR}/io.github.linuts.desktop-icons/"* "${PLUG_DIR}/io.github.linuts.desktop-icons/"
  echo "  [OK] aplicat io.github.linuts.desktop-icons (Drag & Drop + RO)"
fi

if command -v omarchy-shell >/dev/null 2>&1; then
  omarchy-shell -q nomarchy rescanPlugins >/dev/null 2>&1 || true
fi
echo "✅ Gata instalarea pluginurilor Omarchy/Nomarchy!"
