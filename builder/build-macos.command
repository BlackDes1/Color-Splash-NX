#!/usr/bin/env bash
# Color Splash NX - Zero-dependency player-side Switch builder for macOS (Apple Silicon & Intel) with FFmpeg.
# Only requires your own Wii U game files (extracted folder, .wua, or .wux/.wud) and internet on first run.
set -euo pipefail
cd "$(dirname "$0")/.."

PY_REL="20260929"
PY_VER="3.14.7"
ARCH="$(uname -m)"
case "$ARCH" in
    arm64|aarch64)
        PY_TRIPLE="aarch64-apple-darwin"
        PY_SHA="0211ccf04c5e0a0feb0b9bf1148030e1f6a31b8eae624f13919a7752a4e3dc79"
        ;;
    x86_64)
        PY_TRIPLE="x86_64-apple-darwin"
        PY_SHA="18b12f5836c6a5cee8223f1759d26bd3174c1271bb3b7882dc09e2d961f3c863"
        ;;
    *)
        echo "Unsupported macOS architecture: $ARCH" >&2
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
        echo "Downloading standalone Python ${PY_VER} for macOS (${ARCH}) ..."
        curl -fL --retry 3 -o "${PY_TGZ}.part" "$PY_URL"
        GOT="$(shasum -a 256 "${PY_TGZ}.part" | awk '{print $1}')"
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
    exec "$PY_EXE" -I tools/switch/builder_gui.py
elif [[ "$1" == "--gui" ]]; then
    shift
    exec "$PY_EXE" -I tools/switch/builder_gui.py "$@"
else
    exec "$PY_EXE" -I tools/switch/build_colorsplash.py "$@"
fi
