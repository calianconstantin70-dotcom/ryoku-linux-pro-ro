# Ryoku Linux Pro RO — Andrei & Agy Edition (v3.5.0)

Ediția completă a traducerilor **100% în limba română** (`Găsește` / `Program`), uneltelor `ryoku-*` (`fzf`), protecției permanente la `sudo pacman -Syu` / `ryoku update`, pluginurilor Omarchy/Nomarchy, keybinds și optimizărilor gaming — testată în **QEMU/KVM** pe **Ryoku Linux 2**.

## Ce include `v3.5.0`
- **Traducere 100% Română + protecție la update:** `ro.json`, `ryoku-aplica-romana` (cu `write_text()` idempotent — fără reîncărcări false ale shell-ului!), `ryoku-romana-pacman-hook` (`/run/ryoku-romana-hook.stamp`), `99-ryoku-romana.hook`, `ryoku-ro-guard.path`/`.service`, `user.fish`.
- **Toate uneltele `fzf` (`toate-uneltele-ryoku-fzf/`):** `ryoku-webprog` + `ryoku-webapp-launch` (WebApps native stil Omarchy), `ryoku-media-convert` (Megapixeli + Drag & Drop), `ryoku-stop-record` (`SUPER+SHIFT+R`), `ryoku-zen-watch`, `ryoku-kit`, **`ryoku-camere` generic cu mod Distanță (Tailscale / VPN / DDNS)** + `_ryoku-pkg-theme.sh` (fără fișiere `.bak*` și fără camere private!).
- **Toate keybinds & Gaming:** `user-binds.json`, `user.lua` (referință portabilă), **`steam` Vulkan nativ (`-cef-use-vulkan -cef-enable-gpu-early-init` + `STEAM_OVERLAY_DISABLE_WAIT_FOR_CEF_FRAME=1`)**, **`omaedit` decodare software (`4K@60`)**, profil de înregistrare `1080p@60 h264_vaapi aac 192`.
- **Pluginuri Omarchy/Nomarchy (`pluginuri-omarchy/`):** lista celor ~45 pluginuri Git + `install-plugins.sh` + **`io.github.linuts.desktop-icons` cu Drag & Drop + `Aliniere la grilă` + RO**.

## Instalare rapidă
```bash
git clone https://github.com/calianconstantin70-dotcom/ryoku-linux-pro-ro.git
cd ryoku-linux-pro-ro
./install.sh --all
```

> **Confidențialitate:** acest repo NU conține `camere.json`, `remote.json`, parole, token-uri sau adrese reale de camere.
