# Plan

Target: the player's own Color Splash dump (CNFP01, 000500001F600B00, title version 0) as a native Switch `.nro`,
720p at the game's own 30 fps, stock clocks.

## Base (approved by the owner, 2026-12-26)

SwitchWakerHD (Horizon host, deko3d renderer, uam cache) with the CNFP01 changes of Project-Lumen-Etherion merged in,
recompiled by Lumen's `tools/recomp`. Both are forks of ZeldaWWHDRecomp (MPL-2.0) and share the HLE, GX2 and shader
translator interfaces. ttt2-nx stays the source of lessons and of single pieces (NVDEC decoder, natives, hot-check).

Why not cafe-recomp: it takes function boundaries from the RPX symbol table, and this RPX defines no function symbol.
It also rejects relocation types 251 and 253. It would need new function discovery, and every Lumen hook would have to
be rewritten for its output.

## Phases

| Phase | Work | Passes when |
|---|---|---|
| 0 | Inventory | Done, see JOURNAL.md |
| 1 | Build Lumen on the PC from this RPX; add counters (draws, uploads, shader programs, file reads per second) | Title and gameplay reached, counters logged |
| 2 | Merge CNFP01 HLE, recompiler and patches into the Switch tree; null GPU backend | Gameplay on the console at 1020 MHz with CPU per thread and logic rate logged; go / stop decision |
| 3 | deko3d: port Lumen's CNFP01 surface rules (MEM1 ink targets, paper-cut readback, occlusion queries, depth copy) | Checked with console image dumps |
| 4 | Shaders: offline reader for the 48 BFSHA archives, plus BFRES if they hold programs; manifest; DKSH cache | Misses per session counted |
| 5 | AX, input, saves, movie | Each checked on the console |
| 6 | Performance | Only from a profile |
| 7 | Lumen features (below) | Each checked on the console |
| 8 | Quick menu, settings.ini, player-side builder, clean public branch | Builder output byte-identical to the tested build |

## Lumen features

To port: single screen (GamePad picture), Simple + Button Controls from the start, right-stick scissors, Plus opens the
field menu, shop navigation, thing/paint fixes, colour channel and shading fixes, native saves, log.
Touch on the Switch screen stays available in handheld. Not ported: 240 Hz frame interpolation (owner's instruction),
keyboard/mouse lockout, the Windows setup wizard.

## Gameplay changes (the owner's list)

Always on: automatic flick, B skips talk, partner cards on bosses, no boss one-shots. Options in the "Gameplay" tab: keep
used cards (not 1-Up cards), damage numbers. Found in the PAL code only; see JOURNAL.md, session 2.

## Known risks

- CPU: the WWHD port's render thread is near its limit at 7,300 draws (its own docs, console). Color Splash's draw
  count is not measured.
- Memory: Lumen gives MEM2 1088 MiB, SwitchWakerHD 1024 MiB, and Lumen adds a 512 MiB archive cache. The cache must
  shrink or go on the Switch.
- Shaders: no base has a BFSHA program extractor (searched by name).
- Movie: Lumen decodes through Windows Media Foundation. The Switch needs its own H264DEC back end. The file is one
  1280x720 H.264 High movie, so NVDEC may play it without re-encoding [not measured]. devkitPro's FFmpeg is GPL.
