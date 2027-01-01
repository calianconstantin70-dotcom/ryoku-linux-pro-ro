# RYOKU-SKILL.md — Sistem de Operare Maleabil pentru Agenți AI (Andrei • Ryoku Linux 2 & Omarchy 4.6.1)

Acest fișier este ghidul tehnic central și regula de protecție pentru **toți agenții AI** care lucrează pe acest sistem (`Antigravity / Agy`, `Microsoft FreeHand`, `Amp`, `RyokuCode`, `Claude Code`, `Ryoni`, `Ollama`).

---

## 1. REGULA ABSOLUTĂ DE PROTECȚIE (OBLIGATORIE!)
1. **LIMBA ROMÂNĂ ÎNTOTDEAUNA:** Orice răspuns, mesaj, notificare, raport, UI nou creat sau modificare se face **exclusiv în limba română**. Se păstrează „Găsește / Găsire” (fără „Caută / Căutare”) și „Program / Programe” (fără „Aplicație / Aplicații / Apps”).
2. **ZERO ȘTERGERE / RESETARE:** Niciun agent AI și nicio comandă de reparare (`ryoku repara`, `ryoku doctor`, `pacman -Syu`, `ryoku update`) **NU are voie** să șteargă, să reseteze sau să suprascrie:
   - Traducerile în limba română (`~/.config/ryoku/i18n/ro.json`, `~/.local/bin/ryoku-aplica-romana`, `~/.local/share/ryoku-ro-persist/`);
   - Uneltele custom `ryoku-*` (`~/.local/bin/ryoku-*`), widget-urile (`ryoku-widget-unelte-pro`), barele (`Nomarchy`, `Noctalia Nomarchy Pro`, `Noctalia`, `Cyber-Litic`, `Dynamic Island`, `Hyperion`);
   - Personalizările din `user.lua`, `user-binds.json`, `ClockOptions.qml`, `WidgetMenu.qml`, `Source.qml`;
   - Traducerile și modulele **OmaImage**, **OmaVector**, **OmaEdit**, **OmaRAW**, **OmaBroadcast**, **RyoManager**, **Flea**.
3. **CALITATE STUDIO OBLIGATORIE — METODA DE STUDIO A LUI GAVIN (FĂRĂ PROGRAME „DE 2 LEI”):** Este strict interzisă generarea de prototipuri goale, webview-uri lente sau programe incomplete. Orice program, joc, bară, widget sau site web construit pentru Andrei respectă obligatoriu **Cele 5 Reguli de Aur de Studio** din secțiunea `1B` de mai jos.
4. **AI STUDIO EXCLUSIV LOCAL CA ÎN OMAIMAGE (FĂRĂ OLLAMA & FĂRĂ GEMINI):** Ori de câte ori un program trebuie să aibă AI, se integrează **motoarele GPU locale din OmaImage** prin `/usr/bin/omarchy models` (`z-image-turbo-sdcpp` — **Z-Image Turbo**, `flux2-klein-4b-sdcpp` — **FLUX.2 Klein 4B**, `ace-step-1.5-turbo-acestep` — **ACE-Step 1.5 Turbo**, cu cheia `~/.config/omarchy/agent-local/key`, plus OpenCV / SAM / Whisper RO offline și traducere prompturi RO → EN), **FĂRĂ** Ollama și **FĂRĂ** Gemini / chei cloud.
5. **BACKUP OBLIGATORIU, `opencl-amd` & PROTECȚIE BOOT:** Înainte de orice modificare riscantă se face backup în `~/.ryoku-backup/`. **NU atinge `opencl-amd` (`1:10.2.0-1`)** — păstrează **Blender exclusiv prin Flatpak** (nu `pacman`). **NU modifica** parametrii **Thunderbolt 3 & SSD NVMe 4 TB** din `/boot/limine.conf` decât la cererea explicită a utilizatorului. Rezoluția aleasă de Andrei pe `iMac 19,1` este **4K (`3840×2160@60Hz`)** cu kernelul standard `linux-cachyos`.

