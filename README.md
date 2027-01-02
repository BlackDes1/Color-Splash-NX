<h1 align=center>Color Splash NX</h1>

<p align=center><b>Color Splash NX 1.2.0</b> · <a href="https://github.com/BlackDes1/Color-Splash-NX/releases/tag/v1.2.0">release</a> · <a href="INSTALL.md">install guide</a> · <a href="docs/building.md">build from source</a></p>

<p align=center>Native Nintendo Switch (Atmosphère) port of Paper Mario: Color Splash (Wii U, PAL CNFP01) — static PowerPC-to-AArch64 recompilation and native deko3d rendering at locked 30 fps handheld.</p>

Color Splash NX translates the game's PowerPC executable (`code/main.rpx`) to C ahead of time, reimplements the Cafe OS libraries natively on Horizon OS (`libnx`), and renders GX2 graphics directly through **deko3d** — with no CPU or GPU command emulation.

> [!NOTE]
> This repository contains **no copyrighted game files, assets, keys, save states, shader caches, or decompiled game code**. You must provide your own legally dumped copy of *Paper Mario: Color Splash* (PAL, `CNFP01`, title `00050000-1F600B00`). Everything made from it is built on your own computer and is for your own use only.

---

## Playing it on the Switch

1. Build `colorsplash-nx.nro` and your SD folder from your own Wii U dump (either with the **Release Builder** or **directly from this repository** below).
2. Copy `build/sd/` to the root of your Switch microSD card (`/switch/colorsplash-nx/`).
3. Launch **Color Splash NX** in full-RAM mode:
   - **Recommended (Home Screen icon via Sphaira):** open **Sphaira**, select **Color Splash NX**, press **`X`** → **Install Forwarder** → **Create Forwarder**, and launch from the Home Screen (or see [tools/switch/forwarder/INSTALL.md](tools/switch/forwarder/INSTALL.md)).
   - **Homebrew Menu (Title Override):** hold **`R`** while launching any installed game on the Home Screen, then open **Color Splash NX** (do not launch from Applet Mode / Album).

## What's in it

<div align="center">

| Area | What it has |
| --- | --- |
| **Core port & performance** | Static PowerPC-to-AArch64 recompilation, native deko3d GPU renderer, locked **30.0 fps handheld at stock clocks** (`1020 / 384 / 1331 MHz`), pixel-identical Wii U rendering by default (MEM1 ink targets, paper-cut readback, depth copy, occlusion/hidden-draw skipping), native audio, rumble, saves, and FFmpeg 7.1-5 + NVDEC opening-movie playback (`--no-movies` optional) |
| **Play without touchscreen (TV / Controller)** | Single-screen mode from boot (TV/GamePad toggle icon removed), Simple + Button Controls enabled from the start (virtual pointer auto-activates if you switch to a touch-only battle mode), automatic card flick, card paint + Left Stick Down fix, right-stick scissors for cut-outs, `Plus` returns to the World Map in cleared levels, short `Minus` opens/closes the game menu, Left Stick/D-pad + `A` + `ZL`/`ZR` navigate menus & shops, selling cards and giving them to the museum with buttons, right-stick click toggles the pointer anywhere; handheld touchscreen remains active at all times |
| **In-Game Settings Menu** | Hold **Minus (`-`)** for 0.5 seconds in-game (`B` or `Minus` closes, `L`/`R` switch tabs): gameplay options (choosing the enemy to attack, faster battle card menu, piles of equal cards, card upgrades, instant text, shuffled cards and more), per-mode Handheld/Docked resolution (`1x` 720p / `1.25x` 900p / `1.5x` 1080p) and dynamic resolution, anisotropic filtering (`1x`–`16x`), FXAA, AMD FSR 1, colour grading, FPS counter, 30 s video clip recording, audio volume, rumble toggle, and multi-language UI |
| **Zero-dependency GUI builder** | Guided dark-theme wizard GUI (English / German / Spanish) for **Windows (x64)**, **macOS (Apple Silicon & Intel)**, and **Linux (x64 & arm64)**: live 5-step progress, dump validation, automatic precompilation of **all 2,014 game shader programs** (`4,028` Switch GPU shaders into `shadercache_dksh.bin` from your own dump — loaded at boot for stutter-free play, zero copyrighted shader bytes shipped), one-click SD card copy, optional CLI mode, and automatic SHA-256-verified standalone Python 3.14.7 + pinned devkitPro (`devkitA64 r29.2` + `switch-ffmpeg 7.1-5` + `switch-dav1d 1.5.0-1`) — no Python, Git, Docker, MSYS2, Xcode, or devkitPro needed |

