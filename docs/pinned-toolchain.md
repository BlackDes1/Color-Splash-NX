# Pinned Toolchain & Zero-Dependency Builder

Color Splash NX builds natively on **Windows (x64)**, **macOS (Apple Silicon & Intel)**, and **Linux (x64 & arm64)** with **zero user-installed prerequisites** besides the player's own Wii U game dump.

## How It Works
1. **Standalone Python 3.14.7 (`builder/`):**
   - On the first run, `builder/build-windows.bat`, `builder/build-macos.command`, or `builder/build-linux.sh` downloads `python-build-standalone` CPython 3.14.7 (`20260929`), verifies its exact SHA-256 checksum, unpacks it into `build/python/`, and installs `cmake`, `ninja`, `pillow`, and `pycryptodome` in isolated mode (`-I`).
2. **Pinned devkitPro Toolchain (`tools/toolchain/`):**
   - `tools/toolchain/fetch.py` downloads devkitPro's `devkitA64 r29.2` packages (including `libnx 4.12.0`, `switch-zlib 1.3.1`, `switch-lz4 1.9.3`, `switch-ffmpeg 7.1-5`, and `switch-dav1d 1.5.0-1`) plus `zig 0.16.0`, checks every file against its SHA-256 in `tools/toolchain/lock.json`, and unpacks them into `build/toolchain/`.
   - On Windows, `tools/switch/build_switch.py` bypasses devkitPro's MSYS2-only check and uses a space-free `%TEMP%` directory junction (or `/tmp` symlink on macOS/Linux) if the repository path contains spaces.
3. **Recompilation & Build (`tools/switch/build_colorsplash.py`):**
   - Extracts `.wua` / `.wux` / `.wud` (or reads an extracted folder), verifies `code/main.rpx`, recompiles to C (`build/gen/`), compiles `colorsplash-nx.nro` with `WWHD_MOVIES=ON` (or `OFF` with `--no-movies`), optionally prepares an offline DKSH shader cache (`--shaders`), and lays out `build/sd/switch/colorsplash-nx/`.
