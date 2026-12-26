#!/usr/bin/env bash
set -euo pipefail

if [[ ${EUID} -ne 0 ]]; then
  echo "Rulează cu sudo: sudo '$0'" >&2
  exit 1
fi

TS="$(date +%Y%m%d-%H%M%S)"
echo "=== 1. Curățare /etc/environment (fără vblank_mode=0 / immediate / nggc globale) ==="
if [[ -f /etc/environment ]]; then
  cp -a /etc/environment "/etc/environment.bak-${TS}"
fi
cat >/etc/environment <<'ENVEOF'
# Curat pentru desktop fluid pe AMD Radeon Pro 580X (Polaris gfx803)
# Setările agresive DXVK/tearing sunt aplicate doar prin ryoku-gamming per joc.
AMD_VULKAN_ICD=RADV
ENVEOF

echo "=== 2. Consolidare /etc/sysctl.d/ fără valori contradictorii ==="
mkdir -p /etc/sysctl.d/.backups-ryoku
for f in /etc/sysctl.d/99-ryoku-nvme-throughput.conf /etc/sysctl.d/99-ryoku-ram.conf /etc/sysctl.d/99-zz-ryoku-perf.conf; do
  if [[ -f "$f" ]]; then
    mv -f "$f" "/etc/sysctl.d/.backups-ryoku/$(basename "$f").bak-${TS}"
  fi
done
cat >/etc/sysctl.d/99-ryoku-system-balanced.conf <<'SYSEOF'
# Profil unic echilibrat Ryoku Linux (iMac 19,1 • 24 GB RAM • NVMe)
vm.swappiness = 20
vm.vfs_cache_pressure = 110
vm.dirty_background_ratio = 5
vm.dirty_ratio = 15
vm.page-cluster = 0
kernel.split_lock_mitigate = 0
vm.max_map_count = 2147483642
SYSEOF
sysctl --system >/dev/null 2>&1 || true

echo "=== 3. Upgrade atomic hook pacman (1x pornire shell, protecție gaming + traduceri RO) ==="
cat >/etc/pacman.d/hooks/99-ryoku-romana.hook <<'PACHOOKEOF'
[Trigger]
Operation = Install
Operation = Upgrade
Type = Package
Target = ryoku*
Target = omarchy*
Target = ryostore*
Target = omaimage
Target = omapdf*
Target = quickshell*
Target = hyprland*
Target = corectrl*
Target = vkbasalt*
Target = steam*

[Action]
Description = Păstrare traduceri română, setări gaming și pornire unică a shell-ului...
When = PostTransaction
Exec = /usr/local/bin/ryoku-romana-pacman-hook
PACHOOKEOF

if [[ -f /usr/local/bin/ryoku-romana-pacman-hook ]]; then
  cp -a /usr/local/bin/ryoku-romana-pacman-hook "/usr/local/bin/ryoku-romana-pacman-hook.bak-${TS}"
fi
cat >/usr/local/bin/ryoku-romana-pacman-hook <<'HOOKEOF'
#!/usr/bin/env bash
set -uo pipefail

UID_TARGET=1000
USER_TARGET=andrei15
RUN_DIR="/run/user/${UID_TARGET}"
STAMP="/tmp/ryoku-romana-hook.stamp"

# 1. Așteaptă eventualele tranzacții ryoku-qylock / ryoku-bootstrap ca să NU repornească shell-ul de mai multe ori
if id "${USER_TARGET}" >/dev/null 2>&1 && [[ -S "${RUN_DIR}/bus" ]]; then
  for _w in $(seq 1 15); do
    _b="$(runuser -u "${USER_TARGET}" -- env XDG_RUNTIME_DIR="${RUN_DIR}" DBUS_SESSION_BUS_ADDRESS="unix:path=${RUN_DIR}/bus" systemctl --user is-active ryoku-bootstrap.service 2>/dev/null || true)"
    _q="$(runuser -u "${USER_TARGET}" -- env XDG_RUNTIME_DIR="${RUN_DIR}" DBUS_SESSION_BUS_ADDRESS="unix:path=${RUN_DIR}/bus" systemctl --user is-active ryoku-qylock-cutover-wait.service 2>/dev/null || true)"
    [[ "${_b}" != "activating" && "${_b}" != "active" && "${_q}" != "activating" && "${_q}" != "active" ]] && break
    sleep 1
  done
fi

# 2. Restaurează /usr/bin/omarchy dacă lipsește
if [[ ! -x /usr/bin/omarchy ]]; then
  cat >/usr/bin/omarchy <<'WRAP'
#!/usr/bin/env bash
USER_OMARCHY="${HOME}/.local/bin/omarchy"
if [[ -x "${USER_OMARCHY}" ]]; then
  exec "${USER_OMARCHY}" "$@"
fi
NOMARCHY_OMARCHY="/usr/share/ryostore/subshells/nomarchy/bin/omarchy"
if [[ -x "${NOMARCHY_OMARCHY}" ]]; then
  exec "${NOMARCHY_OMARCHY}" "$@"
fi
echo "omarchy not found" >&2
exit 127
WRAP
  chmod 0755 /usr/bin/omarchy
fi

