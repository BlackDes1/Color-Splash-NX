# Reporting Bugs

When opening an issue on GitHub, please include:
1. **Release version** (e.g. `v1.0.0`).
2. **Console mode & clocks** (Handheld / Docked, stock clocks or overclocked, or Ryujinx).
3. **Where it happened** (level name, battle, menu, or builder OS/step) and steps to reproduce.
4. **Session log:** copy the newest file from:
   ```text
   sdmc:/switch/colorsplash-nx/logs/colorsplash_YYYY-MM-DD_HH-MM-SS.log
   ```
   (The port keeps the 10 most recent session logs automatically.)
5. **For performance issues:** open Settings Overlay (`Minus` held 0.5 s) → **Dev** → enable **Render profiler (slower)**, play for a few seconds in the slow spot, click **Save performance report**, and attach the generated `sdmc:/switch/colorsplash-nx/logs/perf_*.txt`.

> Please do **not** attach copyrighted game files, saves, or `.nro` binaries to GitHub issues.
