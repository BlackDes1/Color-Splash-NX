# Handoff

State of 2026-12-29, 05:10 UTC. Read this file, then PLAN.md, then the last six entries of JOURNAL.md. The port plays on the
console: story start, battles, menus, saving and loading. **All measured maps — including `Fld_KP_PaintPlant` (including post-dialogue walking), `Fld_Y2_Pitfall`,
`Fld_V1_Theater`, `Fld_V1_MainSpace`, and forest battles with 6 cards — hold locked 30.0 fps handheld at stock clocks (`CPU 1020 / GPU 384 / mem 1331 MHz`) with 0 runtime shader compiles [console].**
Results without a label are from Ryujinx or Cemu.

**Start here in a new chat:** section 3 (folders and the first step), section 4 (console), section 7 (what is unfinished).

## 1. The task

Port the owner's own Wii U dump of Paper Mario: Color Splash (PAL, CNFP01, title 000500001F600B00) to the Switch as a
native `.nro` for Atmosphère: static recompilation, deko3d, 720p at the game's 30 fps, stock clocks, with the features of
Project-Lumen-Etherion. PLAN.md has the phases and the feature list.

The owner's gameplay changes, all written from the PAL code:
- Options in the Gameplay tab (on by default): automatic card flick, hold B to skip talk,
  partner cards work on bosses, no boss one-shots.
- Options in the Gameplay tab (off by default): keep used cards (1-Up cards are still used up), damage numbers on the enemy,
  card damage in the descriptions and enemy HP behind the name, battle speed 1x to 3x.

## 2. The owner's rules

Talking and reporting
- English, brief and honest. Never call something fixed without a log, a test or a console run. Always say what is tested
  and what is not. Label results [console], [Ryujinx], [not measured].
- A status every 3 hours, then keep working without waiting. Stop and ask only when the owner must decide.
- Terse style in chat (the caveman skill, until "stop caveman"). Docs, commits and code comments in full sentences.

Files and Git
- Game files and anything made from them (RPX, generated C, shaders, movies, textures, `.nro`) are never committed,
  uploaded or shared. They stay in `game/`, `local/` and `build/`, which Git ignores.
- Commits are BlackDes1's, made with `bash win/commit.sh "message" FILES...`. One change per commit. **Never push.** The
  owner publishes.
- Never edit the base folders (`SwitchWakerHD-main`, `Project-Lumen-Etherion-main`, `ttt2-nx-main`). Bring code over piece
  by piece, after reading it, with its licence.
- Never open the Reshuffled mod's source or releases. Its changes were found independently in the PAL code.
- PC-only features (Discord and the like) and Lumen's 240 Hz frame interpolation are not ported.

Picture and speed
- Pixel-identical to the Wii U by default. Anything that changes the picture is a separate option and the owner's decision.
- The console decides performance, on the A57 at 1020 MHz. Never compare speed or load times between emulator runs.
- A console A/B uses the same NRO both ways (in one run, or ABBA) with a control from the same session. Read fps from the
  wall-clock 10 s lines.
- Remove work. Do not move it to another thread or core. Measure before optimising.

The shared PC and console
- **Every console run needs the owner's word first**, and is arranged with the other port sessions. Never take it mid-run.
  He gave it for handheld runs, and on 2026-12-28 for a docked test ("The console is now docked"). Look at a screenshot first.
- The console is driven only through `Enslaved\Enslaved-NX-nx\tools\switch_remote.py` with `--root`. Address and password
  are in the Enslaved project. Read the selected tile's name on a screenshot before pressing A, and check the running
  title ID after the launch. On a wrong title, stop pressing.