---

## 1B. METODA DE STUDIO A LUI GAVIN (OMATOOLS PRO) — CELE 5 REGULI DE AUR OBLIGATORII
**REGULĂ PERMANENTĂ:** De acum înainte, **absolut ORICE** program, joc, bară, widget sau site web construit pentru Andrei trebuie să iasă **100% la nivel profesional DE STUDIO (mai tare ca Gavin!)** și **NICIODATA** un program simplu / „de 2 lei”:

1. **ARHITECTURĂ MODULARĂ DE STUDIO (INTERZIS UN SINGUR FIȘIER `main.cpp`):**
   - Orice program nou (`C++20 + Qt6`, compilat cu `CMake + Ninja`, `ccache + mold`) se organizează curat pe foldere profesionale:
     - `src/core/` (logică, model de date, salvare/export, undo/redo)
     - `src/ui/` (fereastra principală, panouri dockable, dialoguri, teme)
     - `src/widgets/` (controale custom desenate la pixel)
     - `src/gpu/` (accelerare hardware, Vulkan/OpenGL/VAAPI, shadere)
     - `src/tools/` (unelte de editare, efecte, procesare, integrare AI)
     - `resources/icons/` (pictograme SVG vectoriale fine)
     - `i18n/` (traducere completă **100% Limba Română** implicit + comutator rapid `RO / EN`).
2. **INTERFAȚĂ CUSTOM DESENATĂ LA PIXEL (120 FPS — FĂRĂ BUTOANE GRI STANDARD):**
   - Tema întunecată profesională **OmaTools Dark Studio UI** (`#111216` / `#181A20` / `#0B0E13` / `#111722` / accente fine), panouri dockable/redimensionabile, controale desenate custom cu `QPainter` / Vulkan / OpenGL (potențiometre, slidere, benzi de undă, panouri plutitoare), zero lag și pornire sub **0,3 secunde**.
3. **SISTEM REAL DE STRATURI / OBIECTE + ISTORIC NELIMITAT (`Undo / Redo`):**
   - Orice program de editare, grafică, audio, video sau birou trebuie să aibă sistem real de **Straturi / Obiecte** și stivă completă **`QUndoStack` (`Ctrl+Z / Ctrl+Y`)**, plus salvare/export real în formate standard.
4. **VERIFICARE VIZUALĂ OBLIGATORIE CU CAPTURĂ DE ECRAN DUPĂ FIECARE FAZĂ (SECRETUL LUI GAVIN):**
   - După fiecare fază de construcție, **deschide programul pe ecran, fă o captură de ecran (`grim`) și trimite-o către un Subagent Reviewer („ochii critici”)** care verifică alinierea butoanelor, spațierea, contrastul și aspectul de studio.
   - Dacă ceva arată înghesuit, strâmb sau neterminat, **repară-l imediat** înainte să treci la faza următoare.
5. **PROTECȚIE HARDWARE & LUCRU ÎN ECHIPĂ (`Agy + Microsoft FreeHand + Subagenți`):**
   - Respectă întotdeauna **`opencl-amd`** (nu instala Blender prin `pacman`, păstrează-l doar prin Flatpak), fă backup în `~/.ryoku-backup/` înainte de editări și lucrează pe **planuri împărțite în 4 faze** împreună cu subagenții și **Microsoft FreeHand** (coordonare prin `HANDOFF.md`).

---

## 1C. REGULĂ PERMANENTĂ PENTRU UI DE TOP: WIDGET-URI, SUBSHELL-URI, BARE, LAUNCHER & DOCK (INCLUSIV `ryostore` & CARLOS)
De fiecare dată când construim sau modificăm un **Widget**, **Subshell**, **Bară (Bar)**, **Launcher** sau **Dock** în **Quickshell / QML** — atât pentru sistemul local al lui Andrei, cât și pentru **`ryostore`** și **Carlos (`@neur0map`)** — este **STRICT INTERZIS** să facem cutii gri goale, text simplu sau butoane urâte („de 2 lei”). Fiecare element respectă obligatoriu aceste **6 reguli de nivel TOP / STUDIO**:

