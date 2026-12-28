# HANDOFF.md — OmaMotion (Echipă: Agy + Subagenți + Microsoft FreeHand)

- **Proiect:** `/home/andrei15/Proiecte/Programe-Sursa/OmaMotion/`
- **Arhitectură:** C++20 + Qt6 (Widgets, Gui, Svg, Network, Concurrent, Test), CMake + Ninja + ccache + mold
- **Design:** OmaImage Dark Studio (`#0B0E13`, `#111722`, `#171E2A`, `#1B2431`, `#293241`, `#22c55e`, `#8B5CF6`)
- **Limbă:** 100% Română implicit + comutator rapid live `RO / EN`
- **Protecție hardware:** `opencl-amd 1:10.2.0-1` neatins; export video prin FFmpeg VAAPI (`/dev/dri/renderD128`) cu fallback CPU automat.

## Plan pe 4 Faze
1. **Faza 1 — Interfața de Studio & Timeline Multi-Strat:**
   - Proprietari: Agy (`theme.hpp`, `i18n.hpp`, `model.*`, `compositor.*`, `preview_widget.*`, `timeline_widget.*`, `mainwindow.*`)
2. **Faza 2 — Keyframe-uri, Titluri Cinematice & Efecte Vizuale:**
   - Proprietari: Agy (curbe Linear / Ease In / Ease Out / Easy Ease / Cubic Bezier, 6 preseturi text, Blur/Glow/Chroma Key/Color Grading/Drop Shadow/Masks)
3. **Faza 3 — Fantasi AI & Audio Beat Sync:**
   - Proprietari: Subagent Backend (`fantasi_ai.*`, `audio_sync.*`, `bg_remover.*`)
   - Modele Fantasi: `z-image-turbo-sdcpp`, `flux2-klein-4b-sdcpp`, `ace-step-1.5-turbo-acestep` via `/usr/bin/omarchy models` + opțional Gemini 4 / Ollama
4. **Faza 4 — Export Video FFmpeg (VAAPI / CPU), Teste, Instalare & GitHub:**
   - Proprietari: Subagent Backend (`video_exporter.*`) + Agy (`export_dialog.*`, `omamotion_tests.cpp`, `.desktop`, `ryoku-kit`, `ryoku-aplica-romana`, `ryoku-sync-github`)

## Notă Microsoft FreeHand
- FreeHand CLI (`freehand`) este configurat pe `kimi-k3.1-pro` (`MOONSHOT_API_KEY`) pentru dezvoltare internă alături de Agy și scos din launcher/meniu/`ryoku-kit`.
- Când este prezentă cheia `MOONSHOT_API_KEY` (sau `GEMINI_API_KEY` / `ANTHROPIC_API_KEY`), FreeHand poate prelua module directe folosind acest `HANDOFF.md`.