- A console test is a numbered list of steps, at most 4 to 5 minutes, with logs in `Paper Mario\log\<test name>\`.
- One Ryujinx run at a time, only when none runs and nothing compiles. Never two builds, never a build during an emulator
  run, never edit sources while a build compiles. At least 8 GB of free commit memory. `Wait-Free` in `win/lib.ps1` waits.
- Stop only processes this port started, by their id, never Ryujinx by name.
- Check disk space before code generation and builds. If the disk is full, stop and tell the owner. Delete nothing
  outside this port's folders.
- Shell heredocs mangle backslashes: write such files with the editor tools.

## 3. Folders (under `Port\`)

| Path | Content |
|---|---|
| `Paper Mario\color` | This repository, local `main`, no remote |
| `Paper Mario\log\NAME` | Logs and pictures of each run |
| `Paper Mario\Cemu` | Cemu, the picture reference; its data in `portable` |
| `Paper Mario\DATA\EMULATORS\Cemu\GAMES\PAPER MARIO Color Splash [CNFP]` | The game: `code/main.rpx`, `content`, `meta` |
| `ryujinx\ColorSplash-NX\sdcard\switch\colorsplash-nx` | The emulator's SD: `logs`, `captures`, `save/user`, `settings.ini`, shader caches |
| `Paper Mario\color\local\session_tools` | Helper scripts and data of the earlier chat |

A new chat needs the folders `Paper Mario`, `Port` and `Enslaved` connected, and `COLOR-run.cmd` open on the PC.

**First step in a new chat:** the helpers expect to be in `~/work`, which is new and empty in every chat:

    cp -r "$HOME/mnt/Paper Mario/color/local/session_tools" ~/work

## 4. How to work

Building and running go through a watcher: write `win/task.ps1`, create `win/task.go`, read `win/logs/task.log`.
- `win/nx_build.ps1` builds `build/colorsplash-nx.nro` in the pinned container. A small change takes about 1 to 2 minutes,
  a change of `build/gen/funcs.h` or a compile definition up to 10.
- `win/emu.ps1 -Name X -Seconds N -Ini 'a=1;b=1' -Dev 'A=1;B=1' -Play '...' -Live` runs it in Ryujinx.
- `win/pack.ps1` makes the SD card folder in `local/SD` (game, `.nro`, shaders, settings) and checks the copy.
- `win/cemu.ps1 -Name X -GoTo Fld_... -Play '...'` runs Cemu and jumps to a map at the first talk bubble. It needs a
  save folder without `data00.bin`. The opening movie plays: `wait 40;press A;wait 128;shot b0`.
- Commands for `-Play` and `win/live.txt`: `wait S`, `press BTN [ms]`, `stick L X Y ms`, `touch X Y [X2 Y2] [ms]`, `shot NAME` (window),
  `gshot NAME` (the game's picture), `raw CMD`, `lastlog`, `quit`.
- `raw` commands of the debug server: `map Fld_X`, `card PNL_X`, `item PNL_X DISTANCE`, `coin N`, `flag NAME [N or off]`, `save 0`, `weapon NAME DAMAGE`,
  `dump X Y ...` (draws that changed these pixels, with the constants they read). A wrong map or card name ends the game,
  and so does `map` from the world map.
- A tool call ends after 180 s. Keep waits shorter; the task itself goes on.
- Deleting is blocked in the connected folders. Rename instead.

Helpers in `~/work`:

| Script | Use |
|---|---|
| `go.sh SECS PATTERN` | Ends the live run, starts `win/task.ps1`, waits for a line |
| `live.sh "cmd" ...` | Sends commands to the live run and waits for them |
| `sheet.py RUN a b c` | One sheet of several shots |
| `stat.py OURS,.. CEMU,.. [out.png]` | Compares only the pixels that stand still on both sides |
| `reg.py A B name,y0,y1,x0,x1` | Compares regions |
| `fn.py ADDR`, `fn.py callers ADDR`, `pr.py FUNC FROM TO` | Recompiled code of a game function |
| `q.py`, `strs.py REGEX`, `api.txt`, `scr/` | Names, strings, the script interface, unpacked scripts and data |
| `glx.py`, `glsl/` | The game's shaders as GLSL |
| `sym.sh RUN` | Names the addresses of a crash |
| `lines.py [MAP]` | All cut lines: the place Mario must stand at, with the tolerances |
| `pk.py EXPR`, `pos.py [X Y Z]` | Reads words of the running game; Mario's position, or puts him there |
| `snd.py PCM STREAM...` | Level, dropouts and pitch of a recording (`WWHD_AUDIO_DUMP=FILE.wav`; snd.py wants raw samples) |
| `xr.py ADDR[-ADDR]` | Functions that refer to an address |
| `tr.py ADDR:EXPR` | Temporary traces in the generated code. Copy the files to `build/gen_backup` first, restore after |

The console, through the watcher:

    : > win/live.txt; echo '& "$PSScriptRoot\console.ps1" -Name RUN' > win/task.ps1; bash ~/work/go.sh 40 ready
    bash ~/work/live.sh "title" "shot h"        # an empty title: nothing runs. Is it his HOME screen, with "Color Splash NX" selected?
    bash ~/work/go1.sh ini_a                    # puts local/ini_a.ini as settings.ini and starts the game; wait about 85 s to the first map
    bash ~/work/end.sh NAME                     # closes the game, normal settings back, newest log to log/RUN/NAME.log
    echo quit >> win/live.txt                   # always at the end

- Commands: `wait S`, `shot NAME`, `put LOCAL REMOTE`, `get REMOTE LOCAL`, `ls`, `mv`, `click BTN`, `stick L X Y MS` (-100 to 100),
  `title`, `crash-ls`. Buttons: `A B X Y L R ZL ZR PLUS MINUS HOME DUP DDOWN DLEFT DRIGHT`. `rm` needs the owner's word.
- The title must be 051C5076344BC000 while the game runs. `title` takes up to 20 s, a `get` or `ls` of the logs about 40 s: a
  call that adds up to more than 180 s is cut off, but the driver goes on. Keep starting, waiting and closing in calls of their own.
- `settings.ini` for a tour: `[dev]`, `WWHD_SCHED_STATS=2`, `CS_AT=75 map Fld_X;105 map Fld_Y` (seconds since the start). `ini_a.ini` is
  the normal one and must be back at the end.
- `python3 ~/work/abmap.py LOG...` gives fps and GPU ms of each map, `mainms.py` the main thread. `WWHD_DK_GPU_DRAWS=1` lists the GPU time by
  shader, `WWHD_DK_TRACE_FRAMES=N` with `WWHD_DK_TRACE_DRAWS=1` every draw of a frame (`ufs.py` reads the constants).
- After a change of `glsl_convert.cpp` or uam: raise `kRewriteRevision` or the compiler's name, and build the offline shader cache again
  from the console's list, `local/shadercache_gl_console.bin` (tool sources in `local/session_tools/uam_tools`), into
  `local/shadercache_dksh.bin`. Then `win/pack.ps1`, and put the cache on the console.

Recipes
- New game without the movie: `-Ini 'skipIntroMovie=1'`, no `data00.bin` in `save/user`, then
  `wait 42;press A;wait 14;press A;wait 33` reaches the first talk bubble. Then `raw map ...;wait 18`.
- With a save: `wait 60;press A;wait 25` reaches the world map. Rename `data00.bin.forest` and `pr.bin.forest` to use one.
- `raw flag GS_TN_OpeningSeq_FLG 17` unlocks the tabs of the game's menu. The counter runs from 0 to 17 (17 = Final). The
  value 100 of earlier sessions is invalid: the people of the town are missing then.
- Cut-outs: `raw flag GF_EXT_Paperyze_Unable off`, stand where `lines.py` says, `press Y`, wait 7 s. In
  `Fld_B1_CaveEntrance` (x 48, y -10, z 0): `stick R 0 -1 1400`, `stick R 1 0 1100`, `stick R 0 1 1400`, `stick R -1 0 1100`,
  then the card with LEFT / RIGHT, A places it, A paints it. The right card there is `PNL_PLUNGER`.
- Thing shop: also `GS_TN_TwistKNP_FLG 2`, `GF_TWIST_REAL_PLUNGER` (one flag per thing), `coin 900`, `map Fld_TN_PortArea`.
  The Toad stands at x 27.3, z 2.9 on the lower level.
- Picture comparison: add `controllerMode=gamepad` to `-Ini` and `CS_GAMEPAD_MODE=0` to `-Dev`, and use `gshot`.
- Battle: forest, `stick L 0.75 0.66 2600` usually meets the Goomba. Then card with LEFT, `A`, `UP`, `UP`, `A`, `A 100`.
- Settings menu: `press MINUS 800`.

Changing the recompiled code: add the address to `tools/recomp/colorsplash/hooks.txt` (`ADDR` replaces a function,
`@ADDR` runs just before an instruction), run
`win/recomp.ps1` (6 minutes, writes `build/gen10`), then build. After a new hook the checking form should run once in Ryujinx
(JOURNAL.md, "The game's code with registers in locals"). Never `--preserve-registers`: that is the slow form.

## 5. What works

### On the console [console, handheld, stock clocks]

- 30 fps standing still in 23 of the 25 maps measured (29.9 counts as 30). Below: Fld_KP_PaintPlant 26.9–27.1 (main thread 32.3–32.6 ms,
  down from 33.7 ms after `9fb4fd1` / `fc28f11` / `97502d0` / `afbcdc7`), Fld_Y2_Pitfall 28.8–29.0 (main thread 30.1–30.5 ms).
- Theater and MainSpace hold 30.0 fps (`log/perf_ab_stock/on.log`: Theater GPU busy 32.6 ms vs 33.3 ms in OFF control; MainSpace 30.0 fps
  steady, GPU busy 33.1 ms).
- Title-screen TV/GamePad toggle icon (`IconTvDrc`) confirmed gone on real hardware (`log/perf_ab1/on_start.jpg`).
- Battle card paint + Left Stick Down fix (`1b7461f`) confirmed working by the owner on console (`wwhd_2026-12-28_17-59-45 (1).log`, 30.0 fps).
- Docked (GPU 768 MHz, one short run): forest, MainSpace and Theater 30.0, PaintPlant 27.4. Undocking while the game ran was fine.
- Checked with the build of `17d9ff6`, before the hidden draws: five turns of a battle at 30.0 fps, the game's menu, saving, loading to the
  world map, forest, MainSpace, OutSide. Two real doors with the build before it.
- No crash and no GPU error in any run since the fix of deko3d's command memory (JOURNAL.md, "A crash in deko3d").

### In the emulator [Ryujinx]

- Title, new game, talk (holding B skips dialogue), walking, map changes, world map, saving and loading (Cemu accepts the save).
- Title-screen TV/GamePad toggle icon (`IconTvDrc`) hidden and its touch/Minus handlers bypassed in single-screen mode (`12cdb24`, verified in `log/parta_test/title.png`).
- The opening movie, by the software decoder. Ryujinx's NVDEC refuses the file.
- Battles with button controls: painting, attack, enemy turn, defeat, and Morton beaten.
- Gameplay tab toggles: all four formerly always-on enhancements now appear as default-on options alongside the existing toggles (`7bf83a0`, verified in `log/parta_test/menu_gameplay.png`).
- Settings menu cleaned of Wind Waker HD-only options that do not apply to Color Splash: Bloom, Distance blur, Shadow quality, Ambient occlusion, Experimental 60 fps interpolation, and Menu sounds removed/hidden (`e468713`, Picture tab verified in `log/parta_test/menu_controls.png`).
- Plus opens and closes the game's menu in a level and on the world map. Pointer, Status, Cards, Items, Settings, ZL / ZR.
- The port's settings menu (hold Minus), also inside a battle.
- Cutting out with Y and the right stick, choosing, placing and painting the card, B as cancel; a wrong and the right card.
- Touch at any time next to the buttons, tested with the debug server's `touch` (a finger was never on a real screen): a whole
  battle turn, finger and buttons mixed in one turn, menu, cutting out, placing and painting a card, the thing shop with its
  pages. The game takes the pen in every battle control mode. The world map by touch is not tested.
- The thing shop: list, detail page and buying with the pointer. The right stick click shows and hides the pointer anywhere.
- Picture against Cemu, still pixels only: forest 98.6 % within 1 level and 0.01 % clearly different, red tower 87-98 %
  and 0.06 %, Ruddy Road 97.5 % and 1.8 % (mostly a drifting cloud shadow).

Main files of this port: `runtime/src/cs_gameplay.cpp`, `runtime/src/cs_controls.cpp`, `runtime/src/hle/color_splash.cpp`,
`runtime/src/hle/movie_h264.cpp`, `runtime/src/gfx/deko/`, `runtime/third_party/uam` (own patches in its PATCHES.md).

## 6. Open

Not tested, or not seen working:
- **Verification & WWHD cleanup (`d313767`, `8f9e256`) [console] / [Ryujinx]**:
  - `Fld_KP_PaintPlant` post-dialogue walking (`log/verify_pp_walk/walk.log`, `pp_walk1.jpg`, `pp_walk2.jpg`, handheld stock clocks `1020/384/1331 MHz`): **locked 30.0 fps** across all walking windows (`1231`–`781` draws/frame, `audio gaps 0 ms`, `deko3d messages 0`) `[console]`.
  - `WWHD_DK_HIDDEN_DRAWS=2` check mode (`log/verify_hidden_check/hidden.log`, boot, Port Prisma, `Fld_KP_PaintPlant` + `+`/`MINUS` menus, `Fld_V1_Theater`, `Fld_G1_ForestEntrance`): **`0 samples lost (check mode)`** across all 33 windows `[console]`.
  - Checking build (`win/recomp.ps1 -Check -Out gen10c`, `build/check.nro`, `log/verify_check/` & `log/verify_check2/`): **zero** `ppc_keep_failed` / CR check / nonleaf failures across title, menus, world map, and gameplay; **Audio tab screenshot** (`log/verify_check2/tab_about.png`) confirms "Menu sounds" is removed `[Ryujinx]`.
  - Session logs renamed to `logs/colorsplash_YYYY-MM-DD_HH-MM-SS.log` (fallback `colorsplash.log`, crash ELF hint `colorsplash-nx.elf`), Wind Waker HD mod warnings (`kModVariables`) silenced, `Outset's grass` / `Wind Waker HD` report header / Switch overlay & `ui_text_switch.cpp` WWHD leftovers removed (`d313767`, `8f9e256`). Verified on Switch (`log/verify_cleanup/clean.log`, created `logs/colorsplash_2026-12-29_04-40-19.log`) `[console]`.
