# RYOKU-SKILL.md — Sistem de Operare Maleabil pentru Agenți AI (Andrei • Ryoku Linux 2 & Omarchy 4.6.1)

Acest fișier este ghidul tehnic central și regula de protecție pentru **toți agenții AI** care lucrează pe acest sistem (`Antigravity / Agy`, `Amp`, `RyokuCode`, `Claude Code`, `OpenCode`, `Ryoni`, `Ollama`).

---

## 1. REGULA ABSOLUTĂ DE PROTECȚIE (OBLIGATORIE!)
1. **LIMBA ROMÂNĂ ÎNTOTDEAUNA:** Orice răspuns, mesaj, notificare, raport, UI nou creat sau modificare se face **exclusiv în limba română**. Se păstrează „Găsește / Găsire” (fără „Caută / Căutare”) și „Program / Programe” (fără „Aplicație / Aplicații / Apps”).
2. **ZERO ȘTERGERE / RESETARE:** Niciun agent AI și nicio comandă de reparare (`ryoku repara`, `ryoku doctor`, `pacman -Syu`, `ryoku update`) **NU are voie** să șteargă, să reseteze sau să suprascrie:
   - Traducerile în limba română (`~/.config/ryoku/i18n/ro.json`, `~/.local/bin/ryoku-aplica-romana`, `~/.local/share/ryoku-ro-persist/`);
   - Uneltele custom `ryoku-*` (`~/.local/bin/ryoku-*`), widget-urile (`ryoku-widget-unelte-pro`), barele (`Nomarchy`, `Noctalia Nomarchy Pro`, `Noctalia`, `Cyber-Litic`, `Dynamic Island`, `Hyperion`);
   - Personalizările din `user.lua`, `user-binds.json`, `ClockOptions.qml`, `WidgetMenu.qml`, `Source.qml`;
   - Traducerile și modulele **OmaImage**, **OmaVector**, **OmaEdit**, **OmaRAW**, **OmaBroadcast**, **RyoManager**, **Flea**.
3. **CALITATE STUDIO OBLIGATORIE CA OMAIMAGE (FĂRĂ PROGRAME „DE 2 LEI”):** Este strict interzisă generarea de prototipuri goale, webview-uri lente sau programe incomplete. Fiecare program desktop nou se construiește cu **subagenți specializați + audit independent + QC**, compilat nativ (`C++20 + Qt6`, `ccache + mold`), cu design minimalist **OmaImage Dark Studio** (top-bar `32px`, spații de lucru centrate, pânză goală curată `#0B0E13`, panouri hairline) și funcții 100% reale și verificate.
4. **AI STUDIO EXCLUSIV LOCAL CA ÎN OMAIMAGE (FĂRĂ OLLAMA & FĂRĂ GEMINI):** Ori de câte ori un program trebuie să aibă AI, se integrează **motoarele GPU locale din OmaImage** prin `/usr/bin/omarchy models` (`z-image-turbo-sdcpp` — **Z-Image Turbo**, `flux2-klein-4b-sdcpp` — **FLUX.2 Klein 4B**, `ace-step-1.5-turbo-acestep` — **ACE-Step 1.5 Turbo**, cu cheia `~/.config/omarchy/agent-local/key`, plus OpenCV / SAM / Whisper RO offline și traducere prompturi RO → EN), **FĂRĂ** Ollama și **FĂRĂ** Gemini / chei cloud.
5. **BACKUP OBLIGATORIU & PROTECȚIE BOOT:** Înainte de orice modificare riscantă se face backup în `~/.ryoku-backup/`. **NU modifica** parametrii **Thunderbolt 3 & SSD NVMe 4 TB** din `/boot/limine.conf` decât la cererea explicită a utilizatorului.

---

## 2. DECLANȘATOR PERMANENT GITHUB (`pune tot ce am facut pe github`)
**REGULĂ PERMANENTĂ:** Ori de câte ori utilizatorul (Andrei) scrie mesajul scurt **„pune tot ce am facut pe github”** sau **„pune pe github tot ce am facut noi”**, agentul AI trebuie să execute automat:
1. Rulare `/home/andrei15/.local/bin/ryoku-sync-github` pentru a colecta toate scripturile `ryoku-*`, traducerile RO, barele, widget-urile, configurările Hyprland/gaming și integrarea OmaTools;
2. Creșterea versiunii (tag Git), actualizarea `README.md`, commit & push cu `git` / `gh` pe contul `calianconstantin70-dotcom/ryoku-linux-pro-ro` (compatibil atât cu Ryoku Linux 2, cât și cu Omarchy 4.6.1);
3. Raportarea în limba română a fișierelor actualizate, a link-ului exact de Release și a mesajului pentru Carlos (`@neur0map`).

---

## 3. HARTA EXACTĂ A SISTEMULUI (`iMac 19,1 • i5-9600K • Radeon Pro 580X • 24 GB RAM • SSD 4TB`)
- **Compositor Hyprland:** `~/.config/hypr/user.lua`, `settings.lua`, `keyboard.lua` (`F5 -> £`, `F6 -> €`), `~/.config/quickshell/keys/user-binds.json`.
- **Shell & Subshell-uri (Quickshell):** `~/.config/quickshell/shell/`, `~/.config/ryoku/subshells/`, `~/.local/share/ryoku/subshells/`.
- **Teme & Aether:** `~/.config/ryoku/themes/`, `~/.config/omarchy/themes/`.
- **Gaming & Hardware GPU / Ventilatoare:**
  - `~/.local/bin/ryoku-gamming` (`off` oprește tearing/V-Sync off), `~/.local/bin/ryoku-game-launch`, `~/.local/bin/ryoku-amd`
  - `~/.config/vkBasalt/vkBasalt.conf` (`ENABLE_VKBASALT=1`, `cas 0.65`, `tonemap`, tasta `Home`)
  - `/etc/imac-fanctl70.conf` & `~/.local/bin/ventilatoare-imac19-1-ryoku.sh`
- **Suita OmaTools & Proiecte:**
  - `~/.local/bin/omaimage`, `omapdf`, `omaencode`, `omavector`, `omaedit`, `omaraw`, `omabroadcast`, `ryomanager`, `localsend`
  - `/home/andrei15/Proiecte/Programe-Sursa/OmaImage/`, `/home/andrei15/Proiecte/Programe-Sursa/OmaPDF/`, `/home/andrei15/Proiecte/Programe-Sursa/OmaEncode/`, `/home/andrei15/Proiecte/Proiectul-Meu-AI/`, `/home/andrei15/Documente/Ryoku Pro/`

---

## 4. Technical Reference for AI Agents (English Architecture Summary)
- Treat `~/.local/bin/ryoku-aplica-romana` as the single source of truth for UI & localization persistence. Run `ryoku-aplica-romana --sync` after adding new desktop overrides or QML patches.
- System CLI entrypoints via `/home/andrei15/.local/bin/ryoku` (symlinked at `/usr/local/bin/ryoku`): `tema`, `bara`, `gaming [maxim|silentios|opreste]`, `repara`, `status`, `help`.
- Crash reports live in `~/.local/state/ryoku/crash-reports/` via `ryoku-crash-doctor`. Always apply minimal, surgical fixes and preserve all Romanian customizations.
