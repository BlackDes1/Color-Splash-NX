# Switch Port Architecture

## CPU Core Layout (Horizon OS)
Color Splash NX runs on the Switch's three application cores (`0`, `1`, `2`) plus optional core `3` (when allowed by the forwarder NPDM):
- **Core 0:** Cafe OS helper/loader threads (`gfx::dr::Manager(0)`, `fs::Manager loadDoneManager`).
- **Core 1:** Game main thread (`main`), file/save task managers, and draw-list sorting.
- **Core 2:** Dedicated GX2/deko3d render thread, `AX frame` audio mixing thread (releases its emulated core before host audio mixing so it never stalls core 0), and sound threads.
- **Core 3 (optional):** Asynchronous vertex copy helper thread when available.

## Color Splash-Specific Subsystems
- **Single-screen (Off-TV) presentation:** boots directly into single-screen GamePad presentation so battles, cards, painting, and menus work on one screen (handheld or TV) with the TV/GamePad toggle icon cleanly removed.
- **MEM1 ink targets & paper-cut readback:** supports Color Splash's ink/paint render targets and CPU readback required for cut-out mechanics.
- **Opening movie (`runtime/src/hle/movie_h264.cpp`):** decodes the 1280x720 H.264 High opening movie natively using devkitPro's `switch-ffmpeg 7.1-5` + NVDEC (can be omitted at build time with `--no-movies`).
- **Native saves:** saves are written directly to `sdmc:/switch/colorsplash-nx/save/`.
- **Session logs:** each run writes `sdmc:/switch/colorsplash-nx/logs/colorsplash_YYYY-MM-DD_HH-MM-SS.log` and keeps the 10 most recent logs.
