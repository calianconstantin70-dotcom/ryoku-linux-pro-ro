-- --- hypr/user.lua --------------------------------------------------------
-- Your Hyprland overrides, in Ryoku's `hl` Lua API. Loaded LAST, so anything
-- here wins over Ryoku's defaults and over Ryoku Settings. Updates never touch
-- it. Reach for it only for raw config the GUI does not expose.
--
-- --- who owns what --------------------------------------------------------
--   Ryoku defaults   the base modules           replaced by updates   don't edit
--   Ryoku Settings   settings*.lua, rebinds.lua the GUI writes these edit in-app
--   you              this file (edit it here); whole-file forks in user_edits  yours
--
-- --- take over a whole module ---------------------------------------------
-- Copy it into the overlay at the same path and edit there, e.g.
--   ~/.config/ryoku/user_edits/hypr/modules/binds.lua
-- You then own that file: `ryoku doctor` warns when an update changes the
-- original, and `ryoku reset hypr/modules/binds.lua` hands it back.
--
-- --- examples -------------------------------------------------------------
-- hl.bind("SUPER + SHIFT + T", hl.dsp.exec_cmd("kitty"))
-- hl.window_rule({ name = "float-mpv", match = { class = "mpv" }, float = true })
-- hl.config({ general = { border_size = 3 } })

-- Number Lock oprit la pornire (Ryoku Hub: Input > Numlock on at login)
hl.config({ input = { numlock_by_default = false } })

-- >>> keybinds-omarchy-pe-ryoku (generat automat de keybind-uri-omarchy-pe-ryoku.sh - nu edita manual)

--------------------------------------------------
---- 1. DEZACTIVARE TASTE SPECIFICE --------------
--------------------------------------------------
-- Cerinta explicita: Super + E si Super + B nu fac nimic
hl.unbind("SUPER + E")
hl.unbind("SUPER + B")

-- Cerinta explicita: Super + Shift + B, Super + Shift + Alt + B si Super + Shift + M nu fac nimic
hl.unbind("SUPER + SHIFT + B")
hl.unbind("SUPER + SHIFT + ALT + B")
hl.unbind("SUPER + SHIFT + M")

-- Selector Culoare (Color Picker -> Clipboard Hex + notificare RO)
hl.unbind("SUPER + SHIFT + C")
hl.bind("SUPER + SHIFT + C", hl.dsp.exec_cmd("/usr/bin/ryoku-cmd-color-picker"))

-- Cerinta explicita: Super + T nu face nimic
hl.unbind("SUPER + T")

-- Cerinta explicita: Ctrl + V nu face nimic (interceptat la nivel de compositor)
hl.unbind("CONTROL + V")
hl.bind("CONTROL + V", function() end)

--------------------------------------------------
---- 2. SUPER + N -> EDITOR --------------
--------------------------------------------------
-- Cerinta explicita: Super + N deschide editorul de text
hl.unbind("SUPER + N")
hl.bind("SUPER + N", hl.dsp.exec_cmd("ryoku-app editor"))

--------------------------------------------------
---- 3. SUPER + SHIFT + ENTER -> BROWSER ---------
--------------------------------------------------
-- Cerinta explicita: Super + Shift + Enter deschide Firefox, iar Super + Shift + Alt + Enter deschide Firefox privat
hl.unbind("SUPER + SHIFT + Return")
hl.bind("SUPER + SHIFT + Return", hl.dsp.exec_cmd("firefox || ryoku-app browser"))

hl.unbind("SUPER + SHIFT + ALT + Return")
hl.bind("SUPER + SHIFT + ALT + Return", hl.dsp.exec_cmd("firefox --private-window || ryoku-app browser --private-window || ryoku-app browser --private"))

--------------------------------------------------
---- 4. SUPER + J -> OMARCHY SPLIT ---------------
--------------------------------------------------
-- Cerinta explicita: Super + J face ce facea pe Omarchy (comutare split), NU deschide Ryotunes.
-- Omarchy seteaza dwindle:preserve_split = true. Fara el, Hyprland 0.57 recalculeaza
-- directia splitului la fiecare recalcSizePosRecursive, deci togglesplit pare ca nu face nimic.
hl.config({ dwindle = { preserve_split = true, force_split = 2 } })
hl.unbind("SUPER + J")
hl.bind("SUPER + J", hl.dsp.layout("togglesplit"))

--------------------------------------------------
---- 5. SUPER + W / SUPER + Q --------------------
--------------------------------------------------
-- Cerinta explicita: Super + W ramane neatins (deschide ryogami wallpaper ui pe Ryoku),
-- iar Super + Q continua sa inchida fereastra activa (implicit Ryoku).
-- NU modificam Super + W si NU modificam Super + Q.

--------------------------------------------------
---- 6. OMARCHY: GESTIUNE FERESTRE & TILING ------
--------------------------------------------------
-- Maximizare si Fullscreen stil Omarchy
hl.bind("SUPER + ALT + F",     hl.dsp.window.fullscreen({ mode = "maximized" }))
hl.bind("SUPER + CONTROL + F", hl.dsp.window.fullscreen({ mode = "fullscreen" }))

-- Pop out window (identic cu omarchy-hyprland-window-pop din Omarchy)
-- Prima apasare: pluteste, 1300x900, centrat, fixat (pin) si adus in fata.
-- A doua apasare: revine la tiling. Pe Super + A (Super + O nu mai face nimic).
hl.unbind("SUPER + A")
hl.bind("SUPER + A", function()
    local win = hl.get_active_window()
    if not win or not win.address then return end
    local sel = "address:" .. win.address
    if win.pinned then
        hl.dispatch(hl.dsp.window.pin({ window = sel }))
        hl.dispatch(hl.dsp.window.float({ window = sel, action = "toggle" }))
    else
        hl.dispatch(hl.dsp.window.float({ window = sel, action = "toggle" }))
        hl.dispatch(hl.dsp.window.resize({ window = sel, x = 1300, y = 900 }))
        hl.dispatch(hl.dsp.window.center({ window = sel }))
        hl.dispatch(hl.dsp.window.pin({ window = sel }))
        hl.dispatch(hl.dsp.window.alter_zorder({ window = sel, mode = "top" }))
    end
end)

-- Present the Screen: proiecție TV / monitor extern (SUPER + P)
hl.unbind("SUPER + P")
hl.bind("SUPER + P", hl.dsp.exec_cmd("omarchy-shell shell toggle io.github.akashanil-dev.present"))

-- Scratchpad Omarchy (Super+` / Super+Shift+` / Super+Alt+S / Super+M / Super+S)
hl.bind("SUPER + grave",         hl.dsp.workspace.toggle_special("scratchpad"))
hl.bind("SUPER + SHIFT + grave", hl.dsp.window.move({ workspace = "special:scratchpad", follow = false }))
hl.bind("SUPER + ALT + S",       hl.dsp.window.move({ workspace = "special:scratchpad", follow = false }))
hl.bind("SUPER + M",             hl.dsp.window.move({ workspace = "special:scratchpad", follow = false }))
hl.bind("SUPER + S",             hl.dsp.workspace.toggle_special("scratchpad"))

-- Scratchpad complet special:magic (3 taste noi dedicate, fara SUPER+SHIFT+S / SUPER+S)
hl.bind("SUPER + ALT + Z",       hl.dsp.window.move({ workspace = "special:magic", follow = false }))
hl.bind("SUPER + ALT + O",       hl.dsp.workspace.toggle_special("magic"))
hl.bind("SUPER + ALT + U",       hl.dsp.window.move({ workspace = "e+0", follow = true }))

