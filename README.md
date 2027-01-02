# Ryoku Linux Pro RO — Andrei & Agy Edition (v3.5.7)

Complete **Romanian localization** (`Găsește` / `Program`), **108+ `ryoku-*` (`fzf`) CLI tools**, **permanent `sudo pacman -Syu` & `ryoku update` persistence**, **49 Omarchy/Nomarchy plugins**, custom keybinds, and gaming optimizations — **installed and verified on a real QEMU/KVM desktop VM**.

## Live Desktop Screenshots (QEMU/KVM VM)

| Live VM Desktop | Full Install (`./install.sh --all`) |
|---|---|
| ![Live VM Desktop](screenshots/01-vm-desktop-live.png) | ![Install All in VM](screenshots/02-vm-install-all.png) |

| Clean Dry-Run Summary | `ryoku-webprog` (Romanian `Program`) |
|---|---|
| ![Dry Run Clean](screenshots/03-vm-dry-run-clean.png) | ![ryoku-webprog RO](screenshots/04-vm-webprog-ro.png) |

| `ryoku-media-convert` (Romanian `Găsește`) | `ryoku-camere` (100% Generic, No Private Data) |
|---|---|
| ![ryoku-media-convert RO](screenshots/05-vm-media-convert-ro.png) | ![ryoku-camere generic RO](screenshots/06-vm-camere-generic-ro.png) |

### Full Nomarchy Bar & 39 Active Plugins on Ryoku Linux 2.1.0 (`v3.5.4`)
![Ryoku 2.1.0 Nomarchy Bar with 39 Active Plugins](screenshots/07-vm-ryoku210-nomarchy-bar.png)

| Ryoku 2.1.0 Desktop (Romanian + Desktop Icons) | Live Keybind `SUPER+ALT+W` (`ryoku-webprog`) |
|---|---|
| ![Ryoku 2.1.0 Desktop RO](screenshots/08-vm-ryoku210-desktop-ro.png) | ![Ryoku 2.1.0 SUPER+ALT+W](screenshots/09-vm-ryoku210-keybind-super-alt-w.png) |

### Romanian Launcher (`Găsire` / `Programe`) on Ryoku Linux 2.1.0
![Ryoku 2.1.0 Launcher RO](screenshots/10-vm-ryoku210-launcher-ro.png)

| Plugin `ilyamiro.serpantinum-music` (100% Romanian in VM) | `SUPER+ALT+W` (`ryoku-webprog`, `fish` preview fixed!) |
|---|---|
| ![Serpantinum Music RO in VM](screenshots/11-vm-ryoku210-serpantinum-ro.png) | ![ryoku-webprog clean preview](screenshots/12-vm-ryoku210-webprog-clean-fish.png) |


### Complete Parity: 6 Persistent Workspaces (`1..6`) + 39 Active Plugins (`v3.5.7`)
![Ryoku 2.1.0 v3.5.7 with 6 Persistent Workspaces](screenshots/13-vm-ryoku210-6-workspaces-v357.png)

## What's Included in `v3.5.0`
- **100% Romanian Localization + Permanent Update Protection (`traduceri-romana-i18n/`):**
  - Complete `ro.json` dictionary + idempotent `ryoku-aplica-romana` (no unnecessary shell reloads)
  - Consistent terminology (`Program / Programe`, `Găsește / Găsire`, Flea `NIMIC NU CORESPUNDE GĂSIRII %1`)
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

## VM Verification (Ryoku 2.0.1 CLI VM + Omarchy 4.6.3 Ryoku Live Desktop VM)
| Check | Result |
|---|---|
| `install.sh --all --no-clone` (desktop VM) | `EXIT_CODE=0` (`108` tools, hook installed via `sudo`, `ryoku-ro-guard.path` enabled) |
| `install.sh --ro --no-clone` (as `root`) | `EXIT_CODE=0` (`/etc/pacman.d/hooks/99-ryoku-romana.hook`) |
| Hardcoded home paths (`/home/<user>`) | `0` |
| Broken symlinks in repo | `0` |
| Bash syntax check (installed / repo) | `95 OK / 0 ERRORS` (`113 OK / 0 ERRORS` repo-wide) |
| JSON / Python validation | `54 JSON OK` / `17 Python OK` / `0 ERRORS` |
| Wrappers (`steam`, `omaedit`, `omarchy`) | `3/3` real executables |
| `ryoku-camere-core.py remote-status` | `OK` (`AUTO` mode, generic, no private cameras) |

## For Carlos (@neur0map) — Upstream Integration
Everything under `traduceri-romana-i18n/` and `bare-widgeturi-si-ryoku-hub/` is cleanly separated and ready to review or cherry-pick upstream into Ryoku Linux.

## Privacy Notice
This repository contains **zero** private data: no `camere.json`, no `remote.json`, no passwords, no API tokens, no `.bak*` backups, and no hardcoded user paths.
