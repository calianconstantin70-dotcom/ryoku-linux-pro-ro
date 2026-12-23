#!/usr/bin/env bash
set -euo pipefail

# Curăță complet un stick USB (inclusiv partiții Bazzite Btrfs/ostree și antete GPT backup) și scrie omacat.iso în siguranță.
ISO="${1:-/home/andrei15/Proiecte/omacat/omacat/omacat.iso}"
DEV="${2:-}"

if [[ ! -f "${ISO}" ]]; then
  echo "Eroare: nu găsesc ISO-ul la ${ISO}" >&2
  exit 1
fi

if [[ -z "${DEV}" ]]; then
  echo "Dispozitive USB detectate:"
  lsblk -d -o NAME,SIZE,TRAN,MODEL,RM | grep -E "NAME|usb|1$" || lsblk -d -o NAME,SIZE,TRAN,MODEL
  echo
  echo "Folosire: sudo '$0' '${ISO}' /dev/sdX"
  echo "ATENȚIE: Toate datele de pe /dev/sdX vor fi șterse!"
  exit 0
fi

if [[ ${EUID} -ne 0 ]]; then
  echo "Rulează cu sudo: sudo '$0' '${ISO}' '${DEV}'" >&2
  exit 1
fi

if [[ ! -b "${DEV}" ]]; then
  echo "Eroare: ${DEV} nu este un dispozitiv bloc valid." >&2
  exit 1
fi

ROOT_DISK="$(lsblk -no PKNAME "$(findmnt -n -o SOURCE /)" 2>/dev/null || true)"
if [[ -n "${ROOT_DISK}" && "${DEV}" == *"/dev/${ROOT_DISK}"* ]]; then
  echo "BLOCAT: ${DEV} este discul sistemului activ!" >&2
  exit 1
fi

echo "1. Demontez toate partițiile de pe ${DEV} (inclusiv Bazzite Btrfs/EFI)..."
for p in $(lsblk -ln -o PATH "${DEV}" | tail -n +2); do
  umount -f "$p" 2>/dev/null || true
done
swapoff "${DEV}"* 2>/dev/null || true

echo "2. Șterg semnăturile Btrfs/ISO9660/GPT vechi de pe ${DEV}..."
wipefs -af "${DEV}" || true
sgdisk --zap-all "${DEV}" 2>/dev/null || true
partprobe "${DEV}" 2>/dev/null || true
sleep 1

echo "3. Scriu ${ISO} pe ${DEV}..."
dd if="${ISO}" of="${DEV}" bs=4M status=progress conv=fsync oflag=direct
sync
partprobe "${DEV}" 2>/dev/null || true

echo "✅ Stick-ul USB ${DEV} a fost pregătit și scris curat cu ${ISO}!"
