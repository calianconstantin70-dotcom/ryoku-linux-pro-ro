# Ryoku Linux Pro RO — Andrei & Agy Edition (v3.1.0)

Ediția completă a personalizărilor, traducerilor **100% în limba română** și uneltelor `ryoku-*` realizate împreună de **Andrei și Agy** — compatibilă nativ atât cu **Ryoku Linux 2 (CachyOS + Hyprland + Quickshell)**, cât și cu **Omarchy 4.6.1**.

## Noutăți v3.1.0 — Omawrite-RO (100% Limba Română)
- **Omawrite-RO**: traducere 100% în limba română (`Găsește` / `Program`, implicit `ro`), 134/134 teste trecute.

## Instalare într-un singur pas (RO)
```bash
curl -fsSL https://raw.githubusercontent.com/calianconstantin70-dotcom/ryoku-linux-pro-ro/main/install.sh | bash
```

## Structura depozitului
- `toate-uneltele-ryoku-fzf/`: `ryoku-ai-agents`, `ryoku-crash-doctor`, `ryoku-sync-github`, CLI unificat `ryoku`, `RYOKU-SKILL.md`, `ryoku-amd`, `ryoku-gamming`
- `traduceri-romana-i18n/`: dicționarul complet `ro.json`, `ryoku-aplica-romana` cu hook atomic `pacman`, traducerea Qt6 Quick pentru `RyoManager`
- `bare-widgeturi-si-ryoku-hub/`: `Noctalia Nomarchy Pro`, `ryoku-widget-unelte-pro`, barele RO
- `configuratii-hyprland-teme-si-gaming/`: `user.lua`, `user-binds.json`, `vkBasalt.conf`, `ryoku-game-launch`, `ventilatoare-imac19-1-ryoku.sh`
- `integrare-omatools-si-programe/`: `omaedit-ai-omaimage`, `balena-etcher` / `ryoku-scrie-usb.sh`, `modern-warships-vkbasalt.sh`

---

## For Carlos (@neur0map) — Upstream Integration Guide for Ryoku Linux
Hi Carlos! This repository bundles the **100% complete Romanian (`ro`) translation** across Quickshell, Ryoku Hub, RyoManager, and plugins, alongside modular desktop/iMac utilities (`ryoku-widget-unelte-pro`, `ryoku-subshell-noctalia-nomarchy`, atomic pacman i18n persistence, and crash/agent workflows) compatible with both **Ryoku Linux 2** and **Omarchy 4.6.1**. Everything under `traduceri-romana-i18n/` and `bare-widgeturi-si-ryoku-hub/` is ready to cherry-pick directly into upstream Ryoku.
