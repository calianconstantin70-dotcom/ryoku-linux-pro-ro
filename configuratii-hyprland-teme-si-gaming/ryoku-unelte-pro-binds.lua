-- ryoku-unelte-pro-binds.lua — Toate keybind-urile & regulile Ryoku Unelte Pro (portabil, 100% os.getenv("HOME"))
-- Inclus automat din ~/.config/hypr/user.lua de către install.sh din ryoku-linux-pro-ro.

local HOME = os.getenv("HOME") or ""
local BIN  = HOME .. "/.local/bin"

local function r_open(title, script)
    return hl.dsp.exec_cmd("env SHELL=/bin/bash " .. BIN .. "/ryoku-open '" .. title .. "' " .. BIN .. "/" .. script)
end

-- Reguli de fereastră flotantă pentru uneltele TUI (fzf)
hl.window_rule({
    name   = "float-ryoku-pkg-tui",
    match  = { class = "^(ryoku-pkg-tui|ryoku-run|ryoku-flathub|ryoku-amd|ryoku-volum|ryoku-keyboard|ryoku-maus|ryoku-telefonecran|ryoku-vreme|ryoku-media-convert|ryoku-group|ryoku-inregistrare-audio|ryoku-telecomanda|ryoku-keyboard-ecran|ryoku-traducere|ryoku-world|ryoku-exel|ryoku-video|ryoku-viteza|ryoku-media)$" },
    float  = true,
    size   = { "monitor_w * 0.80", "monitor_h * 0.75" },
    center = true,
})

hl.window_rule({
    name  = "pip-camere-ddms",
    match = { title = "^(Ryoku-Camere-PiP)$" },
    float = true,
    pin   = true,
})

-- Helper ca să legăm simultan ALT și MOD5 (Option dreapta pe layout RO)
local function bind_alt(key, fn)
    hl.unbind("SUPER + ALT + " .. key)
    hl.bind("SUPER + ALT + " .. key, fn)
    hl.unbind("SUPER + MOD5 + " .. key)
    hl.bind("SUPER + MOD5 + " .. key, fn)
end

-- Meniul / Lansatorul Nomarchy ("Start... -> Programe, Aspect, Acțiuni rapide, Stil & Aspect")
hl.unbind("SUPER + F1")
hl.bind("SUPER + F1", hl.dsp.exec_cmd(BIN .. "/omarchy menu toggle"))
hl.unbind("SUPER + Space")
hl.bind("SUPER + Space", hl.dsp.exec_cmd(BIN .. "/omarchy menu toggle"))
hl.unbind("SUPER + SPACE")
hl.bind("SUPER + SPACE", hl.dsp.exec_cmd(BIN .. "/omarchy menu toggle"))

-- Meniuri Pachete & Lansator (fzf)
bind_alt("I", r_open("Ryoku • Instalare Pachete",  "ryoku-pkg-install"))
bind_alt("A", r_open("Ryoku • Instalare AUR",      "ryoku-aur-install"))
bind_alt("R", r_open("Ryoku • Lansator Comenzi",   "ryoku-run"))
bind_alt("X", r_open("Ryoku • Eliminare Pachete",  "ryoku-pkg-remove"))
bind_alt("P", r_open("Ryoku • Meniu Pachete",      "ryoku-apps"))

-- Grup ferestre, Programe Web & Convertor Media (MP)
hl.unbind("SUPER + ALT + G")
hl.bind("SUPER + ALT + G", hl.dsp.exec_cmd(BIN .. "/ryoku-group --smart-toggle"))
bind_alt("T", r_open("Ryoku • Grup Ferestre",   "ryoku-group"))
bind_alt("W", r_open("Ryoku • Programe Web",    "ryoku-webprog"))
bind_alt("E", r_open("Ryoku • Convertor Media", "ryoku-media-convert"))

-- Flathub, AMD, Disc Pro, Plugin-uri, Viteză, Camere (generic!)
bind_alt("B", r_open("Ryoku • Manager Flathub",       "ryoku-flathub"))
bind_alt("C", r_open("Ryoku • AMD Adrenalin Control", "ryoku-amd"))
bind_alt("D", r_open("Ryoku • Disc Pro & SMART",      "ryoku-disc-pro"))
bind_alt("Q", r_open("Ryoku • Manager Plugin-uri",    "ryoku-plugin"))
bind_alt("J", r_open("Ryoku • Test Viteză",           "ryoku-viteza"))
bind_alt("N", r_open("Ryoku • Camere Supraveghere",   "ryoku-camere"))