1. **DESIGN MODERN DE STUDIO & STICLĂ LICHIDĂ (Liquid Glass / Studio Pro):**
   - Panouri elegante cu **blur real** (`MultiEffect` / `FastBlur` / translucență stratificată), margini luminoase fine (`1px` cu gradient subtil), umbre moi realiste, colțuri armonioase și adaptare automata la **toate cele 4 stiluri Ryoku (`Lithic`, `Material`, `Adwaita`, `Fluent`)** + **Mod Luminos / Întunecat**!
2. **ANIMAȚII FLUIDE LA 120 FPS (FĂRĂ SACADĂRI):**
   - Fiecare hover, click, deschidere de meniu, trecere între workspace-uri sau extindere de capsulă (stil Dynamic Island / Noctalia) folosește animații elastice fine (`SpringAnimation` / `NumberAnimation` cu `Easing.OutCubic` / `OutBack`), fără blocaje pe firul principal.
3. **PUTERE REALĂ & FUNCȚII BOGATE (NU DOAR DECOR):**
   - **Bara / Subshell-ul:** Workspace-uri interactive cu previzualizare, **Insula Media & Audio PipeWire** cu undă sonoră animată în timp real, grafice live pentru **CPU, GPU (`AMD Radeon Pro 580X`), VRAM, Temperaturi AppleSMC, RAM și Viteză Rețea**, control rapid volum/luminozitate din rotița mouse-ului (`scroll`), notificări inteligente și buton rapid pentru **AI (`Ryoni` / `Agy` / `FreeHand`)**.
   - **Launcher-ul:** **Găsire instantanee și exactă după nume și cuvinte-cheie (FĂRĂ căutare fuzzy — cum trebuie!)** pentru programe, fișiere, comenzi terminale, calculator matematic live, conversii valutare/unități, găsire web și comenzi AI directe!
   - **Dock-ul:** Efect fluid de mărire la hover, indicator pentru programele deschise, previzualizare ferestre, fixare (`pin`) cu drag-and-drop și ascundere inteligentă (`auto-hide`).
   - **Widget-urile:** Date reale actualizate live (meteo, ceas analog/digital de studio, monitor hardware detaliat, lansator rapid AI/unelte, player muzical cu copertă și spectru audio).
4. **VERIFICARE VIZUALĂ OBLIGATORIE CU CAPTURĂ DE ECRAN (`grim` + Agent Reviewer):**
   - După ce creezi sau modifici orice Widget, Subshell, Bară, Launcher sau Dock, **pornește-l pe ecran, fă o captură de ecran (`grim`) și inspectează-l vizual cu un Subagent Reviewer!** Dacă arată înghesuit, nealiniat sau banal, **rafinează-l imediat** până arată ca o capodoperă de design!
5. **100% LIMBA ROMÂNĂ (+ SUPORT EN IMPECABIL PENTRU `ryostore`):**
   - Afișează implicit în **Limba Română** pe sistemul lui Andrei (`Găsește / Găsire`, `Program / Programe`) și include suport bilingv complet (**Engleză + Română**) ori de câte ori publicăm în **`ryostore` / GitHub** sau trimitem către Carlos (`@neur0map`).
6. **CONFORMITATE 100% CU REGULILE OFICIALE `ryostore` (Develop | Ryoku) PENTRU CARLOS (`@neur0map`):**
   - Orice Widget, Subshell, Bară, Dock sau Launcher creat pentru `ryostore` / Carlos trebuie să treacă automat toate verificările oficiale din prima:
     - Folosește exclusiv **`Spawn`** (niciodată `Quickshell.execDetached` direct);
     - Generează **`ownerId` unic per instanță** pentru orice componentă/widget;
     - **Ascunde automat** orice buton care depinde de un program opțional dacă acesta nu este instalat pe o instalare curată de Ryoku;
     - Verifică întregul cod QML cu **`qmlcachegen`** (zero erori și zero warning-uri);
     - Testează vizual cu **`ryostore test <nume>`** în **toate cele 4 stiluri (`Lithic`, `Material`, `Adwaita`, `Fluent`) + Light/Dark mode**, generează **5 capturi de ecran clare (`1280×720` / `1920×1080`)** în `screenshots/`, completează impecabil `item.toml` și `README.md` (sub 250 cuvinte) și urcă totul pe **GitHub** gata de **`ryostore submit`**!