# 3. Restaurează rețetele GPU 8 GB pentru omarchy-local-ai
REC_SRC="/home/andrei15/Documente/Ryoku Pro/configs/omarchy-local-ai-recipes"
REC_DST="/usr/share/omarchy-local-ai/recipes"
if [[ -d "${REC_SRC}" && -d "${REC_DST}" ]]; then
  for fn in ace-step-1.5-turbo-acestep.toml flux2-klein-4b-sdcpp.toml z-image-turbo-sdcpp.toml; do
    if [[ -f "${REC_SRC}/${fn}" ]] && ! cmp -s "${REC_SRC}/${fn}" "${REC_DST}/${fn}"; then
      cp -f "${REC_SRC}/${fn}" "${REC_DST}/${fn}"
    fi
  done
fi

# 4. Păstrează sysctl & ram-trim & omapdf nou după update-uri de pachete
sysctl --system >/dev/null 2>&1 || true
systemctl enable --now ryoku-ram-trim.timer >/dev/null 2>&1 || true
if [[ -x /home/andrei15/Proiecte/Programe-Sursa/OmaPDF/build/omapdf ]]; then
  install -Dm755 /home/andrei15/Proiecte/Programe-Sursa/OmaPDF/build/omapdf /usr/local/bin/omapdf
fi

# 5. Aplică imediat toate traducerile RO + setările gaming fără restart intermediar
date +%s > "${STAMP}" 2>/dev/null || true
if id "${USER_TARGET}" >/dev/null 2>&1 && [[ -x "/home/${USER_TARGET}/.local/bin/ryoku-aplica-romana" ]]; then
  runuser -u "${USER_TARGET}" -- env HOME="/home/${USER_TARGET}" XDG_RUNTIME_DIR="${RUN_DIR}" \
    "/home/${USER_TARGET}/.local/bin/ryoku-aplica-romana" --quiet --no-restart >/dev/null 2>&1 || true
fi
date +%s > "${STAMP}" 2>/dev/null || true

# 6. UN SINGUR reload/start curat pentru ryoku-shell (fără kill-uri multiple sau crash)
if id "${USER_TARGET}" >/dev/null 2>&1 && [[ -S "${RUN_DIR}/bus" ]]; then
  runuser -u "${USER_TARGET}" -- env XDG_RUNTIME_DIR="${RUN_DIR}" DBUS_SESSION_BUS_ADDRESS="unix:path=${RUN_DIR}/bus" \
    systemctl --user reset-failed ryoku-shell.service >/dev/null 2>&1 || true
  if runuser -u "${USER_TARGET}" -- env XDG_RUNTIME_DIR="${RUN_DIR}" DBUS_SESSION_BUS_ADDRESS="unix:path=${RUN_DIR}/bus" \
       systemctl --user is-active --quiet ryoku-shell.service 2>/dev/null && pgrep -u "${USER_TARGET}" -x qs >/dev/null 2>&1; then
    runuser -u "${USER_TARGET}" -- env XDG_RUNTIME_DIR="${RUN_DIR}" DBUS_SESSION_BUS_ADDRESS="unix:path=${RUN_DIR}/bus" \
      /usr/bin/ryoku-shell reload >/dev/null 2>&1 || \
    runuser -u "${USER_TARGET}" -- env XDG_RUNTIME_DIR="${RUN_DIR}" DBUS_SESSION_BUS_ADDRESS="unix:path=${RUN_DIR}/bus" \
      systemctl --user restart ryoku-shell.service >/dev/null 2>&1 || true
  else
    runuser -u "${USER_TARGET}" -- env XDG_RUNTIME_DIR="${RUN_DIR}" DBUS_SESSION_BUS_ADDRESS="unix:path=${RUN_DIR}/bus" \
      systemctl --user start ryoku-shell.service >/dev/null 2>&1 || true
  fi
fi
HOOKEOF
chmod 0755 /usr/local/bin/ryoku-romana-pacman-hook

echo "=== 4. Curățare ryoku-rashin (fără instalare ryoni) ==="
if pacman -Q ryoku-rashin >/dev/null 2>&1; then
  pacman -Rns --noconfirm ryoku-rashin || true
fi

echo "=== 5. Ventilatoare iMac 19,1 țintă 4000-4200 RPM ==="
if [[ -f /home/andrei15/.local/bin/ventilatoare-imac19-1-ryoku.sh ]]; then
  bash /home/andrei15/.local/bin/ventilatoare-imac19-1-ryoku.sh --4200 || true
  systemctl restart imac-fanctl70 2>/dev/null || true
fi

echo "=== 6. vkBasalt, lib32-vkbasalt, GOverlay și curățare ReShade Modern Warships ==="
if [[ -x "/home/andrei15/Documente/Ryoku Pro/scripts/modern-warships-vkbasalt.sh" ]]; then
  bash "/home/andrei15/Documente/Ryoku Pro/scripts/modern-warships-vkbasalt.sh" || true
fi

ln -sf /home/andrei15/.local/bin/ryoku /usr/local/bin/ryoku
chmod +x /home/andrei15/.local/bin/ryoku /home/andrei15/.local/bin/localsend /home/andrei15/.local/bin/ryoku-type-euro /home/andrei15/.local/bin/omapdf 2>/dev/null || true

if [[ -x /home/andrei15/Proiecte/Programe-Sursa/OmaPDF/build/omapdf ]]; then
  install -Dm755 /home/andrei15/Proiecte/Programe-Sursa/OmaPDF/build/omapdf /usr/local/bin/omapdf
fi
pacman -S --needed --noconfirm tesseract-data-ron >/dev/null 2>&1 || true

echo "=== GATA: desktop fluid, sysctl curat, hook atomic 1x reload, ventilatoare 4000+, vkBasalt și ryoni! ==="