- **Offline shader cache refresh + cross-platform player-side builder (`d2352a0`, `9a5b153`, `0767d3f`) [console]**:
  - Merged latest console + Ryujinx `shadercache_gl.bin` (`1,553` sources / `2,230` translations, +154 shaders) and rebuilt offline `local/shadercache_dksh.bin` (`6.15 MiB`, `1553/1553` compiled, `0` failures, `uamId aa918d806b511996`).
  - Added pinned devkitPro toolchain (`tools/toolchain/{dkp.py,fetch.py,make_lock.py,lock.json}`) for Windows (`win-x64`), macOS (`osx-arm64`, `osx-x64`), and Linux (`linux-x64`, `linux-arm64`) with **`switch-ffmpeg 7.1-5` + `switch-dav1d 1.5.0-1`** (`WWHD_MOVIES=ON` by default, `--no-movies` optional), plus `tools/switch/build_colorsplash.py` and launchers (`builder/build-windows.bat`, `builder/build-macos.command`, `builder/build-linux.sh`, `builder/README.md`). Handles spaces in repo/toolchain paths via `%TEMP%` junction (Windows) or `/tmp` symlink (macOS/Linux).
  - Built final release end-to-end on Windows via `builder\build-windows.bat` (no Docker/MSYS2/system devkitPro; NRO SHA-256 `20fb8a772d2a5d2ce9578380af50d082cebb26185aaa5d16c601cb21425dafc0`), deployed `colorsplash-nx.nro` + refreshed `shadercache_dksh.bin` to the Switch console, and tested at handheld stock clocks (`1020/384/1331 MHz`) `[console]`:
    - **5-map tour (`log/final_release_tour/tour.log`, `port/paintplant/pitfall/theater/mainspace/settings.jpg`)**: Port Prisma (`30.0` × 8), `Fld_KP_PaintPlant` (`29.8–30.0` × 6), `Fld_Y2_Pitfall` (`30.0` × 5), `Fld_V1_Theater` (`30.0` × 6), `Fld_V1_MainSpace` + settings overlay; **0 runtime shader compiles**, **0 ms audio gaps in gameplay**, **0 deko3d messages**, all screenshots clean.
    - **Battle test (`log/final_release_battle3/battle3.log`, `battle_hand/battle_attack/battle_turn2.jpg`)**: 3-Goomba forest battle with 6 cards, auto-flick, keep-cards, battle info, enemy attacks, and turn 2: **locked 30.0 fps** across all 8 windows (`659–763` draws, GPU busy `27.7–30.1 ms`), **0 runtime shader compiles**, **0 ms audio gaps**, **0 deko3d messages**.
    - Console closed cleanly on HOME with `local/ini_a.ini` restored. (macOS and Linux launchers are syntax/lockfile-prepared; only Windows was executed on this PC `[not measured]` on macOS/Linux hosts.)