-- Interschimbare ferestre in directie (Swap)
hl.bind("SUPER + SHIFT + Left",  hl.dsp.window.swap({ direction = "l" }))
hl.bind("SUPER + SHIFT + Right", hl.dsp.window.swap({ direction = "r" }))
hl.bind("SUPER + SHIFT + Up",    hl.dsp.window.swap({ direction = "u" }))
hl.bind("SUPER + SHIFT + Down",  hl.dsp.window.swap({ direction = "d" }))

-- Muta workspace-ul intreg pe alt monitor
hl.bind("SUPER + SHIFT + ALT + Left",  hl.dsp.workspace.move({ monitor = "l" }))
hl.bind("SUPER + SHIFT + ALT + Right", hl.dsp.workspace.move({ monitor = "r" }))
hl.bind("SUPER + SHIFT + ALT + Up",    hl.dsp.workspace.move({ monitor = "u" }))
hl.bind("SUPER + SHIFT + ALT + Down",  hl.dsp.workspace.move({ monitor = "d" }))

-- Muta fereastra activa pe alt monitor
hl.bind("SUPER + SHIFT + CONTROL + Left",  hl.dsp.window.move({ monitor = "l" }))
hl.bind("SUPER + SHIFT + CONTROL + Right", hl.dsp.window.move({ monitor = "r" }))
hl.bind("SUPER + SHIFT + CONTROL + Up",    hl.dsp.window.move({ monitor = "u" }))
hl.bind("SUPER + SHIFT + CONTROL + Down",  hl.dsp.window.move({ monitor = "d" }))

-- Ciclare ferestre si focus monitoare
hl.bind("ALT + Tab",                    hl.dsp.window.cycle_next())
hl.bind("ALT + SHIFT + Tab",            hl.dsp.window.cycle_next({ next = false }))
hl.bind("CONTROL + ALT + Tab",          hl.dsp.focus({ monitor = "+1" }))
hl.bind("CONTROL + ALT + SHIFT + Tab",  hl.dsp.focus({ monitor = "-1" }))

-- Redimensionare fina pas cu pas (code:20 = '-' , code:21 = '=')
hl.bind("SUPER + ALT + code:20",               hl.dsp.window.resize({ x = -25,  y = 0,   relative = true }))
hl.bind("SUPER + ALT + code:21",               hl.dsp.window.resize({ x = 25,   y = 0,   relative = true }))
hl.bind("SUPER + SHIFT + ALT + code:20",       hl.dsp.window.resize({ x = 0,    y = -25, relative = true }))
hl.bind("SUPER + SHIFT + ALT + code:21",       hl.dsp.window.resize({ x = 0,    y = 25,  relative = true }))
hl.bind("SUPER + CONTROL + code:20",           hl.dsp.window.resize({ x = -300, y = 0,   relative = true }))
hl.bind("SUPER + CONTROL + code:21",           hl.dsp.window.resize({ x = 300,  y = 0,   relative = true }))
hl.bind("SUPER + CONTROL + SHIFT + code:20",   hl.dsp.window.resize({ x = 0,    y = -300, relative = true }))
hl.bind("SUPER + CONTROL + SHIFT + code:21",   hl.dsp.window.resize({ x = 0,    y = 300,  relative = true }))

-- Grupare ferestre in Tabs (stil Omarchy) + instrumentul interactiv ryoku-group
hl.config({
    group = {
        groupbar = {
            enabled       = true,
            font_size     = 11,
            height        = 22,
            gradients     = true,
            render_titles = true,
        },
    },
})

