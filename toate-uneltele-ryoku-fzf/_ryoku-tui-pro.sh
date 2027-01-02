#!/usr/bin/env bash
# Ryoku TUI Pro: infrastructură unitară fzf pentru toate uneltele ryoku-*
# - Bară scurtături (--footer) + istoric per unealtă
# - Favorite partajate (~/.local/state/ryoku-fzf-favorites) + Alt+1..9
# - Previzualizare grafică cu chafa / kitty icat pentru imagini, camere DDM's și RAW
# - Selecție multiplă (TAB), copiere rapidă (SUPER+C / Alt+2), fără Telegram

_ryoku_init_tui_pro() {
    local tool_id
    tool_id="$(basename "${0:-ryoku}" | tr -cs 'A-Za-z0-9._-' '_')"
    local hist_dir="${HOME}/.local/state/ryoku-tui-history"
    local fav_dir="${HOME}/.local/state/ryoku-fzf-favorites"
    mkdir -p "${hist_dir}" "${fav_dir}" 2>/dev/null || true
    local hist_file="${hist_dir}/${tool_id}.hist"
    local fav_file="${fav_dir}/${tool_id}.fav"
    touch "${fav_file}" 2>/dev/null || true

    export RYOKU_TUI_TOOL_ID="${tool_id}"
    export RYOKU_TUI_FAV_FILE="${fav_file}"

    local pro_opts=""
    pro_opts+=" --footer=' TAB: Lot │ ENTER: Execută │ SUPER+C / Alt+2: Copiază │ Alt+9: Favorit │ Alt+1: Refresh │ CTRL+/: Preview │ ESC: Înapoi '"
    pro_opts+=" --footer-border=line"
    pro_opts+=" --highlight-line"
    pro_opts+=" --info=inline-right"
    pro_opts+=" --history='${hist_file}'"
    pro_opts+=" --history-size=100"
    pro_opts+=" --bind='ctrl-/:toggle-preview'"
    pro_opts+=" --bind='alt-1:refresh-preview'"
    pro_opts+=" --bind='alt-2:execute-silent(printf %s {} | wl-copy && notify-send -u low \"Ryoku TUI\" \"Copiat în clipboard\")'"
    pro_opts+=" --bind='alt-9:execute-silent(line={}; [ -n \"\$line\" ] && { grep -Fxq -- \"\$line\" \"${fav_file}\" 2>/dev/null || printf \"%s\\n\" \"\$line\" >> \"${fav_file}\"; notify-send -u low \"Ryoku Favorite\" \"Adăugat la favorite\"; })'"
    pro_opts+=" --bind='alt-8:preview(echo \"⭐ FAVORITE (${tool_id}):\"; echo \"──────────────────────────\"; [ -s \"${fav_file}\" ] && cat \"${fav_file}\" || echo \"(Niciun favorit salvat încă — apasă Alt+9)\")'"
    pro_opts+=" --bind='ctrl-p:previous-history'"
    pro_opts+=" --bind='ctrl-n:next-history'"
    pro_opts+=" --bind='ctrl-o:execute-silent(item=\$(printf %s {} | awk \"{print \\\$1}\"); [ -e \"\$item\" ] && xdg-open \"\$item\" >/dev/null 2>&1 || true)'"

    if [[ -n "${FZF_DEFAULT_OPTS:-}" ]]; then
        export FZF_DEFAULT_OPTS="${FZF_DEFAULT_OPTS} ${pro_opts}"
    else
        export FZF_DEFAULT_OPTS="${pro_opts}"
    fi
}

# Helper reutilizabil pentru previzualizare imagine / captură cameră / copertă în --preview
# Folosește chafa și, opțional în terminale compatibile Kitty (fără flicker), kitty +kitten icat
ryoku_tui_preview_img() {
    local img="${1:-}"
    local w="${2:-54}"
    local h="${3:-22}"
    [[ -f "$img" ]] || return 0
    if [[ -n "${KITTY_WINDOW_ID:-}" ]] && [[ "${RYOKU_PREVIEW_ICAT:-0}" == "1" ]] && command -v kitty >/dev/null 2>&1; then
        kitty +kitten icat --clear --transfer-mode=memory --unicode-placeholder --stdin=no --place="${w}x${h}@0x0" "$img" 2>/dev/null && return 0
    fi
    if command -v chafa >/dev/null 2>&1; then
        chafa -f symbols --symbols=braille+block --size="${w}x${h}" "$img" 2>/dev/null || true
    fi
}

# Helper pentru grafic ASCII temperaturi / încărcare (ex: ryoku_tui_sparkline 45 48 52 60)
ryoku_tui_sparkline() {
    local vals=("$@")
    local blocks=("▁" "▂" "▃" "▄" "▅" "▆" "▇" "█")
    local min=999999 max=-999999 v idx range
    for v in "${vals[@]}"; do
        v="${v%%.*}"
        [[ "$v" =~ ^-?[0-9]+$ ]] || continue
        (( v < min )) && min=$v
        (( v > max )) && max=$v
    done
    (( max < min )) && return 0
    range=$(( max - min ))
    (( range == 0 )) && range=1
    local out=""
    for v in "${vals[@]}"; do
        v="${v%%.*}"
        [[ "$v" =~ ^-?[0-9]+$ ]] || continue
        idx=$(( (v - min) * 7 / range ))
        (( idx < 0 )) && idx=0
        (( idx > 7 )) && idx=7
        out+="${blocks[$idx]}"
    done
    printf '%s\n' "$out"
}

# Helper pentru listarea favoritelor în capul unui meniu fzf
ryoku_tui_print_favorites() {
    local fav="${RYOKU_TUI_FAV_FILE:-}"
    [[ -n "$fav" && -s "$fav" ]] || return 0
    awk '{print "⭐ " $0}' "$fav"
}

export -f ryoku_tui_preview_img ryoku_tui_sparkline ryoku_tui_print_favorites 2>/dev/null || true
_ryoku_init_tui_pro