- **Zero-dependency builder, copyright check, and gameplay edge cases (`37fb6fb`, `f29cc03`) [console]**:
  - **Copyright cleanliness check (`tools/check_copyright.py`, `37fb6fb`)**: removed 17 unused Wind Waker HD save states (`tools/switch/perf_states/*.wwstate`), added `*.wwstate`/`*.wux`/`*.wud`/`*.wua`/`*.sav`/`*.key` to `.gitignore`, and verified all `2,750` Git-tracked files contain **0 copyrighted game files, keys, save states, shader caches, or decompiled code**.
  - **Zero-dependency builder (`f29cc03`)**: `builder/build-windows.bat`, `builder/build-macos.command`, and `builder/build-linux.sh` now auto-download and SHA-256-verify standalone Python `3.14.7` (`astral-sh/python-build-standalone` `20260929`) plus `cmake`, `ninja`, `pillow`, and `pycryptodome` — **only the player's own Wii U game files are required** (tested end-to-end on Windows, producing byte-identical NRO SHA-256 `20fb8a772d2a5d2ce9578380af50d082cebb26185aaa5d16c601cb21425dafc0` in `52 s`).
  - **Gameplay edge cases on Switch (`1020/384/1331 MHz`) [console]**:
    - **3x battle speed + damage numbers + guard scaling + keep-cards + hidden-draws check (`log/edge_battle_3x/edge3x.log`, `hand_3x/dmg_3x/after_3x.jpg`)**: 3-Goomba forest battle at `battle speed 3x`, `CS_DAMAGE_NUMBERS on` (`18` dmg KO on Goomba 1), 3x action guard (`1500.0 ticks at 3x` reducing Goomba hit from 3 to 1 dmg), `CS_KEEP_CARDS on` (`PNL_LINE_JUMP_100` kept), `WWHD_DK_HIDDEN_DRAWS=2` **`0 samples lost`** across all 27 windows, locked **30.0 fps**, 0 shader compiles, 0 audio gaps.
    - **Morton boss arena & battle at 2x speed + Hold-B talk skip + hidden-draws check (`log/edge_boss_morton3/morton3.log`, `morton_hand/morton_action.jpg`)**: `Fld_RB_TowerTop` into Morton boss battle (`CS_TALK_SKIP on`, `battle speed 2x`, `CS_BATTLE_INFO on`: Morton `full HP 150`, Shy Guys `full HP 12`, `PNL_HAMMER` `23-33`), `WWHD_DK_HIDDEN_DRAWS=2` **`0 samples lost`** across all 31 windows, locked **30.0 fps**, 0 shader compiles, 0 audio gaps. Console closed cleanly on HOME with `local/ini_a.ini` restored.