</div>

---

## Building the Port

You can build the port either by downloading a ready-to-run **Release Builder** or directly from a **`git clone`** of this repository (full step-by-step instructions in **[INSTALL.md](INSTALL.md)** and **[docs/building.md](docs/building.md)**).

### Option A: Zero-Dependency Release Builder (No Git or Tools Needed)
Download from **[Releases](https://github.com/BlackDes1/Color-Splash-NX/releases/latest)**:
- **Windows (x64):** [`ColorSplashNX-Builder-Windows.zip`](https://github.com/BlackDes1/Color-Splash-NX/releases/latest/download/ColorSplashNX-Builder-Windows.zip) — extract and double-click `Build-Windows.bat`
- **macOS (Apple Silicon & Intel):** [`ColorSplashNX-Builder-macOS.zip`](https://github.com/BlackDes1/Color-Splash-NX/releases/latest/download/ColorSplashNX-Builder-macOS.zip) — extract and double-click `Build-macOS.command`
- **Linux (x64 & arm64):** [`ColorSplashNX-Builder-Linux.tar.gz`](https://github.com/BlackDes1/Color-Splash-NX/releases/latest/download/ColorSplashNX-Builder-Linux.tar.gz) — extract and run `./build-linux.sh`

### Option B: Build Directly from This Repository
```bash
git clone https://github.com/BlackDes1/Color-Splash-NX.git
cd Color-Splash-NX
```
Then run your platform launcher (zero prerequisites):
- **Windows:** `builder\build-windows.bat --game-dir "C:\path\to\ColorSplash" --out build\sd`
- **macOS:** `./builder/build-macos.command --game-dir "/path/to/ColorSplash" --out build/sd`
- **Linux:** `./builder/build-linux.sh --game-dir "/path/to/ColorSplash" --out build/sd`

Or run the individual recompile & build steps manually (Python 3.14+ with `cmake`, `ninja`, `pillow`):
```bash
python3 tools/recomp/recomp.py <game>/code/main.rpx build/gen
python3 tools/switch/build_switch.py --gen build/gen --icon <game> --name "Color Splash NX" --out build/colorsplash-nx.nro
```
See **[docs/building.md](docs/building.md)** for `.wua`/`.wux` extraction, offline shader cache options (`--no-shaders` / `--shaders`), Docker builds, and `--no-movies`.

---

## Repository Layout

<div align="center">

| Folder | Contents |
| --- | --- |
| `builder/` | Zero-dependency player-side launchers for Windows, macOS, and Linux ([builder/README.md](builder/README.md)) |
| `runtime/` | Cafe OS HLE, Color Splash gameplay/controls hooks, native deko3d renderer, settings overlay, and third-party libraries |
| `tools/` | Static PowerPC recompiler (`tools/recomp/`), Switch build & SD layout scripts (`tools/switch/`), pinned devkitPro toolchain (`tools/toolchain/`), and copyright checker (`tools/check_copyright.py`) |
| `cmake/` | Switch CMake build rules, deko3d shader compilation, and pinned zstd configuration |
| `docs/` | Architecture, building, controls, renderer, performance, and troubleshooting documentation ([docs/README.md](docs/README.md)) |

</div>

## Documentation

| Page | What it is |
| --- | --- |
| [INSTALL.md](INSTALL.md) | Step-by-step installation guide for Windows, macOS, Linux, SD card layout, controls, and troubleshooting |
| [docs/building.md](docs/building.md) | Building directly from GitHub source (one-command or manual step-by-step) |
| [docs/README.md](docs/README.md) | Full documentation index |
| [docs/how-it-works.md](docs/how-it-works.md) | Static PowerPC-to-AArch64 recompilation, Cafe OS HLE, and GX2-to-deko3d pipeline |
| [docs/switch-port.md](docs/switch-port.md) | Switch core layout, Color Splash systems, movie playback, saves, and logs |
| [docs/deko3d.md](docs/deko3d.md) | Native deko3d renderer, offline DKSH shader cache, and hidden-draw skipping |
| [docs/controls.md](docs/controls.md) | TV / no-touchscreen controller layout, scissors, pointer mode, and handheld touch |
| [docs/settings-menu.md](docs/settings-menu.md) | In-Game Settings Overlay (hold `Minus` 0.5 s) |
| [docs/pinned-toolchain.md](docs/pinned-toolchain.md) | Zero-dependency Windows/macOS/Linux builder and pinned devkitPro + FFmpeg toolchain |
| [docs/performance.md](docs/performance.md) | Real Switch handheld stock-clock performance measurements |
| [docs/debug-server.md](docs/debug-server.md) | Developer network debug server (off by default) |
| [docs/reporting-bugs.md](docs/reporting-bugs.md) | Collecting session logs and filing bug reports |
| [tools/switch/forwarder/INSTALL.md](tools/switch/forwarder/INSTALL.md) | Optional HOME-screen forwarder `.nsp` instructions |
| [CHANGELOG.md](CHANGELOG.md) | Release history |
| [CONTRIBUTING.md](CONTRIBUTING.md) | Contribution, copyright, and testing guidelines |
| [THIRD_PARTY.md](THIRD_PARTY.md) | Third-party components, pinned versions, and licenses |

---

## Credits

- **[ZeldaWWHDRecomp](https://github.com/ZeldaWWHDRecomp/ZeldaWWHDRecomp)** (Lukas S and contributors) — static recompiler, Cafe OS HLE, and overlay foundation.
- **SwitchWakerHD** (centollOS) — Horizon OS host, deko3d renderer, uam patches, and pinned devkitPro toolchain architecture.
- **[Paint Splash](https://github.com/SomeComputerGuy/paintsplash)** (SomeComputerGuy) — faster battle card menu, piles of cards, card upgrades, instant text, shuffled cards, title skip and the red bonus room.
- **Project-Lumen-Etherion** — *Paper Mario: Color Splash* (PAL `CNFP01`) HLE and recompiler foundation.
- **[Cemu](https://github.com/cemu-project/Cemu)** — Latte shader decompiler and GPU address library.
- **[devkitPro](https://devkitpro.org)**, **[switchbrew](https://github.com/switchbrew/libnx)**, **[deko3d](https://github.com/devkitPro/deko3d)**, and **[uam](https://github.com/devkitPro/uam)** (fincs) — Switch toolchain, libnx, deko3d, and Maxwell shader compiler.
- **[Dear ImGui](https://github.com/ocornut/imgui)**, **[{fmt}](https://github.com/fmtlib/fmt)**, **[xxHash](https://github.com/Cyan4973/xxHash)**, **[zstd](https://github.com/facebook/zstd)**, **[FFmpeg](https://ffmpeg.org)**, **[dav1d](https://code.videolan.org/videolan/dav1d)**, and **[python-build-standalone](https://github.com/astral-sh/python-build-standalone)** — see [THIRD_PARTY.md](THIRD_PARTY.md).

## Legal

No affiliation with Nintendo or Intelligent Systems. This repository contains no game files, keys, assets, or code generated from a game. Users must provide their own legally obtained copy, and everything generated from it is built locally on their own computer. Running homebrew requires custom firmware, which is outside Nintendo's terms of service — use at your own risk.

Source code is licensed under **MPL-2.0** (see [LICENSE](LICENSE)). By default, Switch builds link devkitPro's GPL `switch-ffmpeg` for opening-movie playback; passing `--no-movies` omits FFmpeg (see [THIRD_PARTY.md](THIRD_PARTY.md)).
