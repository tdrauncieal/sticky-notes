# Sticky Notes

A desktop sticky notes application for Linux built with C++20, Qt 6 and SQLite.
Notes are stored locally. The default interface language is English.

- Choose a color for each note and restore its position, size and roll-up state.
- Organize notes with one level of subnotes and control their visibility as a group.
- Search notes, mark favorites, format text with Markdown and check off tasks.
- Link to other notes, websites, local files and folders.

## Demo

[![Sticky Notes showing a project checklist, linked subnotes and the search panel](docs/demo/cover.png)][demo-video]

[Watch the 57-second demo][demo-video] (MP4, 1.1 MB) to see
how to group notes, format text, check off tasks and follow links.

[Download the MP4 from GitHub](https://raw.githubusercontent.com/tdrauncieal/sticky-notes/master/docs/demo/sticky-notes.mp4)

[demo-video]: https://cdn.jsdelivr.net/gh/tdrauncieal/sticky-notes@master/docs/demo/sticky-notes.mp4

## Install for the current user

Requirements include Bash, GNU core utilities, CMake 3.20 or later, a C++20
compiler, Qt 6 Widgets and Qt SQL with the SQLite driver. On Ubuntu, install
the system dependencies with:

```sh
sudo apt install build-essential cmake qt6-base-dev libqt6sql6-sqlite
```

Run the installer from the project root as your regular user:

```sh
./install.sh
```

The installer builds a Release binary in `build-user/`, installs it under
`~/.local/opt/sticky-notes/` and creates a symlink in `~/.local/bin/`.
Open **Sticky Notes** from the applications menu or run
`~/.local/bin/sticky-notes`. The launcher goes in
`$XDG_DATA_HOME/applications/` or `~/.local/share/applications/`.

To update, choose **Quit** from the system tray menu and run
`./install.sh` again from the updated source tree.

## Usage

- Scroll over a note title to roll up or expand the note. Double-click the
  title to edit it.
- Press **Ctrl+K** to insert or edit a link. Click to open it in reading
  mode or **Ctrl+click** while editing.
- Use the tray menu to show the panel, create a note or show and hide all
  notes. Tray availability depends on your desktop environment.

## Data and removal

The default database is `~/.local/share/sticky-notes/notes.db` or
`$XDG_DATA_HOME/sticky-notes/notes.db`. To use a different directory:

```sh
~/.local/bin/sticky-notes --db-dir "$HOME/My notes"
```

Quit the application before copying the data directory for a backup.
Local file links store the path only. Back up linked files separately.

To uninstall, quit the application and run `./uninstall.sh` from the project
root. If you no longer have the source tree, run:

```sh
~/.local/opt/sticky-notes/uninstall.sh
```

The uninstaller removes the application and its shortcuts. It preserves
your notes, preferences and system dependencies.

## Development and testing

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel 3
ctest --test-dir build --output-on-failure
```

Tests use Qt Test with the offscreen platform. To test installation in a
temporary directory, install `desktop-file-utils` and run `tests/install.sh`.
GitHub Actions runs both checks on Linux.

## Translations

Use Qt 6 Linguist tools to extract the English source strings. For example,
to add a German catalog, run the following commands with the Qt tools on
your PATH. Edit the TS file in Qt Linguist before running `lrelease`.

```sh
mkdir -p translations build/translations
lupdate src -source-language en -target-language de -ts translations/sticky-notes_de.ts
linguist translations/sticky-notes_de.ts
lrelease translations/sticky-notes_de.ts -qm build/translations/sticky-notes_de.qm
```

At startup, Qt looks for a matching `sticky-notes_<locale>.qm` in the
`translations/` directory next to the executable. For a user installation,
place compiled catalogs in `~/.local/opt/sticky-notes/translations/`.
English is used when no matching catalog is available.

## License

Sticky Notes is distributed under the [MIT license](LICENSE).