---

## 1D. MONITOR AUTOMAT PENTRU „ZEN BY RYOKU” (COMPOSITOR WAYLAND)
- **Obiectiv permanent:** Monitorizarea automată a lansării noului compositor Wayland **Zen by Ryoku** anunțat de **Carlos (`@neur0map`)** pe YouTube.
- **Monitorizare activă:**
  - Script dedicat: `/home/andrei15/.local/bin/ryoku-zen-watch` (verifică organizația GitHub `Ryoku-dev` prin `gh api` / `curl` și site-ul `https://ryoku.dev` pentru orice depozit, pagină sau lansare nouă numită `zen` / `ryoku-zen`, excluzând automat `zen-browser`).
  - Integrat în: `ryoku-sync-github`, pornirea terminalului (`~/.config/fish/user.fish`, `~/.zshrc`, `~/.bashrc` — cache 6h, 0 ms lag) și timer-ul `systemd --user` **`ryoku-zen-watch.timer`** (de 2 ori pe zi, cu notificare desktop `notify-send` în română imediat ce apare prima versiune publică).
- **Plan imediat când se lansează prima versiune publică de test:**
  1. **Anunț imediat în limba română** către Andrei cu link-ul exact de GitHub / lansare.
  2. **Traducere 100% în limba română** (inclusiv panoul interactiv de setări vizuale, păstrând terminologia `Găsește / Găsire`, `Program / Programe`).
  3. **Testare în siguranță pe `iMac 19,1` (`AMD Radeon Pro 580X`):** păstrează **Hyprland** intact ca sesiune principală de rezervă; **NU atinge `opencl-amd` (`1:10.2.0-1`)** și **NU modifica `/boot/limine.conf`**.
  4. **Contribuție upstream:** trimite traducerea completă în limba română către Carlos (`@neur0map`).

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
  - `~/.local/bin/omaimage`, `omasynth`, `omapaint`, `omamotion`, `omapdf`, `omaencode`, `omavector`, `omaedit`, `omaraw`, `omabroadcast`, `ryomanager`, `localsend`, `freehand`, `freehand-desktop` (în `ryoku-ai-agents`)
  - `/home/andrei15/Proiecte/Programe-Sursa/OmaImage/`, `/home/andrei15/Proiecte/Programe-Sursa/OmaSynth/`, `/home/andrei15/Proiecte/Programe-Sursa/OmaPaint/`, `/home/andrei15/Proiecte/Programe-Sursa/OmaMotion/`, `/home/andrei15/Proiecte/Programe-Sursa/OmaPDF/`, `/home/andrei15/Proiecte/Programe-Sursa/OmaEncode/`, `/home/andrei15/Proiecte/Proiectul-Meu-AI/`, `/home/andrei15/Documente/Ryoku Pro/`

---

## 4. Technical Reference for AI Agents (English Architecture Summary)
- Treat `~/.local/bin/ryoku-aplica-romana` as the single source of truth for UI & localization persistence. Run `ryoku-aplica-romana --sync` after adding new desktop overrides or QML patches.
- System CLI entrypoints via `/home/andrei15/.local/bin/ryoku` (symlinked at `/usr/local/bin/ryoku`): `tema`, `bara`, `gaming [maxim|silentios|opreste]`, `repara`, `status`, `help`.
- Crash reports live in `~/.local/state/ryoku/crash-reports/` via `ryoku-crash-doctor`. Always apply minimal, surgical fixes and preserve all Romanian customizations.
