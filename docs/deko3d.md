# deko3d Renderer & Shader Cache

## Renderer Features
- **Hardware render-target & depth compression:** enabled by default for Tegra X1 memory bandwidth.
- **Lazy GPU barriers & zcull preservation:** places `Fragments` and `Full` barriers only on real read/write hazards and preserves zcull across draws on the same depth target.
- **Hidden-draw skipping (`runtime/src/gfx/deko/hidden_draws.cpp`):** uses hardware occlusion queries to skip color passes for draws that write zero visible depth samples (saves ~2.4–5 ms GPU time in dense scenes like `Fld_V1_Theater`). Verified with `WWHD_DK_HIDDEN_DRAWS=2` (`0 samples lost`) across maps, menus, battles, and boss fights.
- **Image options (Settings Overlay → Picture):**
  - Per-mode Handheld / Docked internal resolution (`1x` 720p, `1.25x` 900p, `1.5x` 1080p) and Dynamic resolution.
  - Anisotropic filtering (`1x`–`16x`), FXAA edge smoothing, AMD FSR 1 upscaling/sharpening, and colour grading.

## Shader Cache
- First-time shaders are compiled asynchronously by `uam` and saved to `sdmc:/switch/colorsplash-nx/shadercache_dksh_local.bin`.
- If `shadercache_dksh.bin` is placed next to `colorsplash-nx.nro`, it is loaded whole at startup (~185 ms for 1,553 shaders, ~6 MiB of the 64 MiB shader code pool), eliminating runtime shader compilation stutters.
- Developers and players with a `shadercache_gl.bin` can pre-compile `shadercache_dksh.bin` offline using the builder's `--shaders` option or `tools/switch/dksh_cache/build.py`.
