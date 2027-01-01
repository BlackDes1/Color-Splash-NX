# Installing Color Splash NX on your Switch

**Color Splash NX** runs *Paper Mario: Color Splash* (Wii U, PAL `CNFP01`, title `00050000-1F600B00`) natively on a Nintendo Switch running Atmosphère.

> **Legal notice:** Nothing of the game is included in this repository or its releases. You build the `.nro` on your own computer from your own legally dumped copy of the game and copy the result to your Switch SD card. What you build contains recompiled game code and is for your own personal use only — do not share it.

---

## What You Need

- A Nintendo Switch running **Atmosphère** (launch via **title override** — hold `R` while opening a game to enter Homebrew Menu with full RAM — or via a HOME-screen forwarder). **Do not launch from Applet Mode (Album)**, as the game requires full application memory.
- Your own legally dumped copy of *Paper Mario: Color Splash* (PAL, `CNFP01`, title `00050000-1F600B00`):
  - an extracted folder containing `code/main.rpx`, `content/`, and `meta/`, **or**
  - a Cemu `.wua` archive, **or**
  - a `.wux` / `.wud` disc image (with its `.key` file and `common.key`).
- A Windows (x64), macOS (Apple Silicon or Intel), or Linux (x64 or arm64) computer with internet access on the first run (~190 MB for the standalone Python 3.14.7 runtime and pinned devkitPro toolchain with FFmpeg 7.1-5). **No software installation is required** (no Python, Git, Docker, MSYS2, Xcode, or devkitPro).

---

## 1. Download the Builder

Download the builder package for your operating system from the [Releases page](https://github.com/BlackDes1/Color-Splash-NX/releases/latest):

- **Windows (x64):** [`ColorSplashNX-Builder-Windows.zip`](https://github.com/BlackDes1/Color-Splash-NX/releases/latest/download/ColorSplashNX-Builder-Windows.zip)
- **macOS (Apple Silicon & Intel):** [`ColorSplashNX-Builder-macOS.zip`](https://github.com/BlackDes1/Color-Splash-NX/releases/latest/download/ColorSplashNX-Builder-macOS.zip)
- **Linux (x64 & arm64):** [`ColorSplashNX-Builder-Linux.tar.gz`](https://github.com/BlackDes1/Color-Splash-NX/releases/latest/download/ColorSplashNX-Builder-Linux.tar.gz)

Extract the archive to any folder on your computer.

---

## 2. Build for Your Switch

### Windows (x64)
1. Double-click **`Build-Windows.bat`** to open the guided **Color Splash NX Builder** GUI (English / German / Spanish).
2. Choose your dump format (extracted folder, `.wua`, or `.wux`/`.wud`), browse to your dump, pick options (FFmpeg opening movie, optional shader cache, compile threads), and click **Build for Switch**.
3. Wait for the build to finish (~10–20 minutes on the first run), then click **Copy to SD Card...** or **Open Output Folder**.

Optional CLI mode (no GUI):
```bat
Build-Windows.bat --game-dir "C:\path\to\ColorSplash" --out build\sd
Build-Windows.bat --wua "C:\path\to\ColorSplash.wua" --out build\sd
Build-Windows.bat --image "C:\path\to\ColorSplash.wux" --out build\sd
```

### macOS (Apple Silicon & Intel)
1. Double-click **`Build-macOS.command`** to open the guided **Color Splash NX Builder** GUI.
   - On first launch, macOS may block unsigned scripts: open **System Settings → Privacy & Security → Open Anyway**, or run `./Build-macOS.command` in Terminal.
2. Select your game dump, click **Build for Switch**, and copy the output to your Switch SD card.

Optional CLI mode:
```bash
./Build-macOS.command --game-dir "/path/to/ColorSplash" --out build/sd
./Build-macOS.command --wua "/path/to/ColorSplash.wua" --out build/sd
```

### Linux (x64 & arm64)
1. Extract `ColorSplashNX-Builder-Linux.tar.gz` and run `./build-linux.sh` to open the GUI (automatically falls back to CLI on headless terminals):
```bash
./build-linux.sh
# Or headless CLI mode:
./build-linux.sh --game-dir "/path/to/ColorSplash" --out build/sd
```

### Optional Builder Flags
- `--no-movies` — build without GPL FFmpeg movie decoding (the opening movie is skipped).
- `--shaders FILE` — compile an offline `shadercache_dksh.bin` from a `shadercache_gl.bin` (or copy an existing `shadercache_dksh.bin`).
- `--jobs N` — limit parallel compile jobs (default: half of CPU cores).
- `--skip-game-copy` — update only `colorsplash-nx.nro` and `settings.ini` without re-copying the `game/` folder.

---

## 3. Copy to Your Switch SD Card

Copy the contents of `build/sd/` to the **root** of your Switch microSD card so the layout looks like:

```text
sdmc:/
└── switch/
    └── colorsplash-nx/
        ├── colorsplash-nx.nro
        ├── settings.ini
        └── game/
            ├── code/
            │   └── main.rpx
            ├── content/
            └── meta/
```

---

## 4. Launch on the Switch

1. Hold **`R`** while launching any installed game on the HOME menu to open the **Homebrew Menu in full-RAM application mode** (do not use Applet Mode / Album).
2. Select **Color Splash NX**.
3. Optional: to launch directly from a HOME-screen icon, see [`tools/switch/forwarder/INSTALL.md`](tools/switch/forwarder/INSTALL.md).

---

## Controls & In-Game Settings

- **Single-screen & controller-first:** boots directly into single-screen mode with Simple + Button Controls enabled.
- **Game menu:** short tap **`-`** in levels and on the world map.
- **Back to the world map:** press **`+`** in a level you have cleared.
- **Menus & shops:** Left Stick or D-pad moves the pointer, **`A`** touches/drags, **`ZL` / `ZR`** flip cards.
- **Cut-out scissors:** **Right Stick** moves the scissors.
- **On-screen pointer:** click the **Right Stick** to show or hide the pointer anywhere.
- **Handheld touchscreen:** always active alongside buttons.
- **Settings Overlay:** hold **Minus (`-`)** for **0.5 seconds** (`B` or `Minus` closes it; `L` / `R` switch tabs).

---

## First-Run Shaders & Logs

- On the first visit to a new area, the Switch compiles unseen shaders in the background and saves them to `sdmc:/switch/colorsplash-nx/shadercache_dksh_local.bin` so they only compile once per console.
- Session logs are written to `sdmc:/switch/colorsplash-nx/logs/colorsplash_YYYY-MM-DD_HH-MM-SS.log` (the newest 10 sessions are kept). Attach the latest log when reporting a bug.
