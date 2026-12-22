#!/usr/bin/env bash
set -euo pipefail

echo "=== 1. Instalare pachete vkbasalt, lib32-vkbasalt și goverlay ==="
if [[ ${EUID} -ne 0 ]]; then
  sudo pacman -S --needed --noconfirm vkbasalt lib32-vkbasalt goverlay
else
  pacman -S --needed --noconfirm vkbasalt lib32-vkbasalt goverlay
fi

USER_HOME="${SUDO_USER:+/home/${SUDO_USER}}"
USER_HOME="${USER_HOME:-${HOME}}"

echo "=== 2. Căutare & Curățare ReShade din Modern Warships (Steam) ==="
SEARCH_ROOTS=(
  "${USER_HOME}/.local/share/Steam"
  "${USER_HOME}/.var/app/com.valvesoftware.Steam/.local/share/Steam"
  "/mnt"
  "/run/media"
)

FOUND_DIRS=()
for r in "${SEARCH_ROOTS[@]}"; do
  [[ -d "$r" ]] || continue
  while IFS= read -r -d '' d; do
    FOUND_DIRS+=("$d")
  done < <(find "$r" -maxdepth 5 -type d -iname "*Modern*Warships*" -print0 2>/dev/null || true)
done

if [[ ${#FOUND_DIRS[@]} -eq 0 ]]; then
  echo "[INFO] Folderul Modern Warships nu a fost găsit acum în căile montate."
else
  for gdir in "${FOUND_DIRS[@]}"; do
    echo "-> Curăț ReShade în: ${gdir}"
    for f in dxgi.dll d3d11.dll d3d9.dll d3d10.dll d3dcompiler_47.dll opengl32.dll ReShade.ini ReShade.log ReShade64.dll ReShade32.dll ReShade32.log ReShade64.log; do
      find "${gdir}" -maxdepth 3 -iname "$f" -print -delete 2>/dev/null || true
    done
    find "${gdir}" -maxdepth 3 -type d -iname "reshade-shaders" -print -exec rm -rf {} + 2>/dev/null || true
  done
fi

echo "=== 3. Curățare WINEDLLOVERRIDES din Steam localconfig.vdf ==="
python3 - "${USER_HOME}" <<'PYEOF'
import re, sys
from pathlib import Path

uh = Path(sys.argv[1])
for vdf in list(uh.glob(".local/share/Steam/userdata/*/config/localconfig.vdf")) + list(uh.glob(".var/app/com.valvesoftware.Steam/.local/share/Steam/userdata/*/config/localconfig.vdf")):
    txt = vdf.read_text(encoding="utf-8", errors="ignore")
    new_txt = re.sub(r'WINEDLLOVERRIDES=[^"\s]*\s*', '', txt)
    if new_txt != txt:
        vdf.with_suffix(".vdf.bak-reshade").write_text(txt, encoding="utf-8")
        vdf.write_text(new_txt, encoding="utf-8")
        print(f"[OK] Curățat WINEDLLOVERRIDES în {vdf}")
    else:
        print(f"[OK] Curat deja (fără WINEDLLOVERRIDES): {vdf}")
PYEOF

echo "✅ Curățare ReShade & configurare vkBasalt/GOverlay finalizată!"