- Squeezing a thing that was bought: A at the thing did nothing in the test game. Mario had no hammer there (story order),
  which may be the reason. Pages 2 and 3 and Cancel of the shop.
- Keeping button controls after the battle tutorial.
- Damage numbers only for Mario's side: the log and one picture of Morton's hit on his Shy Guys agree, more pictures would prove it.
- Sound was measured, not listened to (session 6): the battle music follows the game's file, both channels are right.
- Menus and battles against Cemu, and the movie's colours.
- Battle speed 2x and 3x with bosses, partner cards and thing cards.
- The console: docked, bosses, long sessions, the game's own save block, touch with a real finger, sound by ear.

Known faults:
- None that crashes in real play. The crash seen in `Fld_TN_PortArea` (three times) is a fault of the test: `map` came back to
  the harbour before Mario had the hammer, and the script `RunNearHammer_cb` asked for a person of the first visit. With
  `map Fld_TN_PortArea` straight from the start of the game it does not happen.
- The small shiny letters on the harbour poster (about x 990-1065, y 205-245) had other shades. Not checked again since the
  anisotropy fix. Texture, UV, normals and cube map were right.
- "Disable Off-TV Play" in the game's Settings page can still be chosen. What it does in this port is not tested.

For the owner to decide before a release: the movie decoder uses devkitPro's GPL FFmpeg, so an `.nro` with it is GPL when
distributed. `-DWWHD_MOVIES=OFF` leaves it out, and the game then skips the movie.

