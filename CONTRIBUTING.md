# Contributing to Color Splash NX

Thank you for your interest in contributing!

## Copyright & Legal Rules (Strict)
- **Never commit, upload, or share any copyrighted Nintendo game files, assets, keys, save states, shader caches, or decompiled game code.**
- Game dumps stay in `game/`, `local/`, and `build/` (all ignored by `.gitignore`).
- Before opening a pull request, run the automated copyright cleanliness check:
  ```bash
  python3 tools/check_copyright.py
  ```
  CI runs this check automatically on every push and pull request.

## Picture & Performance Standards
- **Pixel-identical to Wii U by default.** Any visual change must be an opt-in setting.
- **Measure performance on real Switch hardware** at handheld stock clocks (`CPU 1020 MHz / GPU 384 MHz / mem 1331 MHz`). Do not compare frame rates or load times between emulator runs.
- Label all reported measurements with `[console]`, `[Ryujinx]`, or `[not measured]`.
- Prefer removing work over moving it to another thread or core.

## Pull Requests
- Keep each pull request focused on a single change.
- Describe what was tested (and what was not tested) clearly in the PR description.
- All original contributions are licensed under **MPL-2.0** (see [LICENSE](LICENSE)).
