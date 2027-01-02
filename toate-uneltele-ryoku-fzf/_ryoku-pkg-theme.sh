#!/usr/bin/env bash
export SHELL="/bin/bash"
# Încarcă paleta activă Ryoku din ~/.cache/ryoku/colors.json pentru fzf.

ryoku_pkg_fzf_colors() {
    local colors_file="${HOME}/.cache/ryoku/colors.json"
    local bg="#111318"
    local bg_plus="#1d2024"
    local fg="#e1e2e9"
    local fg_plus="#e1e2e9"
    local hl="#a5c8ff"
    local hl_plus="#a5c8ff"
    local info="#8d9199"
    local prompt="#a5c8ff"
    local pointer="#a5c8ff"
    local marker="#dabde2"
    local spinner="#bcc7dc"
    local header="#bcc7dc"
    local border="#43474e"
    local label="#a5c8ff"

    if [[ -f "${colors_file}" ]] && command -v jq >/dev/null 2>&1; then
        bg=$(jq -r '.surface // .background // "#111318"' "${colors_file}")
        bg_plus=$(jq -r '.surfaceContainer // "#1d2024"' "${colors_file}")
        fg=$(jq -r '.onSurface // .foreground // "#e1e2e9"' "${colors_file}")
        fg_plus=$(jq -r '.onPrimaryContainer // .onSurface // "#e1e2e9"' "${colors_file}")
        hl=$(jq -r '.primary // "#a5c8ff"' "${colors_file}")
        hl_plus=$(jq -r '.primary // "#a5c8ff"' "${colors_file}")
        info=$(jq -r '.outline // "#8d9199"' "${colors_file}")
        prompt=$(jq -r '.primary // "#a5c8ff"' "${colors_file}")
        pointer=$(jq -r '.primary // "#a5c8ff"' "${colors_file}")
        marker=$(jq -r '.tertiary // "#dabde2"' "${colors_file}")
        spinner=$(jq -r '.secondary // "#bcc7dc"' "${colors_file}")
        header=$(jq -r '.secondary // "#bcc7dc"' "${colors_file}")
        border=$(jq -r '.outlineVariant // "#43474e"' "${colors_file}")
        label=$(jq -r '.primary // "#a5c8ff"' "${colors_file}")
    fi

    printf 'bg:%s,bg+:%s,fg:%s,fg+:%s,hl:%s,hl+:%s,info:%s,prompt:%s,pointer:%s,marker:%s,spinner:%s,header:%s,border:%s,label:%s,gutter:%s' \
        "${bg}" "${bg_plus}" "${fg}" "${fg_plus}" "${hl}" "${hl_plus}" \
        "${info}" "${prompt}" "${pointer}" "${marker}" "${spinner}" \
        "${header}" "${border}" "${label}" "${bg}"
}

ryoku_pkg_pause() {
    stty sane icrnl icanon echo </dev/tty 2>/dev/null || true
    echo ""
    if [[ -r /dev/tty ]]; then
        read -r -t 0.05 -n 100 _ </dev/tty 2>/dev/null || true
        printf 'Apasă ENTER pentru a închide...' >/dev/tty
        local _k=""
        while IFS= read -r -n 1 _k </dev/tty; do
            [[ -z "${_k}" || "${_k}" == $'\n' || "${_k}" == $'\r' ]] && break
        done
    else
        read -r -p "Apasă ENTER pentru a închide..." _ || true
    fi
}

# Asigură pornirea într-o singură fereastră (dacă nu există TTY, deschide prin ryoku-open)
ryoku_ensure_single_tty() {
    local title="$1"
    local script_path="$2"
    shift 2
    case "${1:-}" in
        --preview|--deps|--help|-h) return 0 ;;
    esac
    if [[ ! -t 0 ]] && [[ -x "${HOME}/.local/bin/ryoku-open" ]]; then
        exec "${HOME}/.local/bin/ryoku-open" "${title}" "${script_path}" "$@"
    fi
}

# Activează automat bara de scurtături (--footer), istoricul și bind-urile Pro în fzf
if [[ -f "${HOME}/.local/bin/_ryoku-tui-pro.sh" ]]; then
    # shellcheck source=/dev/null
    source "${HOME}/.local/bin/_ryoku-tui-pro.sh"
fi
