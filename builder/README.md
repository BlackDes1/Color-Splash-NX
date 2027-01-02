# Color Splash NX — Player-Side Builder (Windows, macOS, Linux)

Build `colorsplash-nx.nro` and a ready-to-copy Switch SD card folder (`build/sd/`) from your own legally dumped copy of *Paper Mario: Color Splash* (PAL, `CNFP01`, title `00050000-1F600B00`).

**No software installation is required** — no Python, no Git, no Docker, no MSYS2, no Xcode, and no devkitPro. On the first run, the launcher automatically downloads and SHA-256-verifies a standalone Python 3.14.7 runtime (`build/python/`) and the pinned devkitPro toolchain (`devkitA64 r29.2` with `switch-ffmpeg 7.1-5` and `switch-dav1d 1.5.0-1` for opening-movie playback) into `build/toolchain/`.

## Requirements
- Your own Wii U dump: extracted folder (`code/main.rpx`, `content/`, `meta/`), `.wua` archive, or `.wux`/`.wud` disc image.
- Internet access once on the first run (~190 MB total for standalone Python + pinned devkitPro toolchain).

## Quick Start (GUI)
Double-click your platform's launcher to open the guided **Color Splash NX Builder** window (English, German, and Spanish):
- **Windows (x64):** double-click `Build-Windows.bat` (or `builder\build-windows.bat`)
- **macOS (Apple Silicon & Intel):** double-click `Build-macOS.command` (or `./builder/build-macos.command`)
- **Linux (x64 & arm64):** run `./build-linux.sh` (or `./builder/build-linux.sh`)

## Command-Line Mode (Optional)
Pass CLI flags to run headlessly without the GUI:
```bat
builder\build-windows.bat --game-dir "C:\path\to\ColorSplash" --out build\sd
```
```bash
./builder/build-macos.command --game-dir "/path/to/ColorSplash" --out build/sd
./builder/build-linux.sh --game-dir "/path/to/ColorSplash" --out build/sd
```

## Common Options
- `--wua GAME.wua` / `--image GAME.wux` — extract from a Cemu archive or disc image instead of `--game-dir`.
- `--no-shaders` — skip automatic offline Switch GPU shader cache compilation (by default, the builder extracts and precompiles all 2,014 game shader programs — 4,028 Switch GPU shaders — from your dump into `shadercache_dksh.bin` using the code-free sealed template, loaded at startup so there is no shader stutter while playing).
- `--shaders FILE` — override with a custom `shadercache_gl.bin` or prebuilt `shadercache_dksh.bin`.
- `--no-movies` — build without GPL FFmpeg movie decoding (the opening movie is skipped).
- `--jobs N` — parallel compile jobs (default: half of CPU cores).
- `--skip-game-copy` — update only `colorsplash-nx.nro` and settings without re-copying `game/`.
