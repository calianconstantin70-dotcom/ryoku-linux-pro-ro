# Ryoku Linux Pro RO — Andrei & Agy Edition (v3.5.0)

Complete **Romanian localization** (`Găsește` / `Program`), **108+ `ryoku-*` (`fzf`) CLI tools**, **permanent `sudo pacman -Syu` & `ryoku update` persistence**, **49 Omarchy/Nomarchy plugins**, custom keybinds, and gaming optimizations — **tested end-to-end inside a real QEMU/KVM Ryoku Linux 2.0.1 VM**.

## What's Included in `v3.5.0`
- **100% Romanian Localization + Permanent Update Protection (`traduceri-romana-i18n/`):**
  - Complete `ro.json` dictionary + idempotent `ryoku-aplica-romana` (no unnecessary shell reloads)
  - `ryoku-romana-pacman-hook` (using `/run/ryoku-romana-hook.stamp`) + `99-ryoku-romana.hook`
  - `ryoku-ro-guard.path` / `.service` systemd user guard & `user.fish`
- **108+ `fzf` CLI Tools (`toate-uneltele-ryoku-fzf/`):**
  - `ryoku-webprog` & `ryoku-webapp-launch` (native Omarchy-style WebApps)
  - `ryoku-media-convert` (Megapixel targets + Drag & Drop)
  - `ryoku-stop-record` (`SUPER+SHIFT+R`), `ryoku-zen-watch`, `ryoku-kit`, `_ryoku-pkg-theme.sh`
  - **`ryoku-camere` (100% generic)** with **Remote Access mode** (`AUTO / LAN / REMOTE` via Tailscale, WireGuard VPN, or DDNS)
- **Keybinds, Gaming & Media Fixes (`configuratii-hyprland-teme-si-gaming/`):**
  - Portable `user-binds.json` and `user.lua` reference (`__RYOKU_HOME__` auto-substituted during install)
  - Native **Vulkan Steam wrapper** (`-cef-use-vulkan -cef-enable-gpu-early-init`, GPU enabled)
  - **OmaEdit software decode wrapper** (`OMAEDIT_VIDEO_DECODER=software` for smooth 4K@60 playback)
  - **Gaming recording profile** (`recording.json`: `1080p@60 h264 aac 192`)
- **49 Omarchy/Nomarchy Plugins (`pluginuri-omarchy/`):**
  - Full `plugins.txt` list + automated `install-plugins.sh`
  - Enhanced **`io.github.linuts.desktop-icons`** with Drag & Drop, snap-to-grid, persistent positions, and Romanian context menu

## Quick Install
```bash
git clone https://github.com/calianconstantin70-dotcom/ryoku-linux-pro-ro.git
cd ryoku-linux-pro-ro
./install.sh --all
```

Available flags: `--all`, `--ro`, `--tools`, `--plugins`, `--gaming`, `--dry-run`, `--no-clone`, `--install-deps`.

## VM Verification (Ryoku Linux 2.0.1 / `Linux 7.3.9-arch1-1`)
| Check | Result |
|---|---|
| `install.sh --all --no-clone` | `EXIT_CODE=0` (`108` tools installed) |
| `install.sh --ro --no-clone` (as `root`) | `EXIT_CODE=0` (`/etc/pacman.d/hooks/99-ryoku-romana.hook`) |
| Hardcoded home paths (`/home/andrei15`) | `0` |
| Broken symlinks in repo | `0` |
| Bash syntax check (installed / repo) | `95 OK / 0 ERRORS` (`113 OK / 0 ERRORS` repo-wide) |
| JSON / Python validation | `54 JSON OK` / `17 Python OK` / `0 ERRORS` |
| Wrappers (`steam`, `omaedit`, `omarchy`) | `3/3` real executables |
| `ryoku-camere-core.py remote-status` | `OK` (`AUTO` mode, generic, no private cameras) |

## For Carlos (@neur0map) — Upstream Integration
Everything under `traduceri-romana-i18n/` and `bare-widgeturi-si-ryoku-hub/` is cleanly separated and ready to review or cherry-pick upstream into Ryoku Linux. Consistent Romanian terminology is applied throughout (`Program / Programe`, `Găsește / Găsire`).

## Privacy Notice
This repository contains **zero** private data: no `camere.json`, no `remote.json`, no passwords, no API tokens, no `.bak*` backups, and no hardcoded user paths.
