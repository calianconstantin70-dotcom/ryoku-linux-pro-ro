# >>> ryoku-user-pro:fish >>>
# Acest fișier (~/.config/fish/user.fish) NU este suprascris niciodată de `ryoku update` sau `sudo pacman -Syu`.

# 1. Monitor automat Zen by Ryoku (0 ms lag: afișează din cache și verifică în fundal o dată la 6 ore)
if status is-interactive; and test -x "$HOME/.local/bin/ryoku-zen-watch"
    "$HOME/.local/bin/ryoku-zen-watch" --banner
end

# 2. Protecție suplimentară la `sudo pacman -Syu` din Fish: reaplică automat traducerile RO și bind-urile după tranzacție
function sudo --wraps=sudo --description "sudo cu protecție automată RO și bind-uri după pacman -Syu"
    command sudo $argv
    set -l rc $status
    if test $rc -eq 0; and test (count $argv) -ge 2; and test "$argv[1]" = "pacman"
        for a in $argv[2..-1]
            if string match -rq '^-[^-]*S[^-]*u' -- "$a"
                test -x "$HOME/.local/bin/ryoku-aplica-romana"; and "$HOME/.local/bin/ryoku-aplica-romana" --wait --quiet --no-restart >/dev/null 2>&1
                test -x "$HOME/.local/bin/ryoku-protect-custom-binds"; and "$HOME/.local/bin/ryoku-protect-custom-binds" --silent >/dev/null 2>&1
                break
            end
        end
    end
    return $rc
end
# <<< ryoku-user-pro:fish <<<
