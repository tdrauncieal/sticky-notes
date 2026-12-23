#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$0")/.."
sandbox=$(mktemp -d)
trap 'rm -rf -- "$sandbox"' EXIT
export HOME="$sandbox/test user" XDG_DATA_HOME="$sandbox/user data"
export XDG_CONFIG_HOME="$sandbox/config"
bin="$HOME/.local/bin/sticky-notes"
desktop="$XDG_DATA_HOME/applications/sticky-notes.desktop"
db="$XDG_DATA_HOME/sticky-notes/notes.db"
mkdir -p "$(dirname "$db")" "$(dirname "$bin")"
echo preserved > "$db"
echo unrelated > "$bin"
if ./install.sh; then exit 1; fi
grep -qx unrelated "$bin"
unlink "$bin"
./install.sh
./install.sh
cmp LICENSE "$HOME/.local/opt/sticky-notes/LICENSE"
desktop-file-validate "$desktop"
grep -Fx "Exec=\"$HOME/.local/opt/sticky-notes/sticky-notes\"" "$desktop"
"$bin" -platform offscreen --help | grep -- --db-dir
"$HOME/.local/opt/sticky-notes/uninstall.sh"
[[ ! -L $bin && ! -L $desktop && ! -e $HOME/.local/opt/sticky-notes ]]
grep -qx preserved "$db"
./uninstall.sh
