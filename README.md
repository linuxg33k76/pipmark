# PipMark

A Fallout Pip-Boy styled Markdown text editor with a live split view and a right-click icon menu covering Markdown formatting and edit actions.

![PipMark screenshot](screenshot.png)

## Features

- **Pip-Boy 3000 CRT Aesthetic**: Monospace phosphor typography, stepped `EDIT | SPLIT | PREVIEW` tabs, recessed CRT bezel with corner ticks, and optional horizontal scanlines. Defaults to the live **OMARCHY** desktop theme (light or dark), with selectable Pip-Boy palettes (`PIP GREEN`, `NV AMBER`, `VAULT BLUE`, `CRT WHITE`).
- **Right-Click Icon Menu (`[ MD TOOLKIT ]`)**: Right-click anywhere in either the Markdown source editor or the editable Preview pane (or press `Ctrl+Shift+M` / click `MD +`) to open a compact vector icon palette for all 18 Markdown options (`H1`, `H2`, `H3`, Bold, Italic, Strikethrough, Highlight, Inline Code, Blockquote, Bullet List, Numbered List, Task Checklist, Code Block, Horizontal Rule, Link, Image, Table, Footnote) plus 6 edit icons (Undo, Redo, Cut, Copy, Paste, Select All), complete with a live hover readout showing name, syntax, and shortcut.
- **Editable Split View & Blank-Line Preservation**: Draggable divider between the syntax-highlighted Markdown source editor (with wrap-aware line numbers) and the editable live RichText preview, with bidirectional sync, proportional scroll sync, preserved consecutive blank lines, and inline rendering for local `.png`, `.jpg`, and `.jpeg` images.
- **Image Paste & Drag-and-Drop**: Paste clipboard images via `Ctrl+V`, `Super+V` (`Meta+V`), or `Shift+Insert`, or drag and drop image files onto **either** the Edit or Preview pane. Inside a git repository, images are stored in `<repoRoot>/assets/YYYY/MM/` (or existing `<repoRoot>/Assets/YYYY/MM/`) using repo-relative paths, naming dated entry photos sequentially after the entry (e.g., `2027-01-01-0815-1.jpg`, `2027-01-01-0815-2.png`); outside a git repo, they are saved into `Assets/` beside the document. If no base assets folder exists yet, PipMark prompts you to choose where to create it before saving the image.
- **Autosave & Settings**: Automatic debounced saving for open files with a customizable delay in seconds (defaults to 5s), plus adjustable scroll speed (`0.5x–5.0x`, default `1.5x`), configurable in System Settings (`Ctrl+,`) or from the `AUTO:5S` footer toggle.
- **Spell Check, Grammar Check & User Dictionary**: Markdown-aware proofreading (skips code blocks, inline code, URLs, and link targets) using async Hunspell spell checking plus instant grammar rules (repeated words, `a`/`an` mismatch, sentence capitalization, lowercase `i`, spacing/punctuation, and common confusion pairs). Right-click flagged words for quick-fix suggestions, **Ignore**, or **+ Dictionary**; inspect everything in the Proofread Panel (`Ctrl+Shift+G`) and manage saved custom words in the User Dictionary (`Ctrl+Shift+D`).
- **Safe File Handling & Default Save Folder**: Native `xdg-desktop-portal` Open/Save dialogs defaulting to `~/PipMark3000` (user-definable via path input or folder browser in System Settings `Ctrl+,`), atomic saves via `QSaveFile`, raw-text preservation, and unsaved-changes confirmation.
- **Folder Workspace Left Nav & Git Sync**: Open any folder (`Ctrl+Shift+O`) into a collapsible, resizable left navigation tree (`Ctrl+Shift+E`) that hides dotfiles, flags nested git repositories, and provides async **Git Pull** (`--ff-only`) and **Git Push** (with a commit-message dialog when uncommitted changes exist).
- **Auto-Updater**: Checks your linked PipMark git checkout for updates in the background on startup (configurable in System Settings `Ctrl+,`), refuses to overwrite uncommitted local changes, and installs updates asynchronously (`git pull --ff-only`, build, and install) with a one-click guarded restart.
- **Find Bar**: Case-sensitive/insensitive search with live match count and next/previous wrapping.
- **Localized**: Follows the Omarchy language live (English and Danish included, RTL mirroring supported).

## Shortcuts

| Shortcut | Action |
| --- | --- |
| Right-Click | Open Markdown icon menu at pointer |
| `Ctrl+Shift+M` | Open Markdown icon menu at cursor |
| `Ctrl+1` / `Ctrl+2` / `Ctrl+3` | Edit / Split / Preview view |
| `Ctrl+N` / `Ctrl+O` / `Ctrl+S` | New / Open / Save file |
| `Ctrl+Shift+O` | Open folder in left nav |
| `Ctrl+Shift+E` | Toggle (collapse/expand) left nav drawer |
| `Ctrl+Shift+S` | Save file as… |
| `Ctrl+F` (`F3` / `Shift+F3`) | Find in document (next / previous) |
| `Ctrl+R` | Find and replace |
| `Ctrl+B` / `Ctrl+I` | Bold / Italic selection |
| `Ctrl+Shift+X` | Strikethrough selection |
| `` Ctrl+` `` | Inline code selection |
| `Ctrl+K` | Insert Markdown link |
| `Ctrl+V` / `Super+V` | Paste text or image into `Assets/` (both panes) |
| `Ctrl+Z` / `Ctrl+Shift+Z` | Undo / Redo |
| `Ctrl+Shift+P` | Cycle phosphor palette |
| `Ctrl+Shift+L` | Toggle CRT scanlines |
| `Ctrl+,` | Open system settings (autosave delay, proofreading, display) |
| `Ctrl+Shift+G` | Toggle spell & grammar proofread panel |
| `Ctrl+Shift+D` | Open user dictionary manager |
| `Ctrl++` / `Ctrl+-` / `Ctrl+0` | Zoom text size / reset |
| `F1` / `Ctrl+?` | Show or hide help overlay |
| `Ctrl+Q` | Quit |

Double-click the split divider to reset it to 50/50.

## Install (Easy Setup + Desktop Icon)

```sh
./install.sh
```

This checks required build tools, compiles a Release build, runs the offscreen test suite, installs `pipmark`, its `.desktop` launcher entry, and SVG icon to `~/.local`, refreshes desktop/icon caches, and links the git checkout for the in-app auto-updater.

Common options:

```sh
./install.sh --prefix /usr/local   # install to a custom prefix
./install.sh --skip-tests          # faster install without running tests
./install.sh --no-desktop          # install binary only
./install.sh --uninstall           # remove installed files
```

## Build & Test

```sh
bin/build
bin/test -V
cmake --install build --prefix ~/.local
```

Run with an optional file path:

```sh
pipmark notes.md
```
