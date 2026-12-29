# Building Color Splash NX from Source

You can build **Color Splash NX** directly from a `git clone` of this repository on **Windows (x64)**, **macOS (Apple Silicon & Intel)**, or **Linux (x64 & arm64)** — either with the zero-dependency launcher or step-by-step by hand.

> **Legal notice:** You must supply your own legally dumped copy of *Paper Mario: Color Splash* (PAL, `CNFP01`, title `00050000-1F600B00`).

---

## Option 1: One-Command Build from Source (Zero Prerequisites)

Clone the repository and run your platform's launcher directly — it automatically downloads and SHA-256-verifies standalone Python 3.14.7 and the pinned devkitPro toolchain (`devkitA64 r29.2`, `libnx 4.12.0`, `switch-ffmpeg 7.1-5`, `switch-dav1d 1.5.0-1`):

```bash
git clone https://github.com/BlackDes1/Color-Splash-NX.git
cd Color-Splash-NX
```

- **Windows (x64):**
  ```bat
  builder\build-windows.bat --game-dir "C:\path\to\ColorSplash" --out build\sd
  ```
- **macOS (Apple Silicon & Intel):**
  ```bash
  ./builder/build-macos.command --game-dir "/path/to/ColorSplash" --out build/sd
  ```
- **Linux (x64 & arm64):**
  ```bash
  ./builder/build-linux.sh --game-dir "/path/to/ColorSplash" --out build/sd
  ```

Use `--wua GAME.wua` or `--image GAME.wux` instead of `--game-dir` if you have a Cemu archive or disc image. Pass `--no-movies` to build without GPL FFmpeg.

---

## Option 2: Manual Step-by-Step Build (Developers)

Requirements: Python 3.14+ with `cmake`, `ninja`, `pillow` (and `pycryptodome` for `.wux`/`.wud`).

### 1. Extract your game dump (if not already extracted)
```bash
# From a Cemu .wua archive:
python3 tools/wuaextract.py path/to/game.wua build/sd-game

# Or from a .wux / .wud disc image (with .key and common.key):
python3 tools/wudextract.py path/to/game.wux build/sd-game
```
An extracted folder must contain `code/main.rpx`, `content/`, and `meta/meta.xml`.

### 2. Statically recompile PowerPC code to C
```bash
python3 tools/recomp/recomp.py <game>/code/main.rpx build/gen
```
For a checking build (verifies condition-register and non-leaf register assumptions at runtime):
```bash
WWHD_RECOMP_CR_CHECK=1 WWHD_RECOMP_NONLEAF_CHECK=1 python3 tools/recomp/recomp.py <game>/code/main.rpx build/gen-check
```

### 3. Build `colorsplash-nx.nro`
Using the pinned devkitPro toolchain (no Docker or system devkitPro required):
```bash
python3 tools/switch/build_switch.py --gen build/gen --icon <game> --name "Color Splash NX" --out build/colorsplash-nx.nro
```
Add `--no-movies` to build with `-DWWHD_MOVIES=OFF` (omits GPL FFmpeg).

Or using Docker (`devkitpro/devkita64`) on Windows PowerShell:
```powershell
.\win\nx_build.ps1 -Gen gen -Out colorsplash-nx
```

### 4. Optional: Offline DKSH shader cache
If you have a `shadercache_gl.bin` from a console or emulator session, pre-compile it to `shadercache_dksh.bin` on your PC so the Switch compiles zero shaders at runtime:
```bash
python3 -I tools/switch/dksh_cache/build.py build path/to/shadercache_gl.bin build/shadercache_dksh.bin
```

### 5. Lay out the SD card folder
Copy `build/colorsplash-nx.nro`, your extracted `game/` (`code/`, `content/`, `meta/`), and optional `shadercache_dksh.bin` into:
```text
sdmc:/switch/colorsplash-nx/
```

---

## Verification
Before committing or opening a pull request, verify that no copyrighted game files or keys are tracked:
```bash
python3 tools/check_copyright.py
```
