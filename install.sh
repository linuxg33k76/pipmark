#!/usr/bin/env bash
# Build and install PipMark, including its desktop launcher entry and icon.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PREFIX="$HOME/.local"
SKIP_TESTS=0
NO_DESKTOP=0
UNINSTALL=0

usage() {
    cat <<EOF
Usage: ./install.sh [OPTIONS]

Build and install PipMark with its desktop icon and launcher entry.

Options:
  --prefix DIR     Installation prefix (default: \$HOME/.local)
  --skip-tests     Skip running the offscreen Qt test suite before installing
  --no-desktop     Install binary only (skip .desktop entry and icon caches)
  --uninstall      Remove installed PipMark binary, desktop entry, icon, and license
  -h, --help       Show this help message
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --prefix)
            [[ $# -ge 2 ]] || { echo "Error: --prefix requires a directory." >&2; exit 1; }
            PREFIX="$2"
            shift 2
            ;;
        --skip-tests)
            SKIP_TESTS=1
            shift
            ;;
        --no-desktop)
            NO_DESKTOP=1
            shift
            ;;
        --uninstall)
            UNINSTALL=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Error: Unknown option: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

# Expand a leading ~ if passed literally.
PREFIX="${PREFIX/#\~/$HOME}"
BIN_PATH="$PREFIX/bin/pipmark"
DESKTOP_PATH="$PREFIX/share/applications/pipmark.desktop"
ICON_PATH="$PREFIX/share/icons/hicolor/scalable/apps/pipmark.svg"
LICENSE_PATH="$PREFIX/share/licenses/pipmark/LICENSE"
CONFIG_DIR="${XDG_CONFIG_HOME:-$HOME/.config}/omarchy/pipmark"
SOURCE_DIR_FILE="$CONFIG_DIR/source_dir"

refresh_desktop_caches() {
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$PREFIX/share/applications" >/dev/null 2>&1 || true
    fi
    if command -v gtk-update-icon-cache >/dev/null 2>&1 && [[ -d "$PREFIX/share/icons/hicolor" ]]; then
        gtk-update-icon-cache -f -t "$PREFIX/share/icons/hicolor" >/dev/null 2>&1 || true
    fi
}

if [[ $UNINSTALL -eq 1 ]]; then
    echo "Removing PipMark from $PREFIX..."
    rm -f "$BIN_PATH" "$DESKTOP_PATH" "$ICON_PATH" "$LICENSE_PATH"
    rmdir "$PREFIX/share/licenses/pipmark" 2>/dev/null || true
    if [[ -f "$SOURCE_DIR_FILE" ]]; then
        rm -f "$SOURCE_DIR_FILE"
    fi
    refresh_desktop_caches
    echo "PipMark uninstalled."
    exit 0
fi

# Check required build tools.
missing=()
for cmd in cmake c++; do
    command -v "$cmd" >/dev/null 2>&1 || missing+=("$cmd")
done
if ! command -v make >/dev/null 2>&1 && ! command -v ninja >/dev/null 2>&1; then
    missing+=("make or ninja")
fi

if [[ ${#missing[@]} -gt 0 ]]; then
    echo "Error: Missing required build tool(s): ${missing[*]}" >&2
    echo "" >&2
    echo "Install build dependencies first:" >&2
    echo "  Arch / Omarchy: sudo pacman -S base-devel cmake qt6-base qt6-declarative qt6-tools hunspell hunspell-en_us" >&2
    echo "  Fedora:         sudo dnf install gcc-c++ cmake qt6-qtbase-devel qt6-qtdeclarative-devel hunspell hunspell-en" >&2
    echo "  Ubuntu/Debian:  sudo apt install build-essential cmake qt6-base-dev qt6-declarative-dev hunspell hunspell-en-us" >&2
    exit 1
fi

echo "==> Configuring PipMark (Release)..."
if ! cmake -S "$ROOT" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Release; then
    echo "" >&2
    echo "Error: CMake configuration failed. Make sure Qt 6 development packages are installed." >&2
    echo "  Arch / Omarchy: sudo pacman -S qt6-base qt6-declarative qt6-tools" >&2
    echo "  Fedora:         sudo dnf install qt6-qtbase-devel qt6-qtdeclarative-devel" >&2
    echo "  Ubuntu/Debian:  sudo apt install qt6-base-dev qt6-declarative-dev" >&2
    exit 1
fi

JOBS=4
if command -v nproc >/dev/null 2>&1; then
    JOBS="$(nproc)"
fi

echo "==> Building PipMark with $JOBS parallel jobs..."
cmake --build "$ROOT/build" -j"$JOBS"

if [[ $SKIP_TESTS -eq 0 ]]; then
    echo "==> Running offscreen test suite..."
    QT_QPA_PLATFORM=offscreen ctest --test-dir "$ROOT/build" --output-on-failure --no-tests=error
fi

echo "==> Installing PipMark to $PREFIX..."
if [[ $NO_DESKTOP -eq 1 ]]; then
    install -Dm755 "$ROOT/build/pipmark" "$BIN_PATH"
else
    cmake --install "$ROOT/build" --prefix "$PREFIX"

    # Point Exec= at the installed binary path when the prefix bin directory is
    # not on PATH so the desktop icon always launches cleanly.
    if [[ ":$PATH:" != *":$PREFIX/bin:"* && -f "$DESKTOP_PATH" ]]; then
        sed -i "s|^Exec=pipmark |Exec=$BIN_PATH |" "$DESKTOP_PATH"
    fi
    refresh_desktop_caches
fi

# Remember this git checkout so PipMark's in-app auto-updater can locate it
# even when launched from the desktop app menu.
if [[ -d "$ROOT/.git" && -f "$ROOT/CMakeLists.txt" ]]; then
    mkdir -p "$CONFIG_DIR"
    printf '%s\n' "$ROOT" > "$SOURCE_DIR_FILE"
fi

echo ""
echo "PipMark installed successfully!"
echo "  Binary:  $BIN_PATH"
if [[ $NO_DESKTOP -eq 0 ]]; then
    echo "  Desktop: $DESKTOP_PATH"
    echo "  Icon:    $ICON_PATH"
fi
if [[ -f "$SOURCE_DIR_FILE" ]]; then
    echo "  Updater: linked to $ROOT"
fi
if [[ ":$PATH:" != *":$PREFIX/bin:"* ]]; then
    echo ""
    echo "Note: $PREFIX/bin is not currently on your PATH."
    echo "      Add it to your shell profile, or launch PipMark from your app menu."
fi