hl.unbind("SUPER + G")
hl.bind("SUPER + G",                  hl.dsp.group.toggle())
hl.unbind("SUPER + ALT + G")
hl.bind("SUPER + ALT + G",            hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-group --smart-toggle"))
hl.unbind("SUPER + ALT + Left")
hl.bind("SUPER + ALT + Left",         hl.dsp.window.move({ into_group = "l" }))
hl.unbind("SUPER + ALT + Right")
hl.bind("SUPER + ALT + Right",        hl.dsp.window.move({ into_group = "r" }))
hl.unbind("SUPER + ALT + Up")
hl.bind("SUPER + ALT + Up",           hl.dsp.window.move({ into_group = "u" }))
hl.unbind("SUPER + ALT + Down")
hl.bind("SUPER + ALT + Down",         hl.dsp.window.move({ into_group = "d" }))
hl.unbind("SUPER + ALT + Tab")
hl.bind("SUPER + ALT + Tab",          hl.dsp.group.next())
hl.unbind("SUPER + ALT + SHIFT + Tab")
hl.bind("SUPER + ALT + SHIFT + Tab",  hl.dsp.group.prev())
hl.bind("SUPER + CONTROL + Left",     hl.dsp.group.prev())
hl.bind("SUPER + CONTROL + Right",    hl.dsp.group.next())
hl.bind("SUPER + ALT + mouse_down",   hl.dsp.group.next())
hl.bind("SUPER + ALT + mouse_up",     hl.dsp.group.prev())
hl.bind("SUPER + ALT + T",            hl.dsp.exec_cmd("kitty --class ryoku-pkg-tui --title 'Ryoku • Grup Ferestre' -e __RYOKU_HOME__/.local/bin/ryoku-group"))
hl.bind("SUPER + MOD5 + T",           hl.dsp.exec_cmd("kitty --class ryoku-pkg-tui --title 'Ryoku • Grup Ferestre' -e __RYOKU_HOME__/.local/bin/ryoku-group"))

--------------------------------------------------
---- 7. OMARCHY: ZOOM ----------------------------
--------------------------------------------------
hl.bind("SUPER + CONTROL + Z", function()
    local z = hl.get_config("cursor:zoom_factor") or hl.get_config("cursor.zoom_factor") or 1.0
    hl.config({ cursor = { zoom_factor = z + 1.0 } })
end, { repeating = true })
hl.bind("SUPER + CONTROL + ALT + Z", function()
    hl.config({ cursor = { zoom_factor = 1.0 } })
end)

--------------------------------------------------
---- 8. OMARCHY: APLICATII SI UTILITATI ----------
--------------------------------------------------
hl.bind("SUPER + SHIFT + F",        hl.dsp.exec_cmd("ryoku-app files"))
hl.bind("SUPER + ALT + SHIFT + F",  hl.dsp.exec_cmd("ryoku-app files"))
hl.unbind("SUPER + ALT + Return")
hl.bind("SUPER + ALT + Return",     hl.dsp.exec_cmd("ryoku-app terminal -- tmux new-session -A -s ryoku || kitty -e tmux new-session -A -s ryoku"))
hl.bind("SUPER + CONTROL + Return", hl.dsp.exec_cmd("ryoku-app terminal -- herdr || ryoku-app terminal"))
hl.bind("SUPER + SHIFT + Q", hl.dsp.exec_cmd("gnome-calculator"))
hl.bind("XF86Calculator",           hl.dsp.exec_cmd("qalculate-gtk || gnome-calculator || omacalc"))
hl.bind("SUPER + SHIFT + SLASH",    hl.dsp.exec_cmd("1password || bitwarden || keepassxc"))
hl.unbind("SUPER + K")
hl.bind("SUPER + K",                hl.dsp.exec_cmd("ryoku-shell cheatsheet"))
hl.bind("SUPER + CONTROL + T",      hl.dsp.exec_cmd("ryoku-app terminal -- btop"))
hl.bind("SUPER + SHIFT + T",        hl.dsp.exec_cmd("ryoku-app terminal -- btop"))

--------------------------------------------------
---- 9. OMARCHY: WEB APPS ------------------------
--------------------------------------------------
-- Dezactivat la cererea lui Andrei: SUPER + SHIFT + A nu face nimic
hl.unbind("SUPER + SHIFT + A")
hl.bind("SUPER + SHIFT + ALT + A",       hl.dsp.exec_cmd("xdg-open 'https://grok.com'"))
hl.bind("SUPER + SHIFT + E",             hl.dsp.exec_cmd("xdg-open 'https://app.hey.com'"))
hl.bind("SUPER + SHIFT + ALT + E",       hl.dsp.exec_cmd("xdg-open 'https://app.hey.com/messages/new?display=standalone&new_window=true'"))
hl.bind("SUPER + SHIFT + ALT + G",       hl.dsp.exec_cmd("xdg-open 'https://web.whatsapp.com/'"))
hl.bind("SUPER + SHIFT + CONTROL + G",   hl.dsp.exec_cmd("xdg-open 'https://messages.google.com/web/conversations'"))
hl.bind("SUPER + SHIFT + P",             hl.dsp.exec_cmd("xdg-open 'https://photos.google.com/'"))
hl.bind("SUPER + SHIFT + S",             hl.dsp.exec_cmd("xdg-open 'https://maps.google.com/'"))
hl.bind("SUPER + SHIFT + X",             hl.dsp.exec_cmd("xdg-open 'https://x.com/'"))
hl.bind("SUPER + SHIFT + ALT + X",       hl.dsp.exec_cmd("xdg-open 'https://x.com/compose/post'"))

--------------------------------------------------
---- 10. OMARCHY: HARDWARE & CONTROL RAPID -------
--------------------------------------------------
hl.bind("ALT + XF86AudioPlay",          hl.dsp.exec_cmd("playerctl next"),     { locked = true })
hl.bind("ALT + SHIFT + XF86AudioPlay",  hl.dsp.exec_cmd("playerctl previous"), { locked = true })
-- Cerinta explicita: Eject apasat simplu nu face nimic; tasta Print ramane activa
hl.unbind("XF86Eject")
hl.bind("XF86Eject", function() end, { locked = true })
hl.bind("SUPER + CONTROL + L",          hl.dsp.exec_cmd("ryoku-shell lock"),   { locked = true })
hl.unbind("SUPER + L")
hl.bind("SUPER + L",                    hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-cycle-layout"))
hl.unbind("SUPER + ALT + L")
hl.bind("SUPER + ALT + L",              hl.dsp.exec_cmd("ryoku-shell lock"),   { locked = true })
hl.bind("SUPER + CONTROL + H",          hl.dsp.global("ryoku:quicksettings"))
hl.bind("SUPER + CONTROL + A",          hl.dsp.global("ryoku:quicksettings"))
hl.bind("SUPER + CONTROL + B",          hl.dsp.global("ryoku:quicksettings"))
hl.bind("SUPER + CONTROL + D",          hl.dsp.exec_cmd("ryoku-shell hub open"))
hl.bind("SUPER + CONTROL + P",          hl.dsp.global("ryoku:quicksettings"))
hl.bind("SUPER + CONTROL + SPACE",      hl.dsp.exec_cmd("ryogami wallpaper ui"))
hl.bind("SUPER + CONTROL + W",          hl.dsp.exec_cmd("ryogami wallpaper ui"))
hl.bind("SUPER + SHIFT + CONTROL + SPACE", hl.dsp.exec_cmd("ryoku-shell hub open"))

--------------------------------------------------
---- 11. OMARCHY: CLIPBOARD UNIVERSAL ------------
--------------------------------------------------
-- Super+C copiaza, Super+V lipeste, Super+X taie.
-- Recunoaste automat daca fereastra activa este un terminal (pentru Ctrl+Shift).
-- Super+Ctrl+V deschide managerul de clipboard.
local function send_shortcut_once(mods, key)
    return function()
        hl.dispatch(hl.dsp.send_key_state({ mods = mods, key = key, state = "down" }))
        hl.timer(function()
            hl.dispatch(hl.dsp.send_key_state({ mods = mods, key = key, state = "up" }))
        end, { timeout = 50, type = "oneshot" })
    end
end

local function active_window_is_terminal()
    local win = hl.get_active_window()
    if not win then return false end
    for _, tag in ipairs(win.tags or {}) do
        if tag:gsub("%*$", "") == "terminal" then return true end
    end
    local class = (win.class or ""):lower()
    if class:find("kitty") or class:find("alacritty") or class:find("terminal") or class:find("ghostty") or class:find("foot") or class:find("wezterm") or class:find("konsole") or class:find("^ryoku%-") then
        return true
    end
    return false
end

local function universal_clipboard_shortcut(default_mods, default_key, terminal_mods, terminal_key)
    return function()
        if active_window_is_terminal() then
            send_shortcut_once(terminal_mods, terminal_key)()
        else
            send_shortcut_once(default_mods, default_key)()
        end
    end
end

hl.unbind("SUPER + C")
hl.bind("SUPER + C", universal_clipboard_shortcut("CTRL", "C", "CTRL SHIFT", "C"))

hl.unbind("SUPER + V")
hl.bind("SUPER + V", universal_clipboard_shortcut("CTRL", "V", "CTRL SHIFT", "V"))

hl.unbind("SUPER + X")
hl.bind("SUPER + X", function()
    local win = hl.get_active_window()
    if win and (win.class or ""):lower():find("ryoku%-pkg%-tui") then
        send_shortcut_once("CTRL", "U")()
    else
        send_shortcut_once("CTRL", "X")()
    end
end)

hl.unbind("SUPER + CONTROL + V")
hl.bind("SUPER + CONTROL + V", hl.dsp.global("ryoku:clipboard"))

-- <<< keybinds-omarchy-pe-ryoku

hl.unbind("F5")
hl.unbind("F6")
-- F5 -> £ și F6 -> € nativ instant (0 ms) prin ~/.config/xkb/, fără sleep/wtype
hl.config({ input = { kb_options = "ryoku:f5_sterling,ryoku:f6_euro" } })


--------------------------------------------------
---- 11b. THE DIVISION RESURGENCE (fereastra) -----
--------------------------------------------------
-- Jocul ruleaza in "windowed fullscreen" (FullscreenMode=2 in GameUserSettings.ini),
-- ca sa nu mai apara ecranul negru de la fullscreen-ul exclusiv.
-- Hyprland il pune el in fullscreen (fara mod exclusiv) ca sa acopere bara si
-- sa nu primeasca gaps/bordura; fara blur/shadow, ca sa nu coste GPU.
hl.window_rule({
    name        = "td-resurgence-window",
    match       = { class = "(steam_app_3749720|TheDivision.*|.*Resurgence.*)" },
    fullscreen  = true,
    no_blur     = true,
    no_shadow   = true,
    border_size = 0,
    rounding    = 0,
    decorate    = false,
})

--------------------------------------------------
---- 12. SUPER + O -> OMAIMAGE & OMAEDIT ---------
--------------------------------------------------
-- Super + O deschide OmaImage; OmaEdit pe SUPER + CONTROL + O; OmaVector pe SUPER + CONTROL + ALT + O
hl.unbind("SUPER + O")
hl.bind("SUPER + O", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omaimage"))
hl.unbind("SUPER + CONTROL + O")
hl.bind("SUPER + CONTROL + O", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omaedit"))






-- >>> ryoku-gamming:hypr >>>
-- >>> ryoku-gamming:hypr >>>
hl.bind("SUPER + SHIFT + G", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-gamming folder"))
-- <<< ryoku-gamming:hypr <<<
-- <<< ryoku-gamming:hypr <<<


--------------------------------------------------
---- 13. RYOKU: MENIURI PACHETE (STIL OMARCHY) ---
--------------------------------------------------
hl.window_rule({
    name   = "float-ryoku-pkg-tui",
    match  = { class = "^(ryoku-pkg-tui|ryoku-run|ryoku-flathub|ryoku-amd|ryoku-volum|ryoku-keyboard|ryoku-maus|ryoku-telefonecran|ryoku-vreme|ryoku-media-convert|ryoku-group|ryoku-inregistrare-audio|ryoku-telecomanda|ryoku-keyboard-ecran|ryoku-traducere|ryoku-world|ryoku-exel|ryoku-video|ryoku-viteza|ryoku-media)$" },
    float  = true,
    size   = { "monitor_w * 0.80", "monitor_h * 0.75" },
    center = true,
})

hl.unbind("SUPER + ALT + I")
hl.bind("SUPER + ALT + I", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Instalare Pachete' __RYOKU_HOME__/.local/bin/ryoku-pkg-install"))
hl.unbind("SUPER + ALT + A")
hl.bind("SUPER + ALT + A", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Instalare AUR' __RYOKU_HOME__/.local/bin/ryoku-aur-install"))
hl.unbind("SUPER + ALT + R")
hl.bind("SUPER + ALT + R", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Lansator Comenzi' __RYOKU_HOME__/.local/bin/ryoku-run"))
hl.unbind("SUPER + ALT + X")
hl.bind("SUPER + ALT + X", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Eliminare Pachete' __RYOKU_HOME__/.local/bin/ryoku-pkg-remove"))
hl.unbind("SUPER + ALT + P")
hl.bind("SUPER + ALT + P", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Meniu Pachete' __RYOKU_HOME__/.local/bin/ryoku-apps"))

-- Command (dreapta) + Option (dreapta): pe layout-ul ro, Option dreapta este ISO_Level3_Shift (MOD5)
hl.unbind("SUPER + MOD5 + I")
hl.bind("SUPER + MOD5 + I", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Instalare Pachete' __RYOKU_HOME__/.local/bin/ryoku-pkg-install"))
hl.unbind("SUPER + MOD5 + A")
hl.bind("SUPER + MOD5 + A", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Instalare AUR' __RYOKU_HOME__/.local/bin/ryoku-aur-install"))
hl.unbind("SUPER + MOD5 + R")
hl.bind("SUPER + MOD5 + R", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Lansator Comenzi' __RYOKU_HOME__/.local/bin/ryoku-run"))
hl.unbind("SUPER + MOD5 + X")
hl.bind("SUPER + MOD5 + X", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Eliminare Pachete' __RYOKU_HOME__/.local/bin/ryoku-pkg-remove"))
hl.unbind("SUPER + MOD5 + P")
hl.bind("SUPER + MOD5 + P", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Meniu Pachete' __RYOKU_HOME__/.local/bin/ryoku-apps"))

--------------------------------------------------
---- 14. RYOKU: CAPTURĂ ECRAN + REVENIRE BARĂ ----
--------------------------------------------------
hl.unbind("SUPER + SHIFT + S")
hl.bind("SUPER + SHIFT + S", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-screenshot"))
hl.unbind("Print")
hl.bind("Print", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-screenshot"))

--------------------------------------------------
---- 15. RYOKU: PROGRAME WEB (WEBAPPS) -----------
--------------------------------------------------
hl.unbind("SUPER + ALT + W")
hl.bind("SUPER + ALT + W",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Programe Web' __RYOKU_HOME__/.local/bin/ryoku-webprog"))
hl.unbind("SUPER + MOD5 + W")
hl.bind("SUPER + MOD5 + W", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Programe Web' __RYOKU_HOME__/.local/bin/ryoku-webprog"))
hl.unbind("SUPER + ALT + E")
hl.bind("SUPER + ALT + E",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Convertor Media' __RYOKU_HOME__/.local/bin/ryoku-media-convert"))
hl.unbind("SUPER + MOD5 + E")
hl.bind("SUPER + MOD5 + E", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Convertor Media' __RYOKU_HOME__/.local/bin/ryoku-media-convert"))

-- Manager Flathub & AMD Control (fereastră unică garantată prin ryoku-open)
hl.unbind("SUPER + SHIFT + N")
hl.unbind("SUPER + ALT + V")
hl.unbind("SUPER + MOD5 + V")
hl.unbind("SUPER + ALT + B")
hl.bind("SUPER + ALT + B",   hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Manager Flathub' __RYOKU_HOME__/.local/bin/ryoku-flathub"))
hl.unbind("SUPER + MOD5 + B")
hl.bind("SUPER + MOD5 + B",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Manager Flathub' __RYOKU_HOME__/.local/bin/ryoku-flathub"))
hl.unbind("SUPER + ALT + C")
hl.bind("SUPER + ALT + C",   hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • AMD Adrenalin Control' __RYOKU_HOME__/.local/bin/ryoku-amd"))
hl.unbind("SUPER + MOD5 + C")
hl.bind("SUPER + MOD5 + C",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • AMD Adrenalin Control' __RYOKU_HOME__/.local/bin/ryoku-amd"))

-- Ryoku Unelte Noi TUI (Volum, Tastatură, Maus, Telefon Ecran, Vreme) — fereastră unică prin ryoku-open
hl.unbind("SUPER + CONTROL + ALT + V")
hl.bind("SUPER + CONTROL + ALT + V", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Volum & Vizualizator' __RYOKU_HOME__/.local/bin/ryoku-volum"))
hl.unbind("SUPER + MOD5 + L")
hl.bind("SUPER + MOD5 + L",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Volum & Vizualizator' __RYOKU_HOME__/.local/bin/ryoku-volum"))
hl.unbind("SUPER + ALT + K")
hl.bind("SUPER + ALT + K",          hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Tastatură & Keybind-uri' __RYOKU_HOME__/.local/bin/ryoku-keyboard"))
hl.unbind("SUPER + MOD5 + K")
hl.bind("SUPER + MOD5 + K",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Tastatură & Keybind-uri' __RYOKU_HOME__/.local/bin/ryoku-keyboard"))
hl.unbind("SUPER + SHIFT + ALT + M")
hl.bind("SUPER + SHIFT + ALT + M",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Control Mouse & Trackpad' __RYOKU_HOME__/.local/bin/ryoku-maus"))
hl.unbind("SUPER + SHIFT + MOD5 + M")
hl.bind("SUPER + SHIFT + MOD5 + M", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Control Mouse & Trackpad' __RYOKU_HOME__/.local/bin/ryoku-maus"))
hl.unbind("SUPER + SHIFT + ALT + C")
hl.bind("SUPER + SHIFT + ALT + C",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Telefon pe Ecran & Sunet iMac' __RYOKU_HOME__/.local/bin/ryoku-telefonecran"))
hl.unbind("SUPER + SHIFT + MOD5 + C")
hl.bind("SUPER + SHIFT + MOD5 + C", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Telefon pe Ecran & Sunet iMac' __RYOKU_HOME__/.local/bin/ryoku-telefonecran"))
hl.unbind("SUPER + SHIFT + ALT + W")
hl.bind("SUPER + SHIFT + ALT + W",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Stație Meteo Completă' __RYOKU_HOME__/.local/bin/ryoku-vreme"))
hl.unbind("SUPER + SHIFT + MOD5 + W")
hl.bind("SUPER + SHIFT + MOD5 + W", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Stație Meteo Completă' __RYOKU_HOME__/.local/bin/ryoku-vreme"))

-- Ryoku Înregistrare Audio, Telecomandă Smart TV & Studio Desen (fereastră unică prin ryoku-open)
hl.unbind("SUPER + SHIFT + ALT + I")
hl.bind("SUPER + SHIFT + ALT + I",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Înregistrare Audio' __RYOKU_HOME__/.local/bin/ryoku-inregistrare-audio"))
hl.unbind("SUPER + SHIFT + MOD5 + I")
hl.bind("SUPER + SHIFT + MOD5 + I", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Înregistrare Audio' __RYOKU_HOME__/.local/bin/ryoku-inregistrare-audio"))
hl.unbind("SUPER + SHIFT + ALT + T")
hl.bind("SUPER + SHIFT + ALT + T",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Telecomandă Smart TV' __RYOKU_HOME__/.local/bin/ryoku-telecomanda"))
hl.unbind("SUPER + SHIFT + MOD5 + T")
hl.bind("SUPER + SHIFT + MOD5 + T", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Telecomandă Smart TV' __RYOKU_HOME__/.local/bin/ryoku-telecomanda"))
hl.unbind("SUPER + ALT + D")
hl.bind("SUPER + ALT + D",          hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Disc Pro & SMART' __RYOKU_HOME__/.local/bin/ryoku-disc-pro"))
hl.unbind("SUPER + MOD5 + D")
hl.bind("SUPER + MOD5 + D",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Disc Pro & SMART' __RYOKU_HOME__/.local/bin/ryoku-disc-pro"))
hl.unbind("SUPER + SHIFT + ALT + P")
hl.bind("SUPER + SHIFT + ALT + P",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Pilot Automatizări' __RYOKU_HOME__/.local/bin/ryoku-pilot"))
hl.unbind("SUPER + SHIFT + MOD5 + P")
hl.bind("SUPER + SHIFT + MOD5 + P", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Pilot Automatizări' __RYOKU_HOME__/.local/bin/ryoku-pilot"))
hl.unbind("SUPER + SHIFT + K")
hl.bind("SUPER + SHIFT + K",        hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Tastatură Virtuală pe Ecran' __RYOKU_HOME__/.local/bin/ryoku-keyboard-ecran"))

-- Ryoku Traducere, Word, Excel & Video (fereastră unică prin ryoku-open)
hl.unbind("SUPER + ALT + Y")
hl.bind("SUPER + ALT + Y",          hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Traducător Universal & Interpret Vocal' __RYOKU_HOME__/.local/bin/ryoku-traducere"))
hl.unbind("SUPER + MOD5 + Y")
hl.bind("SUPER + MOD5 + Y",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Traducător Universal & Interpret Vocal' __RYOKU_HOME__/.local/bin/ryoku-traducere"))
hl.unbind("SUPER + SHIFT + O")
hl.bind("SUPER + SHIFT + O",        hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Documente Word & Office' __RYOKU_HOME__/.local/bin/ryoku-world"))
hl.unbind("SUPER + SHIFT + U")
hl.bind("SUPER + SHIFT + U",        hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Foi de Calcul & Excel' __RYOKU_HOME__/.local/bin/ryoku-exel"))
hl.unbind("SUPER + SHIFT + ALT + V")
hl.bind("SUPER + SHIFT + ALT + V",  hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Editare Video & Efecte' __RYOKU_HOME__/.local/bin/ryoku-video"))
hl.unbind("SUPER + MOD5 + V")
hl.bind("SUPER + SHIFT + MOD5 + V", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Editare Video & Efecte' __RYOKU_HOME__/.local/bin/ryoku-video"))
hl.unbind("SUPER + ALT + V")
hl.bind("SUPER + ALT + V",          hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Vectorial OmaVector' __RYOKU_HOME__/.local/bin/ryoku-vector"))
hl.bind("SUPER + MOD5 + V",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Studio Vectorial OmaVector' __RYOKU_HOME__/.local/bin/ryoku-vector"))

-- Ryoku Viteză (Internet & SSD) & Ryoku Media (Descărcare URL)
hl.unbind("SUPER + ALT + J")
hl.bind("SUPER + ALT + J",          hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Test Viteză Internet & SSD/NVMe' __RYOKU_HOME__/.local/bin/ryoku-viteza"))
hl.unbind("SUPER + MOD5 + J")
hl.bind("SUPER + MOD5 + J",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Test Viteză Internet & SSD/NVMe' __RYOKU_HOME__/.local/bin/ryoku-viteza"))
hl.unbind("SUPER + SHIFT + H")
hl.bind("SUPER + SHIFT + H",        hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Descărcare Video & Audio (URL)' __RYOKU_HOME__/.local/bin/ryoku-media"))
hl.unbind("SUPER + ALT + Q")
hl.bind("SUPER + ALT + Q",          hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Manager Plugin-uri Bara Python' __RYOKU_HOME__/.local/bin/ryoku-plugin"))
hl.unbind("SUPER + MOD5 + Q")
hl.bind("SUPER + MOD5 + Q",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Manager Plugin-uri Bara Python' __RYOKU_HOME__/.local/bin/ryoku-plugin"))
hl.unbind("SUPER + ALT + N")
hl.bind("SUPER + ALT + N",          hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Camere Supraveghere DDMs' __RYOKU_HOME__/.local/bin/ryoku-camere"))
hl.unbind("SUPER + MOD5 + N")
hl.bind("SUPER + MOD5 + N",         hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Camere Supraveghere DDMs' __RYOKU_HOME__/.local/bin/ryoku-camere"))
hl.window_rule({
    name  = "pip-camere-ddms",
    match = { title = "^(Ryoku-Camere-PiP)$" },
    float = true,
    pin   = true,
})

-- Pornire automată iconițe Desktop Wayland + protecție bind-uri personalizate
hl.on("hyprland.start", function()
    hl.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-desktop-icons")
    hl.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-protect-custom-binds --silent")
    hl.exec_cmd("flock -n /tmp/corectrl.lock __RYOKU_HOME__/.local/bin/corectrl --minimize-systray")
    hl.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-weather-fx start")
end)

-- Încarcă dinamic bind-urile create de ryoku-keyboard din ~/.config/hypr/custom-keybinds.conf
do
    local ckb_path = (os.getenv("HOME") or "__RYOKU_HOME__") .. "/.config/hypr/custom-keybinds.conf"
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

-- Încarcă setările persistente Tastatură & Mouse din ~/.config/hypr/ryoku-input-overrides.lua
pcall(dofile, (os.getenv("HOME") or "__RYOKU_HOME__") .. "/.config/hypr/ryoku-input-overrides.lua")

-- Submap Game Mode (blocare tastă SUPER în jocuri; CTRL+SHIFT+F12 deblochează)
hl.define_submap("gamemode", function()
    hl.bind("SUPER + ALT + K", hl.dsp.exec_cmd("kitty --class ryoku-pkg-tui --title 'Ryoku • Tastatură & Keybind-uri' -e __RYOKU_HOME__/.local/bin/ryoku-keyboard"))
    hl.bind("SUPER + MOD5 + K", hl.dsp.exec_cmd("kitty --class ryoku-pkg-tui --title 'Ryoku • Tastatură & Keybind-uri' -e __RYOKU_HOME__/.local/bin/ryoku-keyboard"))
    hl.bind("SUPER + ALT + N", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Camere Supraveghere DDMs' __RYOKU_HOME__/.local/bin/ryoku-camere"))
    hl.bind("SUPER + MOD5 + N", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku • Camere Supraveghere DDMs' __RYOKU_HOME__/.local/bin/ryoku-camere"))
    hl.bind("CONTROL + SHIFT + F12", function()
        hl.dispatch(hl.dsp.submap("reset"))
        os.execute("mkdir -p ~/.local/state/ryoku-keyboard && echo 0 > ~/.local/state/ryoku-keyboard/super_locked")
        hl.dispatch(hl.dsp.exec_cmd("hyprctl notify -1 2500 0 'Mod Gaming dezactivat: tasta SUPER a fost deblocată!'"))
    end)
end)

-- Încarcă dinamic bind-urile generate de ryoku-webapp din ~/.config/hypr/webapps-keybinds.conf
do
    local kb_path = (os.getenv("HOME") or "__RYOKU_HOME__") .. "/.config/hypr/webapps-keybinds.conf"
    local f = io.open(kb_path, "r")
    if f then
        for line in f:lines() do
            local clean = line:gsub("%s*#.*$", "")
            local mods, key, cmd = clean:match("^%s*bind%s*=%s*([^,]+)%s*,%s*([^,]+)%s*,%s*exec%s*,%s*(.+)%s*$")
            if mods and key and cmd then
                local mod_str = mods:gsub("%s+", " + "):gsub("^%s*%+%s*", ""):gsub("%s*%+%s*$", "")
                local combo = mod_str .. " + " .. key:match("^%s*(.-)%s*$")
                hl.bind(combo, hl.dsp.exec_cmd(cmd))
            end
        end
        f:close()
    end
end


--------------------------------------------------
---- 16. WAYLAND NATIV PUR & DEBLOCARE FPS JOCURI -
--------------------------------------------------
-- Variabile de mediu pentru Wayland nativ pur (fara fallback X11 global)
hl.env("XDG_SESSION_TYPE",                    "wayland")
hl.env("XDG_CURRENT_DESKTOP",                 "Hyprland")
hl.env("XDG_SESSION_DESKTOP",                 "Hyprland")
hl.env("GDK_BACKEND",                         "wayland")
hl.env("QT_QPA_PLATFORM",                     "wayland")
hl.env("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1")
hl.env("SDL_VIDEODRIVER",                     "wayland")
hl.env("CLUTTER_BACKEND",                     "wayland")
hl.env("MOZ_ENABLE_WAYLAND",                  "1")
hl.env("ELECTRON_OZONE_PLATFORM_HINT",        "wayland")
hl.env("OZONE_PLATFORM",                      "wayland")
hl.env("AMD_VULKAN_ICD",                      "RADV")
hl.env("RADV_PERFTEST",                       "aco")
hl.env("MESA_SHADER_CACHE_MAX_SIZE",          "12G")
hl.env("MESA_SHADER_CACHE_DISABLE",           "false")
hl.env("PROTON_NO_ESYNC",                     "0")
hl.env("PROTON_NO_FSYNC",                     "0")
hl.env("PROTON_ENABLE_NVAPI",                 "0")

-- Randare optimizata AMD Radeon Polaris (RX 580X): desktop fluid fara lag, cursor hardware & zero ecran negru
hl.config({
    general = {
        allow_tearing = false,
    },
    misc = {
        mouse_move_enables_dpms     = true,
        key_press_enables_dpms      = true,
        allow_session_lock_restore  = true,
        enable_anr_dialog           = false,
        animate_manual_resizes      = false,
        animate_mouse_windowdragging = false,
        render_unfocused_fps        = 60,
    },
    cursor = {
        no_hardware_cursors = 0,
        use_cpu_buffer      = 0,
        min_refresh_rate    = 60,
    },
    render = {
        direct_scanout        = 0,
        new_render_scheduling = false,
    },
    debug = {
        damage_tracking = 2,
    },
    decoration = {
        screen_shader = "",
        blur = {
            enabled = false,
        },
        shadow = {
            enabled = false,
        },
    },
})

-- Animații ultra-rapide (zero latență percepută la deschidere/mutare ferestre și workspace-uri)
hl.curve("ryokuFast", { type = "bezier", points = { { 0.12, 0.9 }, { 0.18, 1.0 } } })
hl.animation({ leaf = "windows",     enabled = true, speed = 2.0, bezier = "ryokuFast", style = "popin 94%" })
hl.animation({ leaf = "windowsMove", enabled = true, speed = 1.8, bezier = "ryokuFast" })
hl.animation({ leaf = "workspaces",  enabled = true, speed = 2.0, bezier = "ryokuFast", style = "slide" })
hl.animation({ leaf = "fade",        enabled = true, speed = 2.0, bezier = "ryokuFast" })
hl.animation({ leaf = "layers",      enabled = true, speed = 1.8, bezier = "ryokuFast", style = "fade" })

-- Regula de performanta & tearing pentru jocuri Lutris / Heroic / Wine / Proton
-- (completeaza regula steam-native din modules/window_rules.lua)
hl.window_rule({
    name         = "games-low-latency",
    match        = { class = "^(heroic|lutris|wine|.*\\.exe|.*\\.x86_64|WorldWarLegion.*)$" },
    fullscreen   = true,
    no_blur      = true,
    no_shadow    = true,
    border_size  = 0,
    rounding     = 0,
    decorate     = false,
    opaque       = true,
    idle_inhibit = "fullscreen",
    immediate    = true,
})

hl.window_rule({
    name         = "steam-app-tearing",
    match        = { class = "^(steam_app_.*|wgc|WGC.*|WorldOfWarships.*|WorldOfWarplanes.*|ModernWarships.*|Modern Warships.*|WorldWarLegion.*|gamescope)$" },
    fullscreen   = true,
    no_anim      = true,
    no_blur      = true,
    no_shadow    = true,
    border_size  = 0,
    rounding     = 0,
    decorate     = false,
    opaque       = true,
    idle_inhibit = "fullscreen",
    immediate    = true,
})

-- World of Tanks (1407200): fără tearing/immediate și fără să forțeze launcher-ul WGC în fullscreen negru
hl.window_rule({
    name         = "wot-launcher-safe",
    match        = { class = "^(steam_app_1407200)$" },
    fullscreen   = false,
    immediate    = false,
})
hl.window_rule({
    name         = "wot-client-borderless",
    match        = { class = "^(steam_app_1407200)$", title = "^(W\\.o\\.T\\. Client)$" },
    fullscreen   = true,
    no_anim      = true,
    no_blur      = true,
    no_shadow    = true,
    border_size  = 0,
    rounding     = 0,
    decorate     = false,
    opaque       = true,
    idle_inhibit = "fullscreen",
    immediate    = false,
})

hl.window_rule({
    name      = "steam-ui-zero-lag",
    match     = { class = "^(steam|Steam|steamwebhelper)$" },
    no_anim   = true,
    no_blur   = true,
    no_shadow = true,
    opaque    = true,
})

hl.window_rule({
    name      = "steam-overlay-zero-lag",
    match     = { class = "^(gameoverlayui|SteamOverlay.*)$" },
    no_anim   = true,
    no_blur   = true,
    no_shadow = true,
    border_size = 0,
    rounding  = 0,
})

-- ryoku-stop-record: oprește curat înregistrarea de ecran (pornită din Super+Shift+S -> Rec)
hl.unbind("SUPER + SHIFT + R")
hl.bind("SUPER + SHIFT + R", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-stop-record"))

-- World of Warships (552990): fără tearing/immediate pentru ca Steam Overlay (Shift+Tab) cu GPU pornit să fie cursiv
hl.window_rule({
    name         = "wows-overlay-smooth",
    match        = { class = "^(steam_app_552990|WorldOfWarships.*)$" },
    immediate    = false,
    no_anim      = true,
    no_blur      = true,
    no_shadow    = true,
})

hl.window_rule({
    name      = "electron-chromium-zero-blur",
    match     = { class = "^([Aa]ntigravity|[Cc]ode.*|chromium|brave-browser)$" },
    no_blur   = true,
    no_shadow = true,
    opaque    = true,
})

hl.window_rule({
    name         = "firefox-clear-video",
    match        = { class = "^(firefox|Firefox|org\\.mozilla\\.firefox)$" },
    no_blur      = true,
    no_shadow    = true,
    opaque       = true,
    idle_inhibit = "fullscreen",
})

hl.window_rule({
    name         = "omavector-zero-lag",
    match        = { class = "^(omavector|OmaVector)$" },
    no_blur      = true,
    no_shadow    = true,
    opaque       = true,
    idle_inhibit = "fullscreen",
})

-- Game Vibes: program arcade retro-neon nativ + keybind liber SUPER + CONTROL + G
hl.window_rule({
    name         = "game-vibes-window",
    match        = { class = "^(game-vibes|Game Vibes)$" },
    float        = true,
    center       = true,
    size         = { 1280, 800 },
    no_blur      = true,
    no_shadow    = true,
    opaque       = true,
    idle_inhibit = "fullscreen",
})
hl.unbind("SUPER + CONTROL + G")
hl.bind("SUPER + CONTROL + G", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/game-vibes"))

-- Noile 5 programe Ryoku Pro + reguli fereastră + keybind-uri libere
hl.window_rule({
    name         = "ryoku-hud-overlay",
    match        = { class = "^(ro\\.ryoku\\.GameHud)$" },
    float        = true,
    pin          = true,
    center       = true,
    size         = { 620, 470 },
    no_blur      = true,
    no_shadow    = true,
    opaque       = true,
})
hl.window_rule({
    name         = "ryoku-gtk4-suites",
    match        = { class = "^(ro\\.ryoku\\.(ImacCare|BackupTimeMachine|NikonStudio|CamereAiGuard))$" },
    float        = true,
    center       = true,
    size         = { 1120, 740 },
    no_blur      = true,
})
hl.unbind("SUPER + CONTROL + I")
hl.bind("SUPER + CONTROL + I", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-imac-care"))
hl.unbind("SUPER + CONTROL + M")
hl.bind("SUPER + CONTROL + M", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-hud"), { dont_inhibit = true })
hl.unbind("SUPER + CONTROL + S")
hl.bind("SUPER + CONTROL + S", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-backup"))
hl.unbind("SUPER + CONTROL + N")
hl.bind("SUPER + CONTROL + N", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-nikon-pro"))
hl.unbind("SUPER + CONTROL + C")
hl.bind("SUPER + CONTROL + C", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-camere-ai"))

-- Meniu Omarchy (SUPER + F1; ALT + M dezactivat la cererea lui Andrei), Inteligență Vizuală (SUPER + SHIFT + L) & Plugin Mac Keyboard
hl.unbind("ALT + M")
hl.unbind("SUPER + F1")
hl.bind("SUPER + F1", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omarchy menu toggle"))
hl.unbind("SUPER + SHIFT + L")
hl.bind("SUPER + SHIFT + L", hl.dsp.exec_cmd("/usr/bin/ryoku-cmd-google-lens"))
hl.unbind("SUPER + SHIFT + ALT + E")
hl.bind("SUPER + SHIFT + ALT + E", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-weather-fx cycle"))
hl.unbind("SUPER + CONTROL + ALT + T")
hl.bind("SUPER + CONTROL + ALT + T", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Aether • Studio Teme din Poză' __RYOKU_HOME__/.local/bin/ryoku-aether"))
hl.unbind("SUPER + SHIFT + ALT + F")
hl.bind("SUPER + SHIFT + ALT + F", hl.dsp.exec_cmd("/usr/local/bin/flea --gui"))
local _mk_file = io.open((os.getenv("HOME") or "") .. "/.config/omarchy/plugins/io.github.2strange.mackeyboard/hypr/bindings.lua", "r")
if _mk_file then
    _mk_file:close()
    dofile((os.getenv("HOME") or "") .. "/.config/omarchy/plugins/io.github.2strange.mackeyboard/hypr/bindings.lua")
end

-- Exposé (privire generală ferestre, fără SUPER + ALT)
hl.unbind("SUPER + SHIFT + Tab")
hl.bind("SUPER + SHIFT + Tab", hl.dsp.exec_cmd("omarchy-shell expose toggle"))

-- omalt-tab: comutare ferestre pe ALT + TAB / ALT + SHIFT + TAB
local _ot_path = (os.getenv("HOME") or "") .. "/.config/omarchy/plugins/io.github.codesmith28.omalt-tab/hypr/bindings.lua"
local _ot_file = io.open(_ot_path, "r")
if _ot_file then
    _ot_file:close()
    local _orig_o = _G.o
    _G.o = {
        bind = function(combo, _desc, fn)
            hl.unbind(combo)
            hl.bind(combo, fn)
        end
    }
    dofile(_ot_path)
    _G.o = _orig_o
end


-- Raft Flea persistent (drag-and-drop între programe chiar și după închiderea Flea)
hl.unbind("SUPER + D")
hl.bind("SUPER + D", hl.dsp.exec_cmd("/usr/local/bin/flea shelf toggle"))

-- ryoku-store-f5/f6: F5 -> £, F6 -> € nativ XKB instant (fără exec_cmd care bloca tasta sau launcher-ul)
hl.unbind("F5")
hl.unbind("F6")
hl.config({ input = { kb_options = "ryoku:f5_sterling,ryoku:f6_euro" } })

-- 6 workspace-uri persistente permanente (cerere Andrei)
for i = 1, 6 do
    hl.workspace_rule({ workspace = tostring(i), monitor = "eDP-1", persistent = true })
end

-- CoreCtrl: dacă este deschis din tray, să apară centrat și compact (nu pe tot ecranul)
hl.window_rule({
    name      = "corectrl-compact",
    match     = { class = "^(org\\.corectrl\\.CoreCtrl|corectrl)$" },
    float     = true,
    center    = true,
    size      = { 1040, 680 },
    no_blur   = true,
    no_shadow = true,
})

-- F5 -> £ și F6 -> € se gestionează nativ la nivel XKB fără subshell/wtype
hl.unbind("F5")
hl.unbind("F6")
-- Pas fin de 2% pentru butoanele de volum și luminozitate
hl.unbind("XF86MonBrightnessUp")
hl.bind("XF86MonBrightnessUp",   hl.dsp.exec_cmd("ryoku-cmd-brightness +2"), { locked = true, repeating = true })
hl.unbind("XF86MonBrightnessDown")
hl.bind("XF86MonBrightnessDown", hl.dsp.exec_cmd("ryoku-cmd-brightness -2"), { locked = true, repeating = true })
-- Sincronizare live Antigravity Desktop <-> CLI
hl.unbind("SUPER + SHIFT + ALT + S")
hl.bind("SUPER + SHIFT + ALT + S", hl.dsp.exec_cmd("kitty --class ryoku-pkg-tui --title 'Sincronizare Antigravity' -e __RYOKU_HOME__/.local/bin/agy-sync-status"))
-- Atelier 3D Blender AI (Flatpak + blender-mcp)
hl.unbind("SUPER + CONTROL + ALT + 3")
hl.bind("SUPER + CONTROL + ALT + 3", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-3d"))

-- OmaVector (mutat pe fosta combinație a lui OmaImage), OmaRAW, OmaBroadcast & OmaImage FZF
hl.unbind("SUPER + CONTROL + ALT + O")
hl.bind("SUPER + CONTROL + ALT + O", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omavector"))
hl.unbind("SUPER + CONTROL + ALT + R")
hl.bind("SUPER + CONTROL + ALT + R", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omaraw"))
hl.unbind("SUPER + CONTROL + ALT + B")
hl.bind("SUPER + CONTROL + ALT + B", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omabroadcast"))
hl.unbind("SUPER + CONTROL + ALT + I")
hl.bind("SUPER + CONTROL + ALT + I", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'OmaImage AI • Studio FZF' __RYOKU_HOME__/.local/bin/ryoku-omaimage"))

-- Ryoku Unelte FZF (în loc de ryoku-sh) + toate modulele ascunse din Launcher Nomarchy
hl.unbind("SUPER + CONTROL + ALT + S")
hl.unbind("SUPER + CONTROL + ALT + U")
hl.bind("SUPER + CONTROL + ALT + U", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku Unelte • FZF' __RYOKU_HOME__/.local/bin/ryoku-unelte"))
hl.unbind("SUPER + CONTROL + ALT + F")
hl.bind("SUPER + CONTROL + ALT + F", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku Fișiere • TUI' __RYOKU_HOME__/.local/bin/ryoku-files"))
hl.unbind("SUPER + CONTROL + ALT + Q")
hl.bind("SUPER + CONTROL + ALT + Q", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku QuickShare • LAN' __RYOKU_HOME__/.local/bin/ryoku-quickshare"))
hl.unbind("SUPER + CONTROL + ALT + E")
hl.bind("SUPER + CONTROL + ALT + E", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku AI Enhance' __RYOKU_HOME__/.local/bin/ryoku-ai-enhance"))
hl.unbind("SUPER + CONTROL + ALT + H")
hl.bind("SUPER + CONTROL + ALT + H", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku Prim Ajutor • 112' __RYOKU_HOME__/.local/bin/ryoku-prim-ajutor"))
hl.unbind("SUPER + CONTROL + ALT + D")
hl.bind("SUPER + CONTROL + ALT + D", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku Repară • DIY' __RYOKU_HOME__/.local/bin/ryoku-repara"))
hl.unbind("SUPER + CONTROL + ALT + N")
hl.bind("SUPER + CONTROL + ALT + N", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku Transcrie • RO' __RYOKU_HOME__/.local/bin/ryoku-transcrie"))
hl.unbind("SUPER + CONTROL + ALT + Y")
hl.bind("SUPER + CONTROL + ALT + Y", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku TV Cast • Sony' __RYOKU_HOME__/.local/bin/ryoku-tv-cast"))
hl.unbind("SUPER + CONTROL + ALT + K")
hl.unbind("ALT + Space")
hl.unbind("SUPER + ALT + Space")
hl.unbind("SUPER + SHIFT + ALT + G")
hl.bind("SUPER + SHIFT + ALT + G", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-gamming off"))
hl.unbind("SUPER + CONTROL + ALT + A")
hl.bind("SUPER + CONTROL + ALT + A", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku AI Agents (20+)' __RYOKU_HOME__/.local/bin/ryoku-ai-agents"))
hl.unbind("SUPER + CONTROL + ALT + G")
hl.bind("SUPER + CONTROL + ALT + G", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/ryoku-open 'Ryoku Sync GitHub' __RYOKU_HOME__/.local/bin/ryoku-sync-github"))
hl.unbind("SUPER + CONTROL + ALT + P")
hl.bind("SUPER + CONTROL + ALT + P", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omapdf"))
-- OmaMotion Studio Video & Fantasi AI (C++20 + Qt6 + FFmpeg)
hl.unbind("SUPER + CONTROL + ALT + M")
hl.bind("SUPER + CONTROL + ALT + M", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omamotion"))
-- SUPER + J: comutare split identică cu Omarchy (togglesplit + preserve_split persistent)
hl.config({ dwindle = { preserve_split = true, force_split = 2 } })
hl.unbind("SUPER + J")
hl.bind("SUPER + J", hl.dsp.layout("togglesplit"))

-- Suita completă de keybind-uri pentru TOATE programele Oma (listate în Ryoku Kit -> Ryoku Unelte Pro)
hl.unbind("SUPER + CONTROL + ALT + S")
hl.bind("SUPER + CONTROL + ALT + S", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omasynth"))
hl.unbind("SUPER + SHIFT + CONTROL + P")
hl.bind("SUPER + SHIFT + CONTROL + P", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omapaint"))
hl.unbind("SUPER + CONTROL + ALT + C")
hl.bind("SUPER + CONTROL + ALT + C", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omaencode"))
hl.unbind("SUPER + SHIFT + CONTROL + E")
hl.bind("SUPER + SHIFT + CONTROL + E", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omaedit-ai-studio"))
hl.unbind("SUPER + SHIFT + CONTROL + M")
hl.bind("SUPER + SHIFT + CONTROL + M", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omamesh"))
hl.unbind("SUPER + CONTROL + ALT + W")
hl.bind("SUPER + CONTROL + ALT + W", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omawrite"))
hl.unbind("SUPER + CONTROL + ALT + X")
hl.bind("SUPER + CONTROL + ALT + X", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omataiere"))
hl.unbind("SUPER + SHIFT + CONTROL + V")
hl.bind("SUPER + SHIFT + CONTROL + V", hl.dsp.exec_cmd("__RYOKU_HOME__/.local/bin/omaview open"))
-- Dezactivare scurtături vizualizator (cerere Andrei — vizualizatorul rămâne mereu pornit în poziția curentă)
hl.unbind("SUPER + M")
hl.unbind("SUPER + SHIFT + M")

-- Programe Web stil Omarchy (ryoku-webapp-launch): mereu în tiling, separate de browser
hl.window_rule({
    name  = "ryoku-webapps-native",
    match = { class = "^(ryoku-webapp-.*)$" },
    tag   = "+ryoku-webapp",
    tile  = true,
})
