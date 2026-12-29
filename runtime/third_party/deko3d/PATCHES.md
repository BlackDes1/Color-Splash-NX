# deko3d in SwitchWakerHD

deko3d 0.5.0, https://github.com/devkitPro/deko3d at `5cc144d` (tag v0.5.0, the version of devkitPro's
`libdeko3d.a` this project linked before; LICENSE: zlib). Built by `CMakeLists.txt` (no Makefile) as the
static libraries `deko3d_release` and `deko3d_debug` (upstream's `libdeko3d` / `libdeko3dd`, same
`-DNDEBUG` / `-DDEBUG` and `-O2 -fno-rtti -fno-exceptions -std=gnu++17`). Only `include/`, `source/`,
`LICENSE` and `README.md` are kept.

`generated/` holds what upstream's Makefile writes with devkitPro's dekotools
(https://github.com/devkitPro/dekotools, `c15523c`), which the devkitA64 image does not ship:

    for d in source/maxwell/*.def; do n=$(basename $d .def)
        if [[ $n == *_3d ]]; then dekodef -h generated/$n.h -m generated/$n.mme $d
        else dekodef -h generated/$n.h $d; fi; done
    dekomme -o generated/mme_macros.h generated/engine_3d.mme $(ls source/maxwell/*.mme | sort)

Rerun it after editing a `.def` or `.mme` file (dekotools builds with meson, bison and flex, e.g. in a
`debian:bookworm` container).

Every change to upstream files is marked `SwitchWakerHD patch N`.

1. **Separate alpha destination factor** (`source/maxwell/gpu_3d_state.cpp`, `dkCmdBufBindBlendStates`):
   upstream writes `dstColorBlendFactor` into `FuncAlphaDst`, so a blend state with its own alpha
   factors blended alpha with the color's destination factor. The Picto Box writes each subject's
   number into the picture's alpha with color (SRC_ALPHA, ONE_MINUS_SRC_ALPHA) and alpha (ONE, ZERO)
   (CB_BLEND0_CONTROL 20010504): the alpha stayed 255 and Lenzo never found the subject (issue #7).
   Issue #12 (place names) was the same bug, worked around in the renderer before. Still unfixed
   upstream at `350f2b0` (2026-02).

2. **Control memory chunks lost on clear** (`source/dk_cmdbuf.cpp`, `CmdBuf::clear`): the command buffer's
   control memory comes in 1 KiB chunks kept in a used list (newest first). `clear()` linked only the newest
   chunk to the free list, overwriting its link to the older ones, so every frame that needed more than one
   chunk leaked the rest: ~22,000 chunks (21.6 MiB) in a 14-minute warp tour, found with the malloc census
   (WWHD_HEAP_CENSUS, docs/memory-round2-plan.md); several hundred MiB over a long session. Still unfixed
   upstream at `350f2b0` (2026-02).

3. **The GPU's last error** (`include/deko3d.h`, `source/gpu_error.cpp`): `dkGetLastGpuError`. Upstream prints the kind of a GPU
   fault only in the debug library. Added for Color Splash NX.

4. **Command memory overrun** (`source/maxwell/gpu_3d_vbo.cpp`, `dkCmdBufBindVtxBuffers`; `source/cmdbuf_writer.h`): the function
   writes 6 words for each vertex buffer and reserved 5. At the very end of a command memory chunk the last word went past
   it, and the next chunk's first command overwrote it: the GPU took a method header for the end address of a vertex buffer
   and stopped with a method error (`[B197:7CA] = 0x200205F2`, seen on the console). `reserve` now also keeps 32 words spare,
   against other counts that are short. Added for Color Splash NX.

5. **Conditional draws** (`include/deko3d.h`, `source/dk_variable.cpp`, `source/maxwell/engine_3d.def`, `generated/engine_3d.h`):
   `dkCmdBufSetRenderCondition`. The draws that follow are made only if two counter reports differ (the 3D engine's render
   enable, "if not equal"); `DK_GPU_ADDR_INVALID` ends it. For the hidden draws (`gfx/deko/hidden_draws.cpp`). Added for Color Splash NX.
