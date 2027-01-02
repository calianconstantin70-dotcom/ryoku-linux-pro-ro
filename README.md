# Ryoku Linux Pro RO — Andrei & Agy Edition (v3.5.12)

Complete **Romanian localization** (`Găsește` / `Program`), **6 persistent workspaces (`1..6`)**, **39 active Nomarchy bar plugins**, **218 translated plugin files**, **Nomarchy `Start...` menu + AppGrid (`Găsește programe…`)**, **Quick Settings (`SUPER + Escape`)**, **108+ `ryoku-*` (`fzf`) CLI tools (auto-syncing `pacman -Sy` / AUR DBs)**, **clean `ryoku-fastfetch` without `UPTIME`**, and **permanent `sudo pacman -Syu` & `ryoku update` persistence** — **installed and verified live on a real Ryoku Linux 2.1.0 (CachyOS / Hyprland 0.57.2 / fish 4.10.0) VM**.

## Live Ryoku Linux 2.1.0 VM Screenshots

### Quick Settings (`SUPER + Escape`) — 100% Romanian (`v3.5.12`)
![Quick Settings SUPER+Escape on Ryoku 2.1.0](screenshots/18-vm-ryoku210-quicksettings-super-esc.png)

### Clean `ryoku-fastfetch` (No `UPTIME`) & `ryoku-pkg-install` (24,899 Packages) (`v3.5.11`)
| `ryoku-fastfetch` without `UPTIME` | `ryoku-pkg-install` (24,899/24,899, RO Preview) |
|---|---|
| ![ryoku-fastfetch without UPTIME](screenshots/17-vm-ryoku210-fastfetch-no-uptime.png) | ![ryoku-pkg-install 24899 packages on Ryoku 2.1.0](screenshots/16-vm-ryoku210-pkg-install-24899.png) |

### Nomarchy `Start...` Menu (`Programe`, `Aspect` — 100% Romanian) → Full AppGrid (`Găsește programe…`) (`v3.5.9`)
| `SUPER + Space` → Nomarchy `Start...` Menu (RO) | Clicking `Programe` → Full `Găsește programe…` AppGrid |
|---|---|
| ![Nomarchy Start Menu RO](screenshots/14-vm-ryoku210-start-nomarchy-ro.png) | ![AppGrid Găsește programe](screenshots/15-vm-ryoku210-appgrid-programe-ro.png) |

### Complete Parity: 6 Persistent Workspaces (`1..6`) + 39 Active Plugins (`v3.5.7+`)
![Ryoku 2.1.0 v3.5.7 with 6 Persistent Workspaces](screenshots/13-vm-ryoku210-6-workspaces-v357.png)

| Ryoku 2.1.0 Desktop (Romanian + Desktop Icons) | Nomarchy Bar (39 Active Plugins) |
|---|---|
| ![Ryoku 2.1.0 Desktop RO](screenshots/08-vm-ryoku210-desktop-ro.png) | ![Ryoku 2.1.0 Nomarchy Bar](screenshots/07-vm-ryoku210-nomarchy-bar.png) |

| Plugin `ilyamiro.serpantinum-music` (100% Romanian) | Live Keybind `SUPER+ALT+W` (`ryoku-webprog`, `fish` fix!) |
|---|---|
| ![Serpantinum Music RO in VM](screenshots/11-vm-ryoku210-serpantinum-ro.png) | ![ryoku-webprog clean preview](screenshots/12-vm-ryoku210-webprog-clean-fish.png) |

### Romanian Launcher on Ryoku Linux 2.1.0
![Ryoku 2.1.0 Launcher RO](screenshots/10-vm-ryoku210-launcher-ro.png)

## What's Included in `v3.5.11`
- **Clean `UPTIME` Removal (`install.sh`, `ryoku-aplica-romana`):**
  - Automatically strips the `{ "type": "uptime", ... }` module from `~/.config/fastfetch/config.jsonc` (preserving valid JSONC and clearing `~/.cache/ryoku/fastfetch-effective.jsonc`).
  - Also removes `Up for` / `sysUptime` from Ryoku Hub (`Home.qml`, `TradingCard.qml`, `SystemCard.qml`) across updates.
