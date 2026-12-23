#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
: "${HOME:?}"
app="$HOME/.local/opt/sticky-notes"
bin="$HOME/.local/bin/sticky-notes"
desktop="${XDG_DATA_HOME:-$HOME/.local/share}/applications/sticky-notes.desktop"

# Refuse to replace files belonging to another installation.
if [[ -L $app || ( -e $app && ! -f $app/.user-install ) ]]; then
    echo "Installation directory already in use: $app" >&2
    exit 1
fi
check_link() {
    if [[ -e $1 || -L $1 ]] && [[ $(readlink -- "$1" || true) != "$2" ]]; then
        echo "Path already in use: $1" >&2
        exit 1
    fi
}
check_link "$bin" "$app/sticky-notes"
check_link "$desktop" "$app/sticky-notes.desktop"

cmake -S . -B build-user -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build-user --config Release --target sticky-notes --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-3}"

mkdir -p -- "$app" "$(dirname -- "$bin")" "$(dirname -- "$desktop")"
touch "$app/.user-install"
install -m 755 build-user/sticky-notes "$app/sticky-notes.new"
mv -fT -- "$app/sticky-notes.new" "$app/sticky-notes"
install -m 755 uninstall.sh "$app/uninstall.sh"
install -m 644 LICENSE "$app/LICENSE"
# Desktop entries apply string escapes before parsing Exec arguments.
escaped=$(printf '%s' "$app/sticky-notes" | sed 's/[\\"$`]/\\&/g; s/\\/\\\\/g; s/%/%%/g')
{
    cat packaging/sticky-notes.desktop.in
    printf 'Exec="%s"\n' "$escaped"
} > "$app/sticky-notes.desktop"
ln -sfnT -- "$app/sticky-notes" "$bin"
ln -sfnT -- "$app/sticky-notes.desktop" "$desktop"
echo "Installed Sticky Notes: $bin"
echo "Uninstall: $app/uninstall.sh"
