# How Color Splash NX Works

Color Splash NX is a **static recompilation** native port of *Paper Mario: Color Splash* (Wii U, PAL `CNFP01`, `00050000-1F600B00`) for the Nintendo Switch. There is no PowerPC interpreter/JIT and no GPU command emulator.

## 1. Static PowerPC-to-C Recompilation
- `tools/recomp/recomp.py` reads `code/main.rpx` from the player's own Wii U dump and translates its PowerPC functions into C (`build/gen/code_*.c`).
- Optimization passes include condition-register (CR) liveness, leaf and non-leaf local register promotion, dead-tail elimination, helper inlining, LR elision, whole-program single-precision tracking, static GQRs, and jump-site caches.
- devkitA64 (`aarch64-none-elf-gcc`) then compiles the generated C straight to native ARM64 machine code tuned for the Switch's Cortex-A57 (`-mtune=cortex-a57`).

## 2. Cafe OS High-Level Emulation (HLE)
- Wii U system libraries (`coreinit`, `gx2`, `sndcore2` / AX, `vpad`, `kpad`, `nn_save`, `nn_ac`, `nn_olv`, `proc_ui`, `sysapp`, `h264`) are reimplemented natively on Horizon OS (`libnx`).
- Guest memory is mapped in a flat address space with big-endian loads/stores handled via ARM64 `rev` instructions.
- `MEMAllocFromExpHeapEx` uses a page-maxima binary tree index and a flat open-addressing block table (`runtime/src/hle/exp_heap.h`) to keep allocations O(log N) without per-block host heap churn.

## 3. Native deko3d Graphics Pipeline
- GX2 display lists and register writes are staged into a lock-free ring and executed on a dedicated render thread that translates them directly into **deko3d** commands for the Switch's Tegra X1 Maxwell GPU.
- Wii U Latte GPU shaders are translated to GLSL (using Cemu's decompiler) and compiled to native Maxwell DKSH binaries using `uam`.
- Compiled shaders are cached in `shadercache_dksh_local.bin` (or preloaded from `shadercache_dksh.bin`) so each shader is compiled only once.
