#!/usr/bin/env bash
set -euo pipefail
: "${HOME:?}"
app="$HOME/.local/opt/sticky-notes"
bin="$HOME/.local/bin/sticky-notes"
desktop="${XDG_DATA_HOME:-$HOME/.local/share}/applications/sticky-notes.desktop"

if [[ -L $app || ! -f $app/.user-install ]]; then
    echo "No managed user installation found."
    exit 0
fi
remove_link() {
    if [[ -L $1 && $(readlink -- "$1") == "$2" ]]; then
        unlink -- "$1"
    fi
}
remove_link "$desktop" "$app/sticky-notes.desktop"
remove_link "$bin" "$app/sticky-notes"
rm -f -- "$app/LICENSE" "$app/sticky-notes" "$app/sticky-notes.desktop" "$app/uninstall.sh" "$app/.user-install"
rmdir --ignore-fail-on-non-empty -- "$app"
echo "Sticky Notes uninstalled. Notes and settings preserved."