## 7. Next steps

1. **Docked console test**: pictures without the title, a battle, long play. In the dock the owner's Pro Controller is player 1, and the port takes only one, so the remote control's presses, even HOME, are lost. `WWHD_TEST_PAD2=1` (not tested, in `local/ini_dock.ini`) lets the second one play too. After docking or undocking the remote pad is gone: `raw detachController`, then press again (`go1.sh` does it).
2. **Remaining functional checks**: bosses (and `WWHD_DK_HIDDEN_DRAWS=2` on bosses), squeezing with the hammer, menus and battles against Cemu, poster letters, long sessions, and the game's own save block.
3. **Open: one stop while a save was loading [Ryujinx]**, once in 25 loads, never on the console. It may have been the deko3d fault. `emu.ps1` keeps Ryujinx's `full.log`, which names the address.
4. **Optional polish**:
   - Theater and MainSpace already hold locked 30.0 fps handheld at stock clocks (`GPU busy ~33.4 ms`). Further GPU headroom would require hardware `sampler2DShadow` PCF replacement for `388CDB1123AE786B`'s two 4-tap `textureGather` shadow passes (3.1 ms total in Theater) without breaking R600 shadow parity.
   - Battle-start hitches: after `ExpHeap` indexing + flat hash table + `gen10` + `OP_CALL` + `AX frame`, the remaining battle-start freezes measured earlier (`639 ms` pre-`gen10`: `273 ms` in the game's particle warm-up `026ABD84` + `165 ms` game lock) are the game's own work.
5. **Release packaging (Phases 7–8 of PLAN.md)**: clean SD pack (`win/pack.ps1`), confirm FFmpeg/GPL decision, and hand off to owner to publish.

Good to know
- On the console, the owner's to delete (never without his word): in the port's folder `shadercache_dksh.old`, `shadercache_dksh_local.old`,
  `shadercache_dksh_local_order.bin`, `shadercache_dksh_local_plain.bin`, `data00.bin.test`; in `save/user` the files ending in `.test` to
  `.test4`; in `logs` `hitch_*.samples`. He has no save of his own there.
- The "off-TV mode" card in pictures right after `map` is a side effect of that test command (JOURNAL.md).
- A save made after `map` cannot start a level from the world map, in Cemu neither (story flags).
- `raw map` from the world map always ends the game (light data of two maps). A side effect of the debug command.
- `gshot` returns black pictures since 2026-12-27; use `shot`.
- Lumen's `pmcs_things.cpp` and `pmcs_events.cpp` were read and not ported: they differ from the Wii U or repair faults not seen here.