-- Volum, Tastatură, Traducător, Vectorial
hl.unbind("SUPER + CONTROL + ALT + V")
hl.bind("SUPER + CONTROL + ALT + V", r_open("Ryoku • Volum & Vizualizator", "ryoku-volum"))
hl.unbind("SUPER + MOD5 + L")
hl.bind("SUPER + MOD5 + L",          r_open("Ryoku • Volum & Vizualizator", "ryoku-volum"))
bind_alt("K", r_open("Ryoku • Tastatură & Keybind-uri", "ryoku-keyboard"))
bind_alt("Y", r_open("Ryoku • Traducător Universal",    "ryoku-traducere"))
bind_alt("V", r_open("Ryoku • Studio Vectorial",        "ryoku-vector"))

-- Combinații SUPER + SHIFT + ALT
local function bind_shift_alt(key, fn)
    hl.unbind("SUPER + SHIFT + ALT + " .. key)
    hl.bind("SUPER + SHIFT + ALT + " .. key, fn)
    hl.unbind("SUPER + SHIFT + MOD5 + " .. key)
    hl.bind("SUPER + SHIFT + MOD5 + " .. key, fn)
end

bind_shift_alt("M", r_open("Ryoku • Control Mouse & Trackpad",   "ryoku-maus"))
bind_shift_alt("C", r_open("Ryoku • Telefon pe Ecran & Sunet",   "ryoku-telefonecran"))
bind_shift_alt("W", r_open("Ryoku • Stație Meteo Completă",      "ryoku-vreme"))
bind_shift_alt("I", r_open("Ryoku • Studio Înregistrare Audio",  "ryoku-inregistrare-audio"))
bind_shift_alt("T", r_open("Ryoku • Telecomandă Smart TV",       "ryoku-telecomanda"))
bind_shift_alt("P", r_open("Ryoku • Pilot Automatizări",         "ryoku-pilot"))
bind_shift_alt("V", r_open("Ryoku • Studio Editare Video",       "ryoku-video"))

-- Combinații SUPER + SHIFT
hl.unbind("SUPER + SHIFT + G")
hl.bind("SUPER + SHIFT + G", hl.dsp.exec_cmd(BIN .. "/ryoku-gamming folder"))
hl.unbind("SUPER + SHIFT + S")
hl.bind("SUPER + SHIFT + S", hl.dsp.exec_cmd(BIN .. "/ryoku-screenshot"))
hl.unbind("Print")
hl.bind("Print",             hl.dsp.exec_cmd(BIN .. "/ryoku-screenshot"))
hl.unbind("SUPER + SHIFT + R")
hl.bind("SUPER + SHIFT + R", hl.dsp.exec_cmd(BIN .. "/ryoku-stop-record"))
hl.unbind("SUPER + SHIFT + K")
hl.bind("SUPER + SHIFT + K", r_open("Ryoku • Tastatură Virtuală",     "ryoku-keyboard-ecran"))
hl.unbind("SUPER + SHIFT + O")
hl.bind("SUPER + SHIFT + O", r_open("Ryoku • Studio Documente Word",  "ryoku-world"))
hl.unbind("SUPER + SHIFT + U")
hl.bind("SUPER + SHIFT + U", r_open("Ryoku • Studio Foi de Calcul",   "ryoku-exel"))

-- Submap Game Mode (CTRL+SHIFT+F12 deblochează)
hl.define_submap("gamemode", function()
    bind_alt("K", r_open("Ryoku • Tastatură & Keybind-uri", "ryoku-keyboard"))
    bind_alt("N", r_open("Ryoku • Camere Supraveghere",     "ryoku-camere"))
    hl.bind("CONTROL + SHIFT + F12", function()
        hl.dispatch(hl.dsp.submap("reset"))
    end)
end)

-- Încarcă dinamic bind-urile create de ryoku-keyboard
do
    local ckb_path = HOME .. "/.config/hypr/custom-keybinds.conf"
    local cf = io.open(ckb_path, "r")
    if cf then
        for line in cf:lines() do
            local clean = line:gsub("%s*#.*$", "")
            local mods, key, cmd = clean:match("^%s*bind%s*=%s*([^,]+)%s*,%s*([^,]+)%s*,%s*exec%s*,%s*(.+)%s*$")
            if mods and key and cmd then
                local mod_str = mods:gsub("%s+", " + "):gsub("^%s*%+%s*", ""):gsub("%s*%+%s*$", "")
                local combo = mod_str .. " + " .. key:match("^%s*(.-)%s*$")
                hl.unbind(combo)
                hl.bind(combo, hl.dsp.exec_cmd(cmd))
            end
        end
        cf:close()
    end
end

-- Încarcă setările persistente Tastatură & Mouse dacă există
pcall(dofile, HOME .. "/.config/hypr/ryoku-input-overrides.lua")
