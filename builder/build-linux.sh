#!/usr/bin/env bash
# Color Splash NX - Zero-dependency player-side Switch builder for Linux (x64 & arm64) with FFmpeg.
# Only requires your own Wii U game files (extracted folder, .wua, or .wux/.wud) and internet on first run.
set -euo pipefail
cd "$(dirname "$0")/.."

PY_REL="20260929"
PY_VER="3.14.7"
ARCH="$(uname -m)"
case "$ARCH" in
    x86_64|amd64)
        PY_TRIPLE="x86_64-unknown-linux-gnu"
        PY_SHA="0056208b5fdfcec939bc5b3908f5e7c89d11c6e2f1fdf02c9cc6aa98d10c5d05"
        ;;
    aarch64|arm64)
        PY_TRIPLE="aarch64-unknown-linux-gnu"
        PY_SHA="08a224bc0bcadfee3eab55db618343e6ba221f3595000e0894aae163648abc9d"
        ;;
    *)
        echo "Unsupported Linux architecture: $ARCH" >&2
        exit 1
        ;;
esac

mkdir -p build
PY_ARCHIVE="cpython-${PY_VER}+${PY_REL}-${PY_TRIPLE}-install_only.tar.gz"
PY_URL="https://github.com/astral-sh/python-build-standalone/releases/download/${PY_REL}/cpython-${PY_VER}%2B${PY_REL}-${PY_TRIPLE}-install_only.tar.gz"
PY_TGZ="build/${PY_ARCHIVE}"
PY_DIR="build/python"
PY_EXE="${PY_DIR}/bin/python3"

if [[ ! -x "$PY_EXE" ]]; then
    if [[ ! -f "$PY_TGZ" ]]; then
        echo "Downloading standalone Python ${PY_VER} for Linux (${ARCH}) ..."
        if command -v curl >/dev/null 2>&1; then
            curl -fL --retry 3 -o "${PY_TGZ}.part" "$PY_URL"
        elif command -v wget >/dev/null 2>&1; then
            wget -q -O "${PY_TGZ}.part" "$PY_URL"
        else
            echo "Error: curl or wget is required to download standalone Python." >&2
            exit 1
        fi
        GOT="$(sha256sum "${PY_TGZ}.part" | awk '{print $1}')"
        if [[ "$GOT" != "$PY_SHA" ]]; then
            rm -f "${PY_TGZ}.part"
            echo "Error: Python archive SHA-256 mismatch ($GOT != $PY_SHA)" >&2
            exit 1
        fi
        mv "${PY_TGZ}.part" "$PY_TGZ"
    fi
    echo "Unpacking standalone Python ${PY_VER} ..."
    rm -rf "$PY_DIR"
    tar -xzf "$PY_TGZ" -C build
fi

if [[ ! -f "${PY_DIR}/.deps_ready" ]]; then
    echo "Installing build tools (cmake, ninja, pillow, pycryptodome) ..."
    "$PY_EXE" -I -m pip --isolated install --disable-pip-version-check --no-warn-script-location --only-binary :all: cmake ninja pillow pycryptodome
    touch "${PY_DIR}/.deps_ready"
fi

if [[ $# -eq 0 ]]; then
    if [[ -n "${DISPLAY:-}" || -n "${WAYLAND_DISPLAY:-}" ]]; then
        exec "$PY_EXE" -I tools/switch/builder_gui.py
    else
        read -r -p "Path to your extracted Color Splash game folder (contains code, content, meta): " GAMEDIR
        exec "$PY_EXE" -I tools/switch/build_colorsplash.py --game-dir "$GAMEDIR"
    fi
elif [[ "$1" == "--gui" ]]; then
    shift
    exec "$PY_EXE" -I tools/switch/builder_gui.py "$@"
else
    exec "$PY_EXE" -I tools/switch/build_colorsplash.py "$@"
fi