- **Auto-Sync Package & AUR Lists (`ryoku-pkg-install`, `ryoku-aur-install`, `install.sh`):**
  - Fresh Ryoku Linux 2.1.0 installs ship with an empty `/var/lib/pacman/sync/` directory (`pacman -Sl` returns `0`).
  - `ryoku-pkg-install` and `ryoku-aur-install` now detect empty databases cleanly (no `pipefail`/SIGPIPE bug), run **`sudo pacman -Sy`** / AUR sync automatically, and show a clear Romanian message if offline — verified live with **24,899/24,899 packages**.
- **Nomarchy `Start...` Menu & AppGrid (`pluginuri-omarchy/extensions/omarchy-menu.jsonc`):**
  - `SUPER + Space` and `SUPER + F1` open the 100% Romanian **Start...** menu (`Programe`, **`Aspect`**, `Acțiuni rapide`, `Configurare`, `Instalare`, `Eliminare`, `Actualizări`, `Învață`, `Sistem`, `Stil & Aspect`).
  - Clicking **`Programe`** launches **`omarchy-shell omarchy.dock apps`** (the full **`Găsește programe…`** icon grid!), verified live on Ryoku Linux 2.1.0.
- **Only Ryoku Linux 2.1.0 Screenshots:** all legacy Omarchy screenshots removed from repository and `README.md`.
- **6 Persistent Workspaces (`1..6`):** auto-detects the active monitor (`eDP-1`, `Virtual-1`, etc.) and sets `qsbar.workspaceMode = "6"`.
- **100% Romanian Localization + Permanent Update Protection (`traduceri-romana-i18n/`):**
  - Complete `ro.json`, idempotent `ryoku-aplica-romana` (`Program / Programe`, `Găsește / Găsire`, Flea `NIMIC NU CORESPUNDE GĂSIRII %1`), `patch_bars_ro.py`
  - `ryoku-romana-pacman-hook` (`/run/ryoku-romana-hook.stamp`) + `99-ryoku-romana.hook`, `ryoku-ro-guard.path`/`.service`, `user.fish`
- **49 Omarchy/Nomarchy Plugins (`pluginuri-omarchy/`):**
  - **39 active bar plugins** + **`nomarchy-shell.json`** + **3 local plugins** (`flea-shelf`, `omabroadcast`, `panelbtn.omaconvert`)
  - **218 Romanian translation files** across 48 plugins (`ro-overrides/`) + enhanced **`io.github.linuts.desktop-icons`** (Drag & Drop, snap-to-grid, RO menu)
- **108+ `fzf` CLI Tools (`toate-uneltele-ryoku-fzf/`):**
  - **`SHELL=/bin/bash`** forced in `ryoku-open`, `_ryoku-pkg-theme.sh`, and `ryoku-unelte-pro-binds.lua` for clean `fzf --preview` under `fish`
  - `ryoku-webprog`, `ryoku-media-convert`, `ryoku-stop-record`, `ryoku-zen-watch`, **`ryoku-camere` (100% generic, Remote mode via Tailscale/VPN/DDNS)**
- **Full Keybinds, Gaming & Media Fixes (`configuratii-hyprland-teme-si-gaming/`):**
  - All **Ryoku Unelte Pro**, `SUPER+CTRL+ALT+*`, and **OmaTools** keybinds (`ryoku-unelte-pro-binds.lua`) + `accel_profile = "flat"` fix
  - Native **Vulkan Steam wrapper**, **OmaEdit software decode wrapper**, **`recording.json` (`1080p@60 h264`)**

## Quick Install
```bash
git clone https://github.com/calianconstantin70-dotcom/ryoku-linux-pro-ro.git
cd ryoku-linux-pro-ro
./install.sh --all
```

Available flags: `--all`, `--ro`, `--tools`, `--plugins`, `--gaming`, `--dry-run`, `--no-clone`, `--install-deps`.

## Privacy Notice
This repository contains **zero** private data: no `camere.json`, no `remote.json`, no passwords, no API tokens, no `.bak*` backups, and no hardcoded home paths.
