# Journal

Labels: [console], [Ryujinx], [PC], [offline] (computed from files), [not measured].

## 2026-12-26, session 1: phase 0, inventory

Commit: the first one of this repository.

- Dump: `main.rpx` SHA-256 `6c6369ea...d7f7b2`, equal to the hash Lumen pins. The hash in the brief was an unfilled
  placeholder. `app.xml` and `meta.xml` say title version 0. No update (v1) was found under `DATA` [offline].
- Second copy under `DATA/EUR` is the encrypted installable title, not used.
- RPX: 7,665,868 bytes of code, 482 symbols, 0 defined function symbols, 445 imports in 16 libraries [offline].
- ttt2-nx `cafe-census`: stops with `RPX: unsupported relocation type 251` [offline].
- Lumen `recomp.py --preserve-registers`: 27,595 functions, 63 code files, 138 MB of C, 432 of 445 imports used,
  6 unhandled `op=0` sites, 13.7 s [offline]. The C was not compiled.
- Imports called by game code whose name is not in the source (`tools/inventory.py`, a name search, not a link check):
  SwitchWakerHD 166, Lumen 106 [offline]. The 60 between them are Lumen's CNFP01 work.
- Middleware: NW4F 1.14.6 (eft, fnt, snd), PUX HE-AAC decoder and MP4 demuxer 1.0.4, Wii U H264DEC, lzma920, zlib125.
  No CRI, Bink or FMOD string [offline].
- Data: 8,151 files, 7.7 GB. 1,813 `.lzarc` (5.6 GB), 5,928 `.lz`, 257 `.aac`, 81 `.bfstm`, one `.bfsar`, one `.mp4`.
  48 `.bfsha.lz` shader archives. Lumen's `pmcs_unpack.cpp` holds an LzArc decoder [offline].
- Lumen's README and `.recomp.json` say it is playable on Windows. Not run here [not measured].

Decision: phase 0 passes. Base: SwitchWakerHD plus Lumen's CNFP01 changes (PLAN.md), approved by
the owner the same day.

## 2026-12-26, session 1 continued: PC build, Switch tree, first `.nro`

Commits: `258a53c` (import and HLE merge) and the one that adds this entry.

- Phase 1: Lumen rebuilt on the owner's PC from this RPX with the pinned llvm-mingw 20260922: exit 0 [PC]. The exe has
  not been started, so title and gameplay on the PC are [not measured]. Its runtime links prebuilt objects of
  Lumen's `sdk/` folder; only the game code and the listed files are compiled.
- Switch recompiler: CNFP01 added to SwitchWakerHD's `tools/recomp`: 27,595 functions, 64 files, 147 s [offline].
  Register locals are off (`--preserve-registers`), so this code is slower than it can be.
- HLE merged from Lumen: heaps, FS positions and save paths, AX decode, default threads, GX2 additions,
  30 Hz update wait. Not merged: staged save writes, movie decoder, surface rules, controls, script patches.
- 23 of Lumen's 30 literal code patterns match the Switch recompiler's output; none is applied yet [offline].
- First link of the Switch build in the pinned container (GCC 15.2.0): 0 undefined symbols, 27,593 game functions
  (two are renamed), `.nro` 51 MB.
- Ryujinx 1.3.3, on the way to `main()` [Ryujinx]:
  - it throws "HLE Process map did not have a process with ID 0" on an NRO whose NACP has a title ID, or an
    add-on content ID (its fallback). `tools/nro_no_title_id.py` blanks them in the emulator's copy.
  - `abort()` looks like a normal exit there. `__wrap_abort` and `fatal()` now also use `svcOutputDebugString`.
  - the abort came from `guest_bad_address`: the C had been generated before the address bounds fix. Regenerate
    `build/gen` after every change in `tools/recomp`.
- Run `log/emu4` after regenerating: `main()` reached, 1,528 MiB of guest memory mapped (code memory objects),
  `main.rpx` loaded, deko3d started, the game's first frame presented (0 draws, 2 skipped). Then the Ryujinx process
  itself ended, about 30 s after its start, with no error in either log. Cause not known [Ryujinx].
- Seen in that log, not fixed: "draws with the unsupported primitive type 17 skipped" (Lumen turns that rectangle into a
  strip with a linker `--wrap` of GX2DrawEx, which this build does not pass yet).
- Heap never used after start-up: 1,350 MiB in Ryujinx.
- Nothing has run on the console [not measured].

## 2026-12-26, session 2: title, gameplay, characters; gameplay changes

- Boot fixes: the system language file is supplied, and file reads into code memory go through a buffer in Ryujinx.
- Ryujinx answers one socket call at a time. A waiting `accept()` blocked the debug server; it polls there now.
  Screenshots, buttons and sticks work. `win/emu.ps1 -Live` reads commands from `win/live.txt`.
- Title screen, a new game, the opening talk in Port Prisma and walking around work [Ryujinx]. About 600 draws a frame.
- Fixed by comparing pictures [Ryujinx]:
  - Skinned characters were invisible. The shader translator left the bone loop at once (`ALU_BREAK`). Lumen's rule.
  - An unpainted sign showed another image. MEM1 ink images share addresses. Lumen's rule.
- Ported from Lumen but not seen working yet: paper halves edited by the CPU, bare paper light, printed side,
  occlusion queries (deko3d counters).
- Gameplay changes the owner asked for. All addresses were found in the PAL `main.rpx`; no source or release of the
  Reshuffled mod was opened. Code: `runtime/src/cs_gameplay.cpp`, `tools/recomp/colorsplash/hooks.txt`.

| Change | Where | State |
|---|---|---|
| B skips talk | 025E8510 | works: held B ran through the opening talk [Ryujinx] |
| Automatic flick | 02172068, menu state 0xF1 | builds, no battle reached [not tested] |
| Partner cards on bosses | 021371DC, 021372C0 | builds [not tested] |
| No one-shot by bosses | 0213DD40, new HP; costs half of the full HP instead | builds [not tested] |
| Option: keep used cards | 0242CEB0, except PNL_1UP_KINOKO* | builds [not tested] |
| Option: damage numbers | 02140CC4, Mario's own number effect on the enemy | builds [not tested] |

- Open question on one-shots: boss scripts also contain a `GameOver` call. If a script makes it without looking at
  Mario's HP, the damage rule is not enough.
- Nothing has run on the console [not measured]. Sound was not listened to.

## Session 3 (2026-12-26): comparison with Cemu, first battles

Rules from the owner: pixel-identical by default, picture changes are separate options he decides on. The console decides
performance. Cemu (`Paper Mario/Cemu`) is the picture reference, driven by `win/cemu.ps1`; `win/cmp.py` puts two
pictures and their difference side by side. All results below are [Ryujinx] against Cemu; nothing ran on the console.

Fixed, each found by comparison:
- One- and two-channel textures repeat their channels as Cemu does (red water).
- Loop breaks, front face, fullscreen rectangles as a fan, GX2 depth copy into a texture (contact shadows).
- `dFdy` was always 0 (uam patch 11). Mesa multiplies its operand by a driver uniform that deko3d does not have. The
  game's shadow bias sat at its maximum and soft shadows near their casters were missing. The console would have shown
  the same. A first theory (a Ryujinx fault) was wrong: two different quad swaps gave 0 too.
- Internal resolution is the Wii U's 1280x720 by default.

Port Prisma, first bubble, still area at the left (x 0-230, y 230-500): 46.7 % identical, 84.9 % within 1, 1.7 % differ
by more than 8 (2.4 % before the dFdy fix).

Open differences:
- The small mirror-like letters on the poster (about x 990-1065, y 205-245) have other shades. Checked and right: colour
  texture, UV, normal, all cube map faces and mips. The Wii U multiplication rule (`WWHD_STRICT_MUL=1`) changes nothing.
- Single pixels on near-horizontal edges (0.18 % of the still area differ by more than 30).
- The scene is kept in R11G11B10 floats: one rounding step is 2-4 levels in bright areas.

Battles (GamePad picture on one screen, forest Goombas and Morton):
- Works: map change, transition, card screen, button controls, painting, attack, enemy turn, defeat.
- Auto-flick, keep used cards, damage numbers, partner cards in a boss battle: seen working, `[gameplay]` lines agree.
- Not tested: no boss one-shot (Morton's special attack was not reached; an ordinary defeat was left alone, as it
  should be), 1-Up cards, the Gameplay tab, Paperyze and the card menu with buttons.
- Damage numbers also appear when a boss hits his own helpers (Morton: 12 on his Shy Guys). They should be Mario's only.

New debug server commands: `map Fld_R1_Tutorial [LINK]`, `card PNL_JUMP`, `coin 500` (wrong names end the game), `raw dump
X Y ...` with the draws that changed these pixels. `[dev] WWHD_GLSL_OVERRIDE=1` replaces a shader from
`glsl_override/HASH.frag`, `WWHD_CLEAR_TRACE=N` logs who clears N x N targets.

## Session 4, 2026-12-26/27: levels against Cemu, opening movie [Ryujinx]

`win/cemu.ps1 -GoTo MAP` puts Cemu on the same map as the port's `map` command. Compared: only pixels that stand still in
all shots of both sides (54-74 % of the picture; the rest moves: characters, leaves, light shafts, cloud shadows).

| Map | within 1 level | differ by more than 8 | before |
|---|---|---|---|
| Fld_G1_ForestEntrance | 98.6 % | 0.01 % | 0.94 % |
| Fld_RB_TowerTop | 87-98 % (two runs), within 4: 99.9 % | 0.06 % | 0.16 % |
| Fld_R1_Tutorial | 97.5 % | 1.8 % (the cloud shadow drifts) | 18.8 % |

Found and fixed:
- Ruddy Road's sky was white. The sun's glow takes its strength from an occlusion query. The answer was read one frame
  early, and Ryujinx writes the two reports later than the fence, so the count was negative and became about 2^64. The
  first half would have hit the console too. Each report now starts at "not yet".
- Anisotropic filtering that the game asks for was ignored: ground textures were blurred at flat angles.
- `GX2SetPolygonOffset` and `GX2SetPointLimits` did not exist (depth bias dropped).
- 0 * infinity = 0 in every shader through Maxwell's FMZ mode (uam patch 12). No picture is known to need it yet.
- The sound output mode was read from Zelda's addresses. It is fixed to the TV mix now. Not listened to.

Opening movie: `hle/movie_h264.cpp`, devkitPro's FFmpeg. All 2500 pictures play, then the harbour scene starts. Ryujinx's
NVDEC refuses the stream, the software decoder takes over (6.5 ms a picture on the PC, not measured on the console). NVDEC
on the console is not tested. The movie's colours are not compared with Cemu. `skipIntroMovie=1` skips it (used by the
test scripts, whose waits assume it). This FFmpeg is GPL: an .nro with it is GPL when distributed
(`-DWWHD_MOVIES=OFF` builds without it, the game then skips the movie).

No boss one-shot: seen working with Morton's attacks set to 999 (44 HP left 19, the next hit ended the battle). Saves:
written, loaded, and accepted by Cemu.

Still open: poster letters, single pixels on flat edges, menus and battles against Cemu, 1-Up cards, Gameplay tab, sound.

## Session 5, 2026-12-27: buttons instead of the pen, settings menu [Ryujinx]

- The game's menu could only be opened by touching "Open Menu", so a docked console had no menu. `runtime/src/cs_controls.cpp`
  (addresses and conditions from Project-Lumen-Etherion, MPL-2.0): Plus opens and closes it, a pointer moved by the left
  stick or the d-pad touches with A, ZL / ZR turn over the cards. A click of the right stick shows the pointer anywhere.
  Seen working: world map, level, Status, Cards, Items, the game's own Settings page.
- Written, not reached yet: right stick for the scissors, putting a card into a cut-out and painting it, the thing shop,
  the tutorial that switches the controls to touch, the stop at the end of the movie's sound. Y did nothing in
  Fld_RB_BridgeBreak: a story flag that allows cutting out is missing in the test game, or no cut line was in view.
- The port's settings menu (hold Minus) ended the program every time, also from the first pointer: Wind Waker HD's mod
  setup was asked without ever being started. Removed, with the Mods, Saves and Warp tabs, "Prepare graphics", gyro
  aiming, the update check (it asked for SwitchWakerHD's releases) and the Zelda texts seen so far.
- Gameplay tab: both options switched on inside a battle and took effect. Keep used cards: Jump kept, 1-Up Mushroom gone.
- Debug server: `flag NAME [N]`; `flag GS_TN_OpeningSeq_FLG 100` unlocks the menu's tabs. `map` from the world map ends the
  game (test command only).

Still open: cutting out, shops, damage numbers for Mario's side only on a picture, poster letters, menus against Cemu, sound.

## Session 6, 2026-12-27: cutting out, thing shop [Ryujinx]

- Cutting out works with buttons (log/cut5): Y, the right stick round the dashed line, d-pad for the card, A places it, A
  paints it. Jump gave "Nothing happened", the Plunger played its scene. B leaves. No code change was needed.
- Why Y did nothing before: the story flag `GF_EXT_Paperyze_Unable` was set (022FE70C), and Mario stood in the wrong place.
  `data_paperyze.elf` lists the place for each of the 46 maps with cut lines (022FEB78 compares it with the camera).
- `flag NAME off` in the debug server: the scripts' offFlag. A number only reached the GS counters.
- `GS_TN_OpeningSeq_FLG` runs from 0 to 17. The value 100 used so far left the harbour without people.
- Thing shop (log/shop2): list, detail page and Buy with the pointer, 900 to 750 coins. Squeezing the thing with A did nothing;
  the test game has no hammer yet. Not explained further.
- Right stick click: pointer on and off in a level.
- Damage numbers: Morton's hit on his own Shy Guys (12) showed no number on the one picture at that moment.
- One source file was edited while a build ran. The build had not reached it, the result was checked in the log.
- Sound (log/snd1, 157 s): no clipping, no gap inside music. Battle music against `BGM_BTL_Normal_ch0`: correlation 0.94 left and
  right, 10.0000 s further after 10 s, channels not swapped. The forest music was not identified.
- `WWHD_DK_NULL=1` drops all draws: 697 counted, 0 executed, the game runs on (log/null1). `WWHD_SCHED_STATS=2` prints the
  CPU use of each game thread.
- Touch next to the buttons (log/touch1 to touch3): `touch` in the debug server feeds the path of the console's touch screen.
  Battle turn, menu, cutting out, placing and painting work by finger with the setting "Basic + Buttons": the game reads the
  buttons only in that mode, but the pen in all of them (0242BDCC, 02192408, 02614404). New: the button pointer stays hidden after
  a finger until a button is used, and an A that brings it back does not click.
- The crash in the harbour, three times (log/shop1, touch3, dead2): `RunNearHammer_cb` calls `IsInScreen` with an empty handle.
  Only possible when the harbour is entered a second time without the hammer, as the `map` command does.
- Thing shop by finger (log/shop3): page 2, back, detail, Buy (900 to 750 coins), talk. The hammer on the crates was not
  reached with scripted jumps, so squeezing is still open: easiest to check by hand.

## Session 7, 2026-12-27: first console run [console]

Handheld 1280x720, stock clocks read by the program: CPU 1020, GPU 384, memory 1331 MHz. Started from the Home menu (4 cores).

- Test 1, first try (log/console1): title and the whole opening movie, then the program ended while the harbour was loading. The
  render thread copied uniforms from game memory whose page was missing. A file read was filling that memory: Horizon takes
  the pages of a read's buffer away from the process until the read ends. Ryujinx always used a bounce buffer and hid it.
  Fixed in `hle/fs.cpp`: files go through a bounce buffer everywhere.
- Test 1, second try (log/console2): title, movie, harbour, talk, walking, Home menu, close. No crash in 8 minutes.
- Speed in the harbour: 26.1 to 29.1 fps, the GPU needs 34 to 38 ms a frame, of that 20 to 23 ms in the main colour pass. The
  render thread needs 0.22 to 0.31 s of CPU a second, the game's main thread 47 % of its core.
- The three polling threads (`fs::Manager` two, `save::Fs`) use 23, 24 and 51 % of a core while they wait.
- The opening movie is decoded by NVDEC (9.35 ms a picture, worst 206) and shown at 27.8 fps; the render thread is at 94 % then.
- 679 MiB of heap never used. No shader was missing with the cache from Ryujinx.
- Test 2 (no drawing) was left out: test 1 already shows that the CPU is not the limit.

### Pixel shaders and depth compression [console]

`WWHD_DK_GPU_DRAWS=1` (new) times each draw of the sampled frames by pixel shader. In the title scene one shader, 388CDB1123AE786B
(the game's lit material), took 19.5 of 42 ms for 876,000 pixels. Its compiled code had 998 instructions and 67 registers. Cemu
writes each R600 clause with its own test of the execution mask, and uam turns every such test and every `? :` into predicates
and branches, 13 cycles each.

`glsl_convert.cpp` now rewrites pixel shaders before they are compiled: neighbouring blocks with the same mask become one, selects
become `mix()` or a cast, and the clamp and cube map helpers have no branches. Same values: the helpers gave no difference in 21,000
cases. All 222 pixel shaders compile, with 22 % fewer instructions and 32 % fewer stall cycles. The shader above: 704 and 49.
`WWHD_DK_SHADER_REWRITE=0` turns it off (own cache file). Depth buffers are compressed by the hardware now as well
(`WWHD_DK_DEPTH_COMPRESSION=0`).

Handheld, stock clocks (1020 / 384 / 1331 MHz), title scene, same program, runs in this order:

| Run | fps | GPU ms a frame |
|---|---|---|
| old program | 23.5 | 42.1 |
| old program, depth compression | 24.4 | 40.6 |
| both on | 30.0 | 32.9 |
| both off | 23.5 | 42.2 |

Harbour at the first talk bubble: 26.2 to 26.7 fps before, 30.0 fps and 28 to 31 ms now. Pictures: right by eye in both scenes; the
world map in Ryujinx is the same with the rewrite on and off (no more difference than between two frames of one run).

The opening movie ran at 20.3, 27.8 and 19.0 fps, always with the render thread at its limit: its two linear planes (1350 KiB a
picture) were copied byte by byte through the address function, 35 to 50 ms. `decode_level` now copies whole rows of linear
surfaces. Movie: 30.0 fps, render thread CPU from 940 to 67 ms a second (log/console5).

### Forest and first battle [console]

`CS_AT` (new, [dev]) runs debug commands at a set time, so the console reaches any map without the debug server. Forest entrance:
700 to 810 draws, GPU 32 to 34 ms, 29.1 to 30.0 fps. Battle against three Goombas: GPU 34 to 35 ms, 28.6 to 29.1 fps (log/console7).
The lit material shader takes 12 ms of it, the copies of scene and depth pictures 3.7 to 4.5 ms.

Tried and dropped: copying the scene picture with a full-screen draw instead of the copy engine. 1.2 instead of 1.4 ms in the title
scene, and the GPU faulted while the harbour was loading (log/console8); with the same program and the pass off it did not
(log/console9). The cause of the fault was not looked for: the gain is too small.

### Copies that are not needed [console]

A traced forest frame has five to six copies of 1280x720 pictures, 0.7 to 0.8 ms each. Four are not made any more
(`WWHD_DK_SKIP_COPIES=0` makes them again):

- The game copies its depth buffer into a texture twice. No draw writes depth in between, only stencil, which nothing samples.
  `Surface::depthSeq` follows real depth writes, and `copy_surface` leaves out a copy of the same depth.
- Three full-screen passes sample the picture they draw into. The port made a snapshot for each. Now the target gets a second
  image and the draw reads the old one (`swap_target`). Only when `replaces_target` has proven from the state and the four
  corners in guest memory that the draw writes every pixel.

Handheld, stock clocks, same program and session (log/console10): forest start view 31.6 ms without, 29.6 ms with; harbour 29.5 and
27.6 ms. Battle against three Goombas: 30.0 fps at 31.3 to 32.4 ms; 28.6 to 29.1 fps at 34 to 35 ms with the program of the session
before (no battle in the control run). Pictures: right by eye in harbour, forest and battle; the world map's ground is equal in
Ryujinx with the switch on and off.

### Option: card damage and enemy HP

The owner asked for it after a feature list of the Reshuffled mod. Nothing of the mod was opened; everything comes from the PAL code.
"Card damage and enemy HP" in the Gameplay tab (`gameBattleInfo`, off by default):

- Card descriptions get a last line, "Damage: 23-33 x3" (hook 02438AD0, the text for a label). The rule is the game's own (0213CE1C):
  base +0x3C, paint +0x40, table +0x44 by further hit or timing, +0x10 = 1 when the table adds to the paint, +0xC the number of attacks.
  The number is for the fully painted card. A first number for the first hit or the plain timing, a second for the best.
- The name of a targeted enemy gets its full HP, "Goomba HP 6" (site 02183808, unit +0x1E4), in front of the size tag at its end.
- Words by language as the game's texts have them (KP, PV, PC ...). The Russian short form is ours, the game writes the word out.
- Partner cards list nothing: their record has no damage, the partner attacks with its own.

Checked: unpainted Jump did 3 (base 3), painted Jump 20 (listed 20) [Ryujinx]; painted Hammer 25 (listed 23-33), Hammer x3 25 and 23
(listed 23-33) [console]. The wave that hits the neighbours does less (10). Descriptions in English and German, five lines fit.
The switch in the menu works and is kept [console]. The list with the enemies' HP was seen in Ryujinx, on the console only in the log.

A script that asks for the position of an expired item (02516868) no longer reads through a null pointer (hook 02262F24, the fault was
found by Lumen). Not seen in play.

### Saving, loading and a whole battle [console]

log/console11, handheld, stock clocks: battle with buttons from the first card to the coins; saved (debug command `save`, which does what
the scripts' save does), closed, started, loaded: place and coins were right. No crash. The save block of the game was not used.
With six cards in the hand the battle ran at 27.9 to 30.0 fps, mostly 28.8 to 29.7, GPU 32.5 to 35.2 ms. The 30.0 fps noted above
were a battle without cards.

"Start" with A on the world map does not enter the level with a save made after `map`. Cemu does the same with the same save
(log/cemusave): the story flags are missing. Not a fault of the port.

### Option: battle speed 2x and 3x

"Battle speed" in the Gameplay tab (`gameBattleSpeed`, 1 by default). The object at 100B5F30 holds a tree of clocks: +0x48 menus,
+0x78 the field, +0xA8 the battle, each with a rate (+0xC) and the ticks of the frame (+0x10). The port sets the rate of the battle's
clock once a frame. The game does the same with the field's clock to skip events (022B5AB4, rate 15).

- Normal speed while the player chooses cards (hook 021714C0) and while an attack command is open (battle +0x88, there +0x40, more
  than 1). Its windows are counted in ticks of this clock, so they would get shorter.
- The guard (command 1) runs at full speed. Its press counts 500 ms of the clock times a scale (+0x30); hook 02120394 raises the scale
  by the rate, so it holds as long as before. At 3x a press 13 frames before the hit still guarded: 1 damage instead of 3 [Ryujinx].
- Menus and the change back to the cards (65 to 79 frames) keep their speed: another clock.

From the last card to the next choice, in frames, same actions: 248 and 457 at 1x, 154 and 289 at 3x [Ryujinx]. On the console
(log/console12) an enemy turn with the same attack took 291 frames at 1x and 154 at 3x; the enemies' own attacks 64 and 31, or 236
(Ryujinx) and 139 at 2x. Hits and damage are the same, a win without damage gives 3 coins at 3x too (log/co3). Changing the speed in
the middle of a battle works. `CS_BATTLE_TIMES=1` logs the parts of a turn. Not tested: bosses, partner cards, thing cards, 3x with
other enemies. Sounds are not sped up.

### Two savings on the GPU [console]

**Copies that wait.** The game copies the scene picture (F4000800, 1280x720, 16-bit float) to E0225800 twice a frame for materials that
look through themselves, and no scene traced so far has such a material: 28 traces, never sampled. Such a copy now waits. The commands
after it are held back until a draw uses the copy (it is then made in its place, by a command list of its own, before the held ones),
the next copy replaces it, or the frame ends. If a copy is used after it was given up, the port logs it, copies late and stops
waiting for good; not seen yet. A copy to another picture meanwhile is made as usual. In battle that is the enemies' picture on the
cards screen, which is used. `WWHD_DK_WAITING_COPIES=0` copies at once, `=2` makes every waiting copy after all (a test of that path:
pictures and log fine [Ryujinx]). The log line `scene copies per frame` counts them. The two depth copies a frame are sampled (soft
edges) and stay.

**Nested branches.** Cemu keeps the R600 execution mask in variables and asks for it before every clause. `nest_masks`
(`glsl_convert.cpp`) writes real nested branches instead; loops and other shapes stay as they were (27 of 222 pixel shaders). 52 shaders
changed. The game's lit material, 388CDB1123AE786B: 704 to 661 instructions, 2558 to 2281 stall cycles; no shader got longer. With
random results for every test, old and new text run the same statements in the same order (258 paths, `flow.py` in
`local/session_tools`). `WWHD_DK_SHADER_REWRITE=1` is the form without them. The shader cache's id changed:
`shadercache_dksh.bin` was built again from the console's list (986 shaders, all compile).

Handheld, stock clocks, same program, order new, old, old, new (log/gp1; the first new run still made one of the two copies in battle):

| | forest: GPU ms | battle with six cards: GPU ms | battle: fps |
|---|---|---|---|
| old | 29.3, 29.6 | 33.7, 33.6 | 29.5, 29.5 (lowest 28.6) |
| new | 27.7, 27.5 | 32.0, 31.2 | 30.0, 30.0 (lowest 29.9) |

Pictures by eye right in the forest, the cards screen and one whole turn. The start of a battle still drops for about ten seconds.

### Freezes at the start of a battle: the port's memory allocator [console]

The hitch profiler (`logs/hitch_profile.flag` on the SD card, `tools/switch/main_profile.py --hitches`) recorded the slow frames
(log/bs1). In the longest ones 70 to 95 % of the main thread's time was `MEMAllocFromExpHeapEx`: the port kept the free blocks in a map
and walked it from the top or the bottom until one fitted, thousands of small blocks for each allocation.

`exp_heap.h` now finds the block through an index: the largest free block of each 4 KB page and a binary tree of the maxima. The
addresses are the same as before: 993,663 random allocations against the plain walk (`exp_heap_test`, also with the sanitizers).

| Start of a battle (frames over 50 ms from the touch to the cards) | freezes | together | longest |
|---|---|---|---|
| before | 11 | 2273 ms | 515 ms |
| after | 5 | 639 ms | 273 ms |

One run each, handheld, stock clocks, with the profiler on. Loading a map uses the same allocator: frames before the forest that took
728 and 284 ms are at 308 ms and under 50. What is left at a battle's start: 273 ms in the game's particle system (026ABD84, called from
0222D4A4 with a number of steps to run ahead) and 165 ms waiting for a lock of the game. Both are the game's own work.

A longer session fragments the heap more, so the old walk got slower with time; not measured.

### Twelve large maps [console]

log/tour1, handheld, stock clocks, `CS_AT` with a map every 35 s, standing still after the load. All load, no crash, pictures right by
eye, one exception to look at: Fld_KP_PaintPlant showed the "off-TV mode" card of the TV screen at the time of the picture.

| Map | fps | GPU ms | limit |
|---|---|---|---|
| Fld_V1_GardenMaze, J1_OutSide, KP_CastleGate, AD_Town, GB_CircusStage | 30.0 | 27 to 32 | |
| Fld_R3_MagmaEntrance | 29.9 | 21 | |
| Fld_O2_TogeEntrance | 27.7 | 28 to 35 | GPU and main thread |
| Fld_YB_Concourse | 27.2 | 24 to 33 | main thread |
| Fld_V1_Theater | 25.1 | 39 to 40 | GPU, 1700 draws |
| Fld_R1_RollGround | 24.0 | 25 to 29 | main thread |

GB_CircusTent and KP_PaintPlant were not measured (scenes with events). The main thread's time in Concourse and RollGround is spread
over hundreds of game functions; no function of the port stands out (hitch profiler with a threshold of 36 ms).

### The game's code with registers in locals [console]

Until now the generated code was made with `--preserve-registers`: every guest register in memory, every condition bit computed, all
register passes of the recompiler off. Without it 27,531 functions keep registers in locals, 488 small hot leaves are inlined and
the 2,877 functions seen in the console's samples (`tools/recomp/colorsplash/hot_functions.txt`) lie together. The `.nro` is 6.6 MB
smaller.

- Checking build (`WWHD_RECOMP_CR_CHECK=1 WWHD_RECOMP_NONLEAF_CHECK=1`), which stops when a function changes a callee-saved register
  or reads a dropped condition bit: 400 s of harbour, forest, a battle turn and four large maps without a stop (log/chk1)
  [Ryujinx]. It does not check the pass that leaves out volatile registers by callee, and only code that runs.
- Console (log/fast2), handheld, stock clocks, order old, new, new, old:

| | RollGround: fps | main thread, ms a frame | Concourse: fps | main thread, ms a frame |
|---|---|---|---|---|
| old | 23.6, 23.6 | 36.9, 36.6 | 26.7, 27.0 | 33.3, 32.8 |
| new | 29.4, 29.9 | 28.4, 26.8 | 30.0, 30.0 | 26.1, 25.0 |

- A whole battle with cards won by buttons: every 5 s report 30.0 fps, the start 28.7; frames over 50 ms at the start 379 ms together,
  longest 186. Saved (debug command), closed, loaded: place and HP right.
- Fld_KP_PaintPlant plays its scene in Ryujinx and on the console, 23 to 24 fps with GPU 35 to 45 ms. The "off-TV mode" card of the first
  picture was not seen again.

`win/recomp.ps1` makes the code on the PC (6 minutes; `-Check -Out gen10c` the checking form), `win/nx_build.ps1` compiles `build/gen10`;
`-Gen gen` is the old form.

### Icon

The `.nro` carries the game's own menu icon: `tools/make_icon.py` makes `local/icon.jpg` (256x256) from `meta/iconTex.tga`, and
`win/nx_build.ps1` hands it to the build. The picture stays out of Git. The tile on the owner's HOME screen is a forwarder with a
picture of its own; it changes only when the forwarder is made again.

### What the GPU does in Fld_V1_Theater (25.3 fps, 39.2 ms) [console]

log/gd1, log/an1, `WWHD_DK_GPU_DRAWS=1`. Fld_O2_TogeEntrance is at 30.0 fps since the faster game code; left are the Theater and
Fld_KP_PaintPlant (23.5 fps, 43 ms).

| Pixel shader | Theater | PaintPlant |
|---|---|---|
| 388CDB1123AE786B, the lit material | 20.3 ms, 354 draws, 0.84 M pixels | 15.1 ms, 488 draws, 0.82 M pixels |
| 991DB8D139051E23, depth pass before it | 4.4 ms, 606 draws | 11.5 ms, 536 draws |
| 9C64BF9CF65458A2, shadow map | small | 8.2 ms, 74 draws |

- No overdraw: the material runs about once a pixel, thanks to the depth pass.
- The game's anisotropic filter costs nothing here: 20.24 ms without it (`WWHD_DK_ANISO_CAP=1`, new test switch), 20.23 with it.
- At half the internal resolution (`WWHD_RES_SCALE_AT`, a quarter of the pixels) the material still takes 12.7 ms: more than half of its
  time goes with the triangles, not the pixels. The depth pass draws about 630,000 triangles, many of them smaller than a pixel block.
- Dual issue in the shader compiler: tried by the base's authors, wrong pixels and no gain (uam PATCHES.md, 7).
- Next idea, exact: depth-only draws run the game's full vertex shader. With only the position left, 120 vertex shaders lose 19 % of
  their instructions and all other outputs (`pos.py` in `local/session_tools`) [offline].

Two Ryujinx runs in the Theater ended with the PC's graphics driver giving up (`ErrorDeviceLost`, 5 fps from the start, the graphics chip busy
otherwise). The same map ran before in Ryujinx and five times on the console: not counted as a fault of the port.

### A crash in deko3d, and hidden draws [console]

**The crash.** `dkCmdBufBindVtxBuffers` writes 6 words for each vertex buffer and reserved 5. When that fell on the very end of a 64 KiB chunk
of command memory, the next chunk's first command overwrote the last word, and the GPU stopped with a method error
(`type 2, info 00100000 00001F28 00000000 200205F2 0000B197`: the end address of a vertex buffer, and as its value the header of the
index buffer's command). It can hit in every build before `dc68117`, by chance. Here the extra commands of the hidden draws below moved
it to 15 to 33 s in Fld_O2_TogeEntrance, twice in two runs (log/hd1). Fixed (PATCHES.md, 5), with 32 spare words for every other
count: the same run then went on for 90 s, and a minute in Fld_KP_PaintPlant. A GPU fault now logs the GPU's own error.
Whether the one stop in 25 save loads [Ryujinx] was the same is not known.

**Hidden draws: tried, slower, taken out again.** `WWHD_DK_GPU_DRAWS=2` counts the draws that pass no sample. Of the lit material's draws that
was 209 of 351 in the Theater (6.2 of 20.3 ms), 131 of 486 in PaintPlant (1.9 ms), 216 of 519 in TogeEntrance (2.4 ms). An object that passed
no sample in the depth pass cannot pass in the color pass, so the depth draws were counted and the color draws made on that
condition (conditional rendering). It worked and the pictures were right by eye, 58 draws a frame skipped in the Theater. The game draws 11 shapes
a frame there with the depth function "always", and what was counted before them does not hold after them, so most were out of
reach. Same program, one session, order on, off, off, on (log/hd2), handheld, stock clocks:

| | Theater: fps | PaintPlant: fps |
|---|---|---|
| on | 24.3, 24.7 | 21.7, 21.9 |
| off | 25.3, 25.3 | 23.2, 23.4 |

Two reports around every depth draw cost more than the skipped draws. The code is in `671003a`, without the later handling of
the "always" shapes.

In the Theater the render thread is close to its limit as well: 810 to 820 ms/s of CPU time at 25.3 fps, 32 ms a frame.

Position-only vertex shaders for the depth pass: dropped before building. The shaders in question have 84 instructions and one
output; less than a tenth would go.

### Six more large maps [console]

log/tour2, handheld, stock clocks, standing still, build `d36294e` (hidden draws out, deko3d fixed). All load, pictures right by eye, no GPU
error.

| Map | fps | GPU ms | main thread busy |
|---|---|---|---|
| Fld_V4_ToudaiPort, Fld_VB_OtakaraPort | 30.0 | 24 to 32 | 67 % |
| Fld_Y1_LengthPipe | 29.3 | 22 to 28 | 57 % |
| Fld_O3_CraneArea | 28.4 | 28 to 33 | 59 % |
| Fld_G4_WideDepth | 28.2 | 35 to 37 | 45 % |
| Fld_B3_OutSide | 26.1 | 32 to 39 | 45 % |

The main thread has room everywhere now. The GPU is the limit of WideDepth and OutSide. LengthPipe and CraneArea stay just under 30 with a GPU
below 33 ms on average: not explained yet.

### GPU ideas from SwitchWakerHD and renut_nx_ultimate_base [console]

Both were read for GPU work (SwitchWakerHD `docs/gpu-optimizations-spike.md`; the owner's copy of renut_nx_ultimate_base of
2026-12-15, its `docs/changelog.md`, `docs/ultimate-fixes.md` and uam `PATCHES.md`). The GitHub page itself could not be read.
Logs in log/sched, handheld, stock clocks, standing still, one program for everything, 25 s per value after each load.

**Kept: the order of shader instructions (uam patch 13).** Runs on, off, off, on:

| Map | on | off | on | off |
|---|---|---|---|---|
| Fld_V1_Theater | 26.7, 26.7 fps | 25.4, 25.4 fps | 37.2 ms | 39.2 ms |
| Fld_G4_WideDepth | 29.9, 30.0 fps | 27.8, 28.2 fps | 33.3 ms | 35.2 ms |
| Fld_KP_PaintPlant | 24.4, 23.8 fps | 23.9, 24.1 fps | 39.2 ms | 40.0 ms |
| Fld_B3_OutSide | 26.2, 25.8 fps | 26.2, 25.9 fps | 35.9 ms | 37.0 ms |

The last two did not change beyond the spread of the runs. Pictures: walls, floors and houses are the same at six times the
contrast; what differs moves (light beams, water, fog, belts), because the runs are not at the same moment.

**Kept without a measurable effect:** uam patches 14 and 15 and the flush mode of patch 12 (wrong foldings; no shader seen so far
changes).

**Dropped:**
- The tiled cache (`WWHD_DK_TILED_CACHE=1`): Theater 26.7 to 24.1 fps, WideDepth 29.1 to 28.1, the others the same. Renut's notes
  say the same of three of its games. It stays off.
- A submit every 128 draws instead of 1,024 (`WWHD_DK_SUBMIT_DRAWS`): OutSide 26.0 to 24.9 fps, CraneArea 28.7 to 28.3, LengthPipe
  29.4 to 29.1. The GPU's idle time at the frame's start (6 to 7 ms in the last two) goes, and its passes get longer by the same.
- Selects of selects, constant selects, early discards (renut's uam patch 11): no shader of ours has the pattern.
- Already on here: zcull, colour and depth compression, depth draws without a pixel shader, barriers only where needed.

**Seen on the way:** OutSide copies 12 MB of vertices into the stream every frame, and core 1 is busy 98 % while the main
thread has 45 %. CraneArea and LengthPipe are limited by neither the GPU (27 to 29 ms) nor one CPU thread alone.

### Vertices kept between frames [console]

The base copies every visible model into the frame's stream slice, every frame: 12 MB in Fld_B3_OutSide, 24 MB in Fld_V1_Theater (the
slice holds 32). In Wind Waker most of that was animated; in Color Splash nearly none is. Now a range that was drawn in four
frames without a signal of the game for its pages (DCFlushRange, DCStoreRange, GX2Invalidate, a file read) is copied once into
a 96 MB block and drawn from there until the next signal (`runtime/src/gfx/deko/memory.cpp`, `write_watch.cpp`,
`WWHD_DK_KEEP_VERTICES`: 0 off, 1 on, 2 on with every use compared with the game's bytes).

- Rule checked with mode 2 (log/kept): title, four maps, a battle with two turns: no byte changed without a signal, also after
  map changes, when the game reuses the memory. 85 to 99 % of the large vertex copies are gone in the maps.
- Speed, on, off, off, on, same program, standing still:

| Map | on | off |
|---|---|---|
| Fld_KP_PaintPlant | 24.6, 24.4 fps | 23.8, 23.6 fps |
| Fld_V1_Theater | 26.9, 26.9 fps | 26.6, 26.5 fps |
| Fld_B3_OutSide | 26.2, 26.1 fps | 25.9, 25.6 fps |
| Fld_G4_WideDepth | 29.7, 30.0 fps | 30.0, 30.0 fps |

  Core 0 is busy 53 to 69 % instead of 58 to 84 %. No GPU error; pictures right by eye.
- Seen: in PaintPlant the main thread runs 90 % of the time, so the game's code limits that scene as much as the GPU does. In the
  other maps core 1 is busy 99 % with the main thread at 45 to 65 %: something else uses the rest.

### The file threads sleep while there is nothing to read [console]

`fs::Manager`'s two threads and `save::Fs`'s one poll their queue with OSYieldThread (025E2104) all the time: 18, 19 and 50 % of a
core on the console, and core 1, the main thread's, was busy 99 %. Now they sleep 0.5 ms at each yield when no thread had a job
or read a file for a second (`WWHD_POLL_SLEEP_US`, 0: off). Logs in log/poll, handheld, stock clocks, standing still, on (j)
against off (k), same program:

| | on | off |
|---|---|---|
| Fld_B3_OutSide | 27.1 fps | 25.9 fps |
| Fld_O3_CraneArea | 29.5 fps | 28.9 fps |
| Fld_KP_PaintPlant | 24.7 fps | 24.4 fps |
| Fld_V1_Theater | 27.0 fps | 27.0 fps |
| Cores 0 / 1 / 2 busy (CraneArea) | 29 / 65 / 62 % | 60 / 99 / 72 % |
| Slow frames of the start and four loads | 12.1 s | 12.3 s |

Three earlier forms gave the same speed in play (seven runs on, five off in all) and longer loads: up to 1.7 s at the start and
0.3 to 0.9 s a map. While a map loads one thread works and two wait, and the file steps are many and short; with the
waiting threads asleep each step took longer. `local/session_tools/loads.py` sums the slow frames per load.

### The main thread in Fld_KP_PaintPlant, and the mutexes [console]

The hitch profiler (log/pp, 625 frames of 42 ms): 36 ms are work, spread over some hundred game functions, none above 0.9 ms
by itself. Of our own code the game's mutexes stood out, 3 to 3.5 ms with OSGetDefaultThread, nearly all from the game's heaps
(f_0211CF98). A lock and an unlock took a host mutex each. `runtime/src/guest_mutex.h`: both are one atomic step while nobody
waits; test `runtime/tools/guest_mutex_test.cpp` (four threads, 4 million locks, also under ThreadSanitizer).

There is no switch for it, so two programs were compared in one session (log/mutex), new, old, old, new:

| | new | old | main thread new | main thread old |
|---|---|---|---|---|
| Fld_KP_PaintPlant | 25.6, 25.4 fps | 24.2, 24.4 fps | 34.3, 34.8 ms | 36.7, 36.9 ms |
| Fld_O3_CraneArea | 29.6, 29.4 fps | 29.4, 29.6 fps | 18.9, 19.4 ms | 19.7, 19.8 ms |
| Fld_V1_Theater | 27.0, 27.0 fps | 27.0, 27.0 fps | 23.1, 23.2 ms | 23.6, 23.4 ms |
| Fld_B3_OutSide | 27.2, 26.9 fps | 26.6, 27.2 fps | 16.4, 16.7 ms | 16.9, 16.6 ms |

PaintPlant is a scene: left alone, the belt carries Mario into a Game Over after about 50 s, so a tour must leave it in time.

Same build: a battle won (two cards), saved (debug command), closed, started, loaded: place and HP right, no crash report.

### A slightly late game update keeps the schedule [console]

Fld_O3_CraneArea and Fld_Y1_LengthPipe ran at 28.4 to 29.5 fps with the GPU idle 5 to 8 ms at each frame's start and time left on
every core. The cause was the 30 Hz deadline at the end of each game update (GX2WaitForVsync, Lumen's rule): an update that
came late by any amount started a new schedule, so the time it was late was lost for good. Now an update up to 17 ms late keeps the
schedule and the shorter ones after it make up for it; a longer stall (loading) still drops the time
(`WWHD_LATE_UPDATE_MS`, 0: the old rule). The game never runs faster than 30 updates a second on average.

log/late, handheld, stock clocks, standing still, same program, on, off, off, on:

| | on | off |
|---|---|---|
| Fld_O3_CraneArea | 29.9, 29.9 fps | 29.5, 29.5 fps |
| Fld_Y1_LengthPipe | 30.0, 29.9 fps | 29.7, 29.4 fps |
| Fld_B3_OutSide | 27.2, 27.1 fps | 27.1, 26.7 fps |
| Fld_VB_OtakaraPort | 30.0, 30.0 fps | 30.0, 30.0 fps |

Of 150 frames in CraneArea, 0 and 1 stayed three vblanks on the screen instead of 5 and 5. The idle GPU was the effect, not the cause.

### Index lists kept between frames [console]

Fld_B3_OutSide at half the resolution (log/rs, `WWHD_RES_SCALE_AT`): 27.4 fps instead of 27.2, so the GPU was not its limit. The
main thread's 16.6 ms and the render thread's 20.7 ms add up to the frame's 37 ms: the game waits in GX2DrawDone until the render
thread has done everything. The render thread converted 479 index lists with 781,000 indices every frame (byte order, quads),
11.5 us each, from data that never changes. Converted lists now stay in the block of the kept vertices under the same
rule (`draw.cpp`, `index_list`; `WWHD_DK_KEEP_INDICES=0` turns it off alone, `WWHD_DK_KEEP_VERTICES=2` checks every use).

- Checked (log/idx/a): Theater, PaintPlant, OutSide, 450 uses a frame: no list changed without a signal. Not checked in a battle yet.
- Speed, handheld, stock clocks, standing still, same program, on, off, off, on:

| | on | off |
|---|---|---|
| Fld_B3_OutSide | 30.0, 30.0 fps | 27.1, 27.0 fps |
| Fld_KP_PaintPlant | 27.4, 27.0 fps | 25.7, 25.3 fps |
| Fld_V1_Theater | 26.9, 26.9 fps | 26.9, 27.0 fps |
| Fld_VB_OtakaraPort | 30.0, 30.0 fps | 30.0, 30.0 fps |

Correction: earlier entries count OutSide among the maps the GPU limits. It was the main and the render thread one after the other.

### A battle with every use checked, fifteen more maps, and the off-TV card [console]

- log/tour3/bat.log, `WWHD_DK_KEEP_VERTICES=2`: a whole battle, two cards, won. No vertex range and no index list changed without a signal.
  Between the last pose and the map the screen is black for under a second; that is the game's cut.
- log/tour3, build 9c9dffc, handheld, stock clocks, standing still, 35 s a map. All load, no crash, no GPU error:

| fps | Maps (main thread ms, GPU ms) |
|---|---|
| 30.0 | Fld_KP_ConveyorRoom (16, 23), Fld_BB_Dockyard (10, 24), Fld_Y1_DepthPipe (16, 29), Fld_KP_KillerHangar (20, 28), Fld_V1_BigFlower (23, 33), Fld_O1_DigSite (23, 31), Fld_O3_TruckArea (17, 28), Fld_G3_LabOutside (10, 26), Fld_TN_ArtGallery (7, 22), Fld_V3_UzuPort (20, 24), Fld_G1_SadKinopio (11, 25), Fld_O4_VipRoom (11, 23), Fld_R4_LateralRock (18, 21) |
| 28.3 | Fld_Y2_Pitfall (32, 35), a scene |
| 25.1 | Fld_V1_MainSpace (22, 38) |

- **The TV's "off-TV mode" card in the window: caused by the `map` test command, not by the renderer.** It was in the first picture of
  Fld_TN_ArtGallery, and once at Fld_KP_PaintPlant in log/tour1. A test-only watcher (not kept) read six pixels of the GamePad copy and
  of its source every frame (log/card):
  - The game draws the TV's card into the GamePad's buffer F4000800 after that buffer was copied to the GamePad. The next frame normally
    draws over it.
  - The `map` command changes the map without the game's black wipe. No scene is drawn while it loads, so the card is copied: 73 to
    114 frames in nearly every load of the run (cw2.log). The two earlier pictures were taken in such a load.
  - Two loads through a real door (gallery to hall and back, door.log): black with the game's loading sign, the card never shown.
  - Left: one frame with the card at a quarter of its brightness in the game's own load after the title. It is the same with
    `WWHD_DK_WAITING_COPIES=0` (swap1.log), so the exchange of images is not its cause. Not compared with a Wii U or Cemu.

### The lit material, taken apart, and cheaper cube lookups [console]

log/floor, handheld, stock clocks, the same three maps. 388CDB1123AE786B was replaced in the shader cache for a measurement
(`sub.py` in `local/session_tools`), so its share of the Theater's frame is known now:

| Theater | GPU ms of this shader | fps |
|---|---|---|
| as it was | 18.4 | 26.9 |
| without its shadow lookups (wrong picture) | 15.3 | 29.5 |
| nearly empty (wrong picture) | 5 to 7.5 | 30.0 |
| cube lookup by direction | 17.6 | 27.6 |
| the same, and the tint, saturation and blend constants taken as 1 | 17.3 | 27.8 |

- **Cube lookups (kept).** The R600 turns a direction into a face and a place on it, and Cemu's text turns them back into a direction for
  the texture unit. The two together are the direction divided by its largest part, which a cube lookup ignores (`cubecheck.py`:
  2.2 million directions, largest difference 0.00001 texel). `cube_directions` (`glsl_convert.cpp`) now passes the direction itself, only
  where it can follow every step between the two: 99 of 100 pixel shaders with such a lookup. The lit material: 661 to 605 instructions.
  Test: `runtime/tools/cube_direction_test.cpp`. `WWHD_DK_SHADER_REWRITE=2` is the form before. The change is not bit for bit the
  old arithmetic; the pictures are the same by eye.
- **Constants (not kept).** In the Theater the tint, saturation and blend constants are 1 in 97 to 100 % of the material's triangles
  (`ufs.py` reads them from `WWHD_DK_TRACE_DRAWS=1`). A second program for that case would save 0.4 ms: not worth a choice at every draw.
- **Correction: Fld_V1_MainSpace is not limited by this shader.** It stays at 25.5 fps with the nearly empty one. Its limit was a stop in the middle of the
  frame, next entry.
- The shader cache was built again from the console's present list: 1399 shaders (1168 before), so none is left to compile at the
  first start. Forest entrance and CraneArea 30.0 fps, Theater 27.6, Fld_KP_PaintPlant about 26.9, pictures right.

### A stop in the middle of the frame: Fld_V1_MainSpace at 30 [console]

A probe in the GX2 calls (not kept) showed the frame's order. The game calls the list of the frame before at the very start, computes, and
waits in GX2DrawDone at the end (02384B58). So the game's thread and the render thread do run side by side; earlier entries that add
their times up are wrong about the reason. In MainSpace there was one more GX2DrawDone, 9 ms into the frame, that took 15 ms.

It is at 023826C4 (f_02382680). GX2 calls made outside the frame's own lists are recorded into a side list. That list has a single buffer, so
the game calls it and waits until it was used. In MainSpace it holds two GX2Invalidate of constant blocks (53948628, 1B0 bytes and 53DE7D40,
C0 bytes) in every frame. A side list of invalidates only now goes into the queue as copies, in the same place, and the wait is left out;
any other list waits as before (`copy_invalidates`, gx2_core.cpp). `WWHD_SIDE_LIST_WAIT=1` brings the wait back.

Same program, handheld, stock clocks, standing still (log/floor/w1, w0):

| | with the wait | without |
|---|---|---|
| Fld_V1_MainSpace | 25.2 fps | 30.0 fps |
| Fld_Y2_Pitfall | 29.4 fps | 29.6 fps |
| Fld_B3_OutSide | 30.0 fps | 30.0 fps |

Pictures right. Not checked with it: battles, menus, saving and loading.

### Hidden draws, second try: the Theater at 30 [console]

212 of the 354 draws of the lit material show no pixel in Fld_V1_Theater and cost 5.4 of 36 ms (`WWHD_DK_GPU_DRAWS=2`). The first try
counted all 600 depth draws and was slower. `hidden_draws.cpp` now counts only the objects that were hidden when they were counted last, and
every 16th of the others in turn. The 11 floor tiles with the depth function "always" that come between the depth pass and the
color pass are the ones the depth pass has drawn already, in another order and with another shader; they no longer end the counting.

- Check mode (`WWHD_DK_HIDDEN_DRAWS=2`: everything is drawn, and samples of draws that would have been skipped are counted): 0 samples lost in
  Theater, MainSpace, PaintPlant, OutSide and the forest, also while Mario walks to and fro in Theater, OutSide and the forest (log/hidden, c2, c3,
  mv). In the Theater 197 draws a frame are found hidden.
- Same program, handheld, stock clocks, standing still (h1, h0):

| | on | off |
|---|---|---|
| Fld_V1_Theater | 30.0 fps, GPU 33.5 ms | 27.6 fps, 35.9 ms |
| Fld_V1_MainSpace | 30.0 fps, GPU 33.2 ms | 30.0 fps, 33.2 ms |

Two turns of a battle in check mode (batc): 0 lost, 30.0 fps, pictures right. On by default. `=0` turns it off. Not checked with it: bosses,
cut scenes, saving and loading.

### First docked run [console]

log/dock/dock1.log, GPU 768 MHz, internal picture 1280x720 as handheld, four maps behind the title's letters (the remote control could not press A in
the dock): forest 30.0 fps (GPU 18 ms), MainSpace 30.0 (30), Theater 30.0 (31), PaintPlant 27.4 (33; main thread 34 ms). The console was
undocked in the end while the game ran: it went on with the handheld profile. PaintPlant is held back by the game's own code, in the dock too.

### Functions with a jump table were left in the slow form [console]

A profile of the slow frames (log/prof, limit 36 ms, 894 frames of Fld_KP_PaintPlant and 117 of Fld_Y2_Pitfall): 20 of 37 ms go into the game's own drawing
code (f_023845F8), 8.7 ms into its animation, spread over some hundred functions. One stood out: the script interpreter f_020A1188, 0.9 ms in PaintPlant and
2.0 ms in Pitfall by itself. It was still generated with every register in memory, and so were all 62 functions with a jump table that also
call others: `PPC_IJUMP`, the jump after the table, was missing in the list of allowed helpers (`_NL_ALLOWED`, `tools/recomp/leaflocal.py`), so the pass
gave them up. With it they get their registers in locals like the rest. Only files with such functions changed.

New program against the old one, one run each, same session, handheld, stock clocks (log/switch):

| | new | old |
|---|---|---|
| Fld_KP_PaintPlant | 27.1 fps, main thread 33.7 ms | 26.6 fps, 34.5 ms |
| Fld_Y2_Pitfall | 29.7 fps, main thread 30.7 ms | 28.5 fps, 31.7 ms |

Checked: both scenes with their talk, the forest with talk and walking, pictures right. Not checked: a battle, saving and loading, and the checking
form of the generated code (`win/recomp.ps1 -Check`).

Correction: PaintPlant is not limited by the GPU. Its depth pass takes 2.2 ms in some samples and 20 in others: the GPU waits there for the
render thread's commands, and that waiting counts as busy.

What is left of our own code in PaintPlant's 37 ms: the game's mutexes 2.1 ms (the table look-up alone 0.7), recording GX2 commands about 2.3 ms, waiting
for the game's helper thread on core 0 1.9 ms. The game's qsort (f_0274A5EC with f_02364078) takes 1.8 ms.


### Title toggle icon, Gameplay menu toggles, card paint stick-down fix, and WWHD menu cleanup [Ryujinx]

Commits `12cdb24` through `d1fb3a3`, rebuilt with `win/recomp.ps1` (`build/gen10`) and `win/nx_build.ps1`, checked in Ryujinx (`log/parta_test`, `log/parta_test2`):

- **Title-screen TV/GamePad toggle icon (`12cdb24`)**: hooked `0243F9DC` (skip `IconTvDrc` setup) and `@0243FF48` / `@0243FF68` (bypass touch and Minus toggle handlers) in single-screen mode, following Project-Lumen-Etherion (`tools/build_pmcs.py`, MPL-2.0). Verified in `log/parta_test/title.png` [Ryujinx].
- **Gameplay tab toggles (`7bf83a0`)**: moved Automatic card flick, Hold B to skip talk, Partner cards work on bosses, and No boss one-shots into toggleable Gameplay tab options (default on). Verified in `log/parta_test/menu_gameplay.png` and log [Ryujinx].
- **Hold B to skip talk**: verified in `log/parta_test/talk0.png` -> `talk_b.png` [Ryujinx].
- **Wind Waker HD options cleanup (`e468713`)**: removed options tied to Wind Waker HD heuristics/addresses from the Switch settings menu (Bloom, Distance blur, Shadow quality, Ambient occlusion, Experimental 60 fps interpolation in `overlay_switch.cpp`, and Menu sounds via `ext::Features::menu_sounds = false` in `extensions.h` / `overlay.cpp`). Picture and Controls tabs verified in `log/parta_test` [Ryujinx]; Audio tab not screenshotted yet [not measured].
- **Battle card paint + Left Stick Down (`1b7461f`)**: `@0219CF60` (`f_0219CCDC`) and `@0219E5CC` (`f_0219E264`) mask `0x00400000` (Left Stick Down) out of the cancel check so pushing or snapping the stick down does not wipe card paint (B and D-Pad Down still cancel). Not yet verified in a battle with cards because `parta_test`/`parta_test2` ran on a fresh new game with an empty deck [not measured]; test next with `data00.bin.forest`.
- **Cutscene skip on `+` (`9347c8c`, `d1fb3a3`)**: added a Gameplay tab toggle and `+` hook for `f_022B5AB4`, but in `log/parta_test2/after_plus.png` pressing `+` during the opening Port Prisma dialogue still opened the game menu instead of skipping. Deferred per owner's instruction.
- Not yet run: the checking build (`win/recomp.ps1 -Check -Out gen10c`) and any console run [not measured].


### Cutscene skip removed, first four CPU cuts, and stock-clock console A/B [console]

Commits `638f880` through `cdeff08`, rebuilt with `win/recomp.ps1` and `win/nx_build.ps1`, deployed to the console and measured in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_ab_stock/on.log` vs `off.log`):

- Removed the cutscene skip option (`638f880`) per owner's request. Owner confirmed card paint + Left Stick Down (`1b7461f`) works on console (`wwhd_2026-12-28_17-59-45 (1).log`, 30.0 fps). Title-screen `IconTvDrc` removal (`12cdb24`) also verified on console (`log/perf_ab1/on_start.jpg`).
- Implemented four CPU cuts:
  - `fc28f11` / `cdeff08`: native `std::sort` hook on `f_0274A5EC` (`qsort`) for draw-list comparator `f_02364078` (`WWHD_NATIVE_QSORT`).
  - `97502d0`: `OSMutex` direct `ObjTable` slot hint in guest word `+0x28` (`WWHD_MUTEX_HINT`).
  - `9fb4fd1`: `local-exec` TLS for `t_my_rec` and inline `copy_words` in `gx2::emit` (always on).
  - `afbcdc7`: single-pass Switch fast path for small writes (`n <= 16`) in `gx2::apply_regs` (`WWHD_FAST_APPLY_REGS`).
- Same-NRO console A/B (`on.log`: all three switches ON; `off.log`: all three OFF; `9fb4fd1` active in both):

| Map | ON (fps / main ms / GPU busy) | OFF (fps / main ms / GPU busy) |
|---|---|---|
| Fld_KP_PaintPlant | 26.9 fps / 32.3 ms / 35.0 ms | 27.1 fps / 32.6 ms / 34.5 ms |
| Fld_Y2_Pitfall | 28.8 fps / 30.1 ms / 34.2 ms | 29.0 fps / 30.5 ms / 34.4 ms |
| Fld_V1_Theater | 30.0 fps / 21.1 ms / 32.6 ms | 30.0 fps / 21.6 ms / 33.3 ms |
| Fld_V1_MainSpace | 30.0 fps / 22.2 ms / 33.1 ms | 30.0 fps / 22.6 ms / 33.3 ms |

- Observations: main-thread time dropped from 33.7 ms (previous build) to 32.6 ms (OFF, with `9fb4fd1`) and 32.3 ms (ON) in PaintPlant, and Theater GPU busy improved by 0.7 ms (33.3 → 32.6 ms). However, ON was ~0.2 fps slower than OFF in PaintPlant and Pitfall. Next step: isolate the three switches individually on console and specialize the sub-comparator(s) behind `tbl[ta << 2]` inside `hook_0274A5EC` so same-type comparisons stop bouncing through `ppc_dispatch`.


### Reverted `apply_regs` fast path and specialized draw-list `qsort` sub-comparators [console]

Commits `8481ec3` and `05e5385`, tested on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_qsort2/on.log` vs `off.log`):

- **Reverted `WWHD_FAST_APPLY_REGS` (`8481ec3`)**: removing the `same_words` early-out had slowed the Switch render thread by ~10 ms/s (`729–738` vs `718–728 ms/s`).
- **Specialized all four draw-list sub-comparators (`05e5385`)**: inlined `f_023748C4`, `f_02374950`, `f_023BD2C0`, and `f_022FF8A4` over a packed 16-byte key array in `hook_0274A5EC` (`runtime/src/cs_gameplay.cpp`), eliminating `ppc_dispatch` callbacks and `0x78`-stride pointer chasing during `std::sort`. Zero unknown sub-comparators appeared in either map.
- Same-NRO stock-clock console A/B (`on.log`: `WWHD_NATIVE_QSORT=1`, `WWHD_MUTEX_HINT=1`; `off.log`: both `=0`):

| Map | ON (fps / main CPU / render thread / GPU busy) | OFF (fps / main CPU / render thread / GPU busy) |
|---|---|---|
| Fld_KP_PaintPlant | 27.0 fps / 89.0% / 720 ms/s / 35.7 ms | 27.2 fps / 92.0% / 705 ms/s / 34.7 ms |
| Fld_Y2_Pitfall | 29.4 fps / 87.0% / 689 ms/s / 34.4 ms | 29.8 fps / 90.0% / 675 ms/s / 33.8 ms |

- Result: main-thread CPU dropped by **3.0 percentage points** (~1.0–1.1 ms/frame) on both PaintPlant and Pitfall. FPS is now limited by the render thread (`675–720 ms/s`), which starves the GPU depth pass (stretching a ~2.2 ms GPU depth pass to 6–12 ms). Next step: cut render-thread CPU (`draw_impl`, `apply_regs`, `prepare_stage`, `pack_uniforms_cached`, `gx2::execute`) and remaining main-thread TLS / `gx2::emit` overhead.


### `local-exec` TLS, `apply_reg_pairs`, and inline texture compare: Fld_Y2_Pitfall reaches 30.0 fps [console]

Commits `9be3225`, `6e53a03`, and `3fee6b5`, tested on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_rt1/on.log` vs `off.log`):

- **`3fee6b5` (`local-exec` TLS + `start_render_thread` guard)** + inline `copy_words` in `apply_regs` + inline word compare in `texture_entry_hit`: active in both ON and OFF runs.
- **`9be3225` (`WWHD_FAST_REG_PAIRS`)** + **`6e53a03` (`WWHD_DK_TEX_TABLE_4K`)**: toggled ON vs OFF.

| Map | ON (`pairs+tex4k=1`) | OFF (`pairs+tex4k=0`) |
|---|---|---|
| Fld_KP_PaintPlant | 27.40 fps / main 90% / rt 700 ms/s / GPU 34.8 ms | **27.80 fps** (peak 28.2) / main 90% / rt 718 ms/s / GPU 35.4 ms |
| Fld_Y2_Pitfall | 29.85 fps / main 88% / rt 668 ms/s / GPU 33.3 ms | **29.95 fps** (10 s swaps **30.0**) / main 88% / rt 668 ms/s / GPU 32.8 ms |

- Result: `Fld_Y2_Pitfall` now holds **30.0 fps** at stock clocks and `Fld_KP_PaintPlant` jumped from 27.0 to **27.8 fps** (+0.8 fps). Expanding `textureTable` from 1024 (80 KiB) to 4096 entries (320 KiB) saved 18 ms/s on the render thread but displaced 240 KiB of the shared 2 MiB Tegra X1 L2 cache, slowing core 1 by ~0.4 ms/frame. Reverted the table size back to 1024 while keeping the zero-footprint inline `texture_entry_hit` word compare and `apply_reg_pairs`.


### Batched GX2 shader/target emits, `ExpHeap` `emplace_hint`, and UBO `apply_regs`: PaintPlant reaches 28.0 fps [console]

Commits `704f28f`, `e7fe8e6`, and `3edeafb`, measured on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_batch1/run.log`):

- **`704f28f`**: batched `GX2SetVertexShader`, `GX2SetPixelShader`, `GX2SetColorBuffer`, `GX2SetDepthBuffer`, and `GX2SetFetchShader` directly into `OP_SET_REG_PAIRS`/`set_regs` without the 3 KiB `ShaderBindRegs` stack buffer.
- **`e7fe8e6`**: deduplicated `ExpHeap::index_page` calls on same-page blocks and used `emplace_hint` in `ExpHeap::take`.
- **`3edeafb`**: added a Switch direct-copy fast path for shader-irrelevant UBO registers in `gx2::apply_regs`.
- Results vs `perf_rt2/on.log`:
  - `Fld_KP_PaintPlant`: `27.7 → 28.0 fps` (peak **28.6 fps**), main CPU `90.0% → 88.0%`, recorded GX2 calls `54,579 → 52,370/frame`.
  - `Fld_Y2_Pitfall`: `29.9–30.0 fps`, main CPU `87.5% → 85.0%`, recorded GX2 calls `48,593 → 45,962/frame`.


### Wired `apply_reg_pairs` into `gx2::execute`, direct-record `set_regs`, and `gx2_state.cpp` batching: Pitfall locked 30.0 fps, PaintPlant 28.1–28.2 fps [console]

Commits `aa8b90a` and `fc0391f` (after reverting `f9f57fe` in `dff529e` because extending 25+ PPC locals across HLE calls hurt A57 register allocation and regressed PaintPlant from 28.0 to 27.3 fps), measured on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_gx2fast/run.log`):

- **`aa8b90a`**: wired `apply_reg_pairs` into the `!rprof::enabled()` hot loop in `gx2::execute()` (previously only called in `execute_op`) and added a direct-record fast path in `gx2::set_regs` to eliminate the stack double-copy on all recorded register writes.
- **`fc0391f`**: batched multi-register emits in `GX2SetViewport`, `GX2SetScissor`, `GX2SetBlendConstantColor`/`Reg`, `GX2SetAlphaTest`/`Reg`, `GX2SetStencilMask`, and `GX2SetPolygonOffset`/`Reg`.
- Results vs `perf_batch1/run.log`:
  - `Fld_Y2_Pitfall`: **locked 30.00 fps** across all six 5 s and four 10 s windows, render thread `683 → 673 ms/s`, recorded GX2 calls `45,962 → 40,501/frame`.
  - `Fld_KP_PaintPlant`: `28.0 → 28.1–28.2 fps` (peak **28.6 fps**), render thread `726 → 710 ms/s`, GPU busy `36.9 → 35.1 ms`, recorded GX2 calls `52,370 → 46,727/frame`.


### `AX frame` early emulated-core release: PaintPlant reaches 28.4–28.7 fps (peak 29.0) [console]

Commit `69d6317`, measured on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_ax/on.log`):

- `[sched]` showed `AX frame` holding emulated core 0 (`p-1`) for 22–23% of wall time while blocking `gfx::dr::Manager(0)` (`c0 p16`) for 9–11% (~3.5 ms/frame), which in turn stalled the main thread on core 1.
- Releasing the emulated core in `ax.cpp` before host-side mixing (`merge_tv`/`merge_drc`/`final_mix_input`/`final_mix_lr`/`audio::push`) raised `Fld_KP_PaintPlant` from `28.1` to **28.4 fps** median (`28.4–28.7` 10 s swaps, peaking **29.0 fps**).
- `AX frame` still holds emulated core 0 for 20% wall time during its callbacks because `set_service_core(0)` is hardcoded for Wind Waker HD; in Color Splash, `nw::snd::SoundThread`/`TaskThread` live on emulated core 2.


### `AX frame` on Color Splash's audio core (core 2): PaintPlant reaches 28.9 fps (peak 29.1) [console]

Commit `27a12ff`, measured on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_ax2/on.log`):

- Color Splash calls `AXInit` on emulated core 2 (`[ax] initialized, 96 voices (init core 2, service core 2)`), where `nw::snd::SoundThread`/`TaskThread` live. Running `AX frame` on the initializing core instead of Wind Waker HD's hardcoded core 0 matches real Wii U hardware and eliminated `gfx::dr::Manager(0)`'s emulated core-0 wait (**8–11% → 0%**).
- `Fld_KP_PaintPlant`: `28.4–28.9 fps` 10 s swaps (peaking **29.1 fps**), main CPU dropped **90.0% → 88.0%** (`85–89%`, ~30.5 ms/frame).


### Flat `ExpHeap::blocks` hash table and `pack_uniforms_cached` hoisting [console]

Commits `05465b7` and `f4bfe84`, measured on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_exp_uf/on.log`):

- **`05465b7`**: replaced `ExpHeap::blocks` `std::unordered_map` with a flat open-addressing hash table (zero node malloc/free per guest allocation) and cached the last-used `ExpHeap*` in `coreinit_mem.cpp`.
- **`f4bfe84`**: hoisted `aoNoise`, cached the UBO base pointer across consecutive ops, and inlined the 16-byte dirty bit mark in `pack_uniforms_cached`.
- `Fld_KP_PaintPlant`: main CPU dropped from `88.0%` to **87.0%** (`~30.8 ms/frame`), `28.1–28.4 fps` (106 of 140 frames in 30–37 ms, 34 in 37–45 ms). Because active main-thread CPU is now ~30.8 ms/frame while total frame time is ~35.5 ms, ~4.7 ms/frame is main-thread wait; measuring with `WWHD_SYNC_STATS=1` next.


### `OP_CALL` immediate staging publish + `apply_regs` resource fast paths: `Fld_KP_PaintPlant` reaches locked 30.00 fps [console]

Commit `43ed0a5`, measured on the console in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_opcall/on.log` vs `log/perf_sync_pp/sync.log`):

- `WWHD_SYNC_STATS=1` (`log/perf_sync_pp/sync.log`) revealed that `GX2DrawDone` was waiting **3.6–4.6 ms/frame** (median `3.96 ms`) on `Fld_KP_PaintPlant` even though active main-thread CPU was already down to `~30.8 ms/frame` and render-thread CPU was `~25.3 ms/frame`. The cause: `enqueue(OP_CALL)` did not flush `t_stage`, so the 1,500-draw scene display list sat in the staging buffer until enough subsequent staged words accumulated.
- Publishing `t_stage` immediately on `OP_CALL` and adding Switch direct fast paths for texture (7 words), sampler (3 words), and vertex attribute (7 words) blocks in `gx2::apply_regs` (`43ed0a5`):
  - `GX2DrawDone` wait: **`3.96 ms → 0.22 ms`** (every 5 s window).
  - `Fld_KP_PaintPlant`: **`27.85 fps → locked 30.00 fps`** (`30.0, 30.0, 30.0, 30.0, 30.0, 30.0` across all six 5 s windows; `30.0, 30.0, 30.0` across all steady-state 10 s windows).
- All four heaviest measured maps (`Fld_KP_PaintPlant`, `Fld_Y2_Pitfall`, `Fld_V1_Theater`, `Fld_V1_MainSpace`) now hold locked **30.0 fps** handheld at stock clocks. Next: verify 30.0 fps while moving across all four maps on the console.


### 4-map stock-clock 30.00 fps verification [console]

Verified NRO `43ed0a5` in handheld at stock clocks (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`, `log/perf_move30/move.log`, `pp_move.log`, `paintplant_move.jpg`):

| Map | 5 s fps | 10 s swaps/s | Main CPU | Render thread | GPU busy |
|---|---|---|---|---|---|
| `Fld_KP_PaintPlant` | **30.0** × 7 | **30.0** × 3 | 93–94% | 724–761 ms/s | 30.1–33.5 ms |
| `Fld_Y2_Pitfall` (moving) | **30.0** × 4 | **30.0** × 2 | 84.0% | 644 ms/s | 32.2 ms |
| `Fld_V1_Theater` (moving) | **30.0** × 5 | **30.0** × 2 | 63.5% | 726 ms/s | 33.4 ms |
| `Fld_V1_MainSpace` (moving) | **30.0** × 12 | **30.0** × 7 | 66.0% | 642 ms/s | 33.4 ms |

- Pictures verified clean (`paintplant_move.jpg`); note `Fld_KP_PaintPlant` opened Huey's first-visit dialogue box during stick input, so post-dialogue walking in PaintPlant is not yet separately measured. `Fld_Y2_Pitfall`, `Fld_V1_Theater`, and `Fld_V1_MainSpace` all held locked **30.00 fps** while actively moving.
- Console closed cleanly to HOME and `local/ini_a.ini` restored. Still pending: checking build (`win/recomp.ps1 -Check -Out gen10c`) in Ryujinx.


### Verification (`gen10c`, PaintPlant walking, hidden-draws check) and WWHD cleanup [console] / [Ryujinx]

- **`Fld_KP_PaintPlant` post-dialogue walking (`log/verify_pp_walk/walk.log`, `pp_walk1.jpg`, `pp_walk2.jpg`) [console]**: dismissed Huey's first-visit dialogue and walked Mario along the conveyor belt and onto the lower platform at handheld stock clocks (`CPU 1020 / GPU 384 / mem 1331 MHz`). Every window held **locked 30.0 fps** (`1231`–`781` draws/frame, `audio gaps 0 ms`, `deko3d messages 0`).
- **`WWHD_DK_HIDDEN_DRAWS=2` check mode (`log/verify_hidden_check/hidden.log`) [console]**: ran across boot, Port Prisma, `Fld_KP_PaintPlant` (including `+` game menu and `MINUS` settings menu), `Fld_V1_Theater` (`229` depth draws counted, `198` hidden), and `Fld_G1_ForestEntrance`. All 33 windows reported **`0 samples lost (check mode)`**.
- **Checking build (`win/recomp.ps1 -Check -Out gen10c`, `build/check.nro`, `log/verify_check/` & `log/verify_check2/`) [Ryujinx]**: ran through title, settings tabs, world map, and gameplay with zero `ppc_keep_failed`, CR check, or nonleaf failures. Audio tab screenshot (`log/verify_check2/tab_about.png`) confirms "Menu sounds" is removed.
- **WWHD leftovers and log rename (`d313767`, `8f9e256`) [console]**:
  - Renamed Switch session logs from `logs/wwhd_YYYY-MM-DD_HH-MM-SS.log` to `logs/colorsplash_YYYY-MM-DD_HH-MM-SS.log` (fallback `colorsplash.log`, crash ELF hint `colorsplash-nx.elf`, `wwhd_debug.py` `SESSION_LOG` updated), silenced the 7 Wind Waker HD `kModVariables` boot warnings, removed `Outset's grass` from `[dk] zcull`, updated `report_header.cpp` (`Paper Mario: Color Splash`), and cleaned `overlay_dk.cpp` / `overlay.cpp` backend names (`d313767`).
  - Removed all remaining SwitchWakerHD / Wind Waker / Outset / Link / Tingle / Picto Box / `wwhd.nro` strings across `overlay_switch.cpp` and all 6 languages in `ui_text_switch.cpp` (`8f9e256`).
  - Deployed `8f9e256` to the Switch console and verified (`log/verify_cleanup/clean.log`): created `logs/colorsplash_2026-12-29_04-40-19.log` cleanly with zero WWHD warnings or `wwhd` log names, closed cleanly to HOME, and restored `local/ini_a.ini`.


### Offline shader cache refresh, cross-platform player-side builder (with FFmpeg), and final release console test [console]

- **Offline shader cache refresh**: fetched updated `shadercache_gl.bin` (4.92 MB) from the Switch console, merged with previous console and Ryujinx caches (`tools/switch/merge_shadercache.py` -> `1,553` sources, `2,230` translations, +154 shaders), and built `local/shadercache_dksh.bin` (`6,444,209` bytes, `1553/1553` compiled, `0` failures, `uamId aa918d806b511996`).
- **Player-side builder for Windows, macOS, and Linux with FFmpeg (`d2352a0`, `9a5b153`, `0767d3f`)**:
  - Added `tools/toolchain/` (`dkp.py`, `fetch.py`, `make_lock.py`, `lock.json`) pinning `devkitA64 r29.2` + `zig 0.16.0` + **`switch-ffmpeg 7.1-5` + `switch-dav1d 1.5.0-1`** across `win-x64`, `osx-arm64`, `osx-x64`, `linux-x64`, and `linux-arm64`.
  - Updated `tools/switch/build_switch.py` (Color Splash defaults, `-DWWHD_MOVIES=ON`, `--no-movies`, `--gen`, `--out`, space-free `%TEMP%` junction on Windows / `/tmp` symlink on macOS & Linux) and added `tools/switch/build_colorsplash.py` + `builder/{build-windows.bat,build-macos.command,build-linux.sh,README.md}`.
  - Ran `builder\build-windows.bat` end-to-end on Windows (no Docker, no MSYS2, no system devkitPro): built `build/sd_release/switch/colorsplash-nx/colorsplash-nx.nro` (`56,380,203` bytes, SHA-256 `20fb8a772d2a5d2ce9578380af50d082cebb26185aaa5d16c601cb21425dafc0`, `WWHD_MOVIES=ON`) and copied the refreshed `shadercache_dksh.bin`.
- **Final release console testing (handheld stock clocks `CPU 1020 / GPU 384 / mem 1331 MHz`) [console]**:
  - **5-map tour (`log/final_release_tour/tour.log`)**: visited and moved across Port Prisma (`30.0` × 8), `Fld_KP_PaintPlant` (`29.8–30.0` × 6), `Fld_Y2_Pitfall` (`30.0` × 5), `Fld_V1_Theater` (`30.0` × 6), and `Fld_V1_MainSpace` + settings overlay (`settings.jpg`). Loaded `1,553` DKSH in `185 ms`, **0 runtime shader compiles**, **0 ms audio gaps in gameplay**, **0 deko3d messages**, all 6 screenshots clean.
  - **Forest Goomba battle (`log/final_release_battle3/battle3.log`)**: 3-Goomba battle with 6 cards (`battle_hand.jpg`, `battle_attack.jpg`, `battle_turn2.jpg`), verifying card selection, painting, auto-flick, keep-cards, battle info, enemy hits, and turn 2: **locked 30.0 fps** across all 8 battle windows (`659–763` draws/frame, GPU busy `27.7–30.1 ms`), **0 runtime shader compiles**, **0 ms audio gaps**, **0 deko3d messages**.
  - Console closed cleanly to HOME with `local/ini_a.ini` restored. macOS and Linux launchers are ready in `builder/` (`[not measured]` on macOS/Linux hosts). Local `main` only (never pushed).


### Copyright cleanliness check, zero-dependency builder, and gameplay edge-case tests [console]

- **Copyright cleanliness audit (`37fb6fb`, `tools/check_copyright.py`)**: removed 17 unused upstream Wind Waker HD `.wwstate` files from `tools/switch/perf_states/`, tightened `.gitignore` (`*.wwstate`, `*.wux`, `*.wud`, `*.wua`, `*.sav`, `*.key`), and ran `tools/check_copyright.py` across all `2,750` Git-tracked files — **PASS: 0 copyrighted game files, cryptographic keys, save states, shader caches, or decompiled code found**.
- **Zero-dependency player-side builder (`f29cc03`)**: updated `builder/build-windows.bat`, `builder/build-macos.command`, and `builder/build-linux.sh` to auto-download and SHA-256-verify standalone Python `3.14.7` (`astral-sh/python-build-standalone`, `20260929`) and install `cmake`, `ninja`, `pillow`, and `pycryptodome` in isolated mode. Players now need **only their own Wii U game files** (and internet once). Tested end-to-end on Windows (`52 s`, byte-identical NRO SHA-256 `20fb8a772d2a5d2ce9578380af50d082cebb26185aaa5d16c601cb21425dafc0`).
- **Gameplay edge cases on Switch (handheld stock clocks `CPU 1020 / GPU 384 / mem 1331 MHz`) [console]**:
  - **3x battle speed + damage numbers + 3x guard scaling + keep-cards + `WWHD_DK_HIDDEN_DRAWS=2` (`log/edge_battle_3x/edge3x.log`)**: 3-Goomba forest battle verified `battle speed 3x`, `CS_DAMAGE_NUMBERS on` (`18` dmg KO), 3x guard (`1500.0 ticks at 3x`, reduced hit to `1` dmg), `CS_KEEP_CARDS on` (`PNL_LINE_JUMP_100` kept), **`0 samples lost (check mode)`** across all 27 windows, locked **30.0 fps**, 0 shader compiles, 0 audio gaps.
  - **Morton boss battle at 2x speed + Hold-B talk skip + `WWHD_DK_HIDDEN_DRAWS=2` (`log/edge_boss_morton3/morton3.log`)**: `Fld_RB_TowerTop` doorway into Morton boss battle verified `CS_TALK_SKIP on`, `battle speed 2x`, `CS_BATTLE_INFO on` (`full HP 150` Morton, `full HP 12` Shy Guys, `PNL_HAMMER` `23-33`), **`0 samples lost (check mode)`** across all 31 windows, locked **30.0 fps**, 0 shader compiles, 0 audio gaps.
  - Console closed cleanly to HOME with `local/ini_a.ini` restored. Local `main` only (never pushed).


### Issue #4: `+` left levels that were not cleared

- The game's byte `[0x100B5EEC] + 0x60` means "this course is cleared" (`IsCourseCleared()`, `0253CF54`). The Wii U game switches the GamePad's World Map button (mask `0x100` of Mario's buttons) off in a level that is not cleared (`022B2028`), and its check `022B2734` asks for the byte again. v1.0.1's hook `@022B3830` tested the byte the wrong way round: `+` left uncleared levels, and did nothing in cleared ones.
- The hook now gives `+` to `022B2734` as a press of that button, unless the button is switched off (also by the scripts' `DisableMapEscape`). No hook address changed, so the game code does not have to be recompiled.
- Tested on the PC only: `cs_controls.cpp` linked with the game's recompiled check functions and a made-up game state, 7 cases. The old file fails 3 of them, the new one none. Not built as an `.nro` yet, not run in Ryujinx or on the console [not measured].
- To do: `+` in Port Prisma (is the town "cleared"?), in a cleared level and in an uncleared one. `build/gen10` does not have the hooks of v1.0.1 (`022B3830`, `021EF380`); build with `win/nx_build.ps1 -Gen gen`, or run `win/recomp.ps1` first.


### After issue #4: three more differences from the Wii U (2027-01-01) [Ryujinx]

- **The first fix of #4 (`5f600f4`) was wrong in practice:** the game's check `023226DC` also wants bit `0x80` of Mario's `+0x97C`, the pose after a tap with the pen, which a button never causes. `108e425` gives the check both, for `+` and for short `-`, and asks the masks first: Mario `+0xD18 +0x14` (buttons off in this frame; `0x80` menu, `0x100` world map, `0x1E0` in a talk), `+0xC96` / `+0xC97` (`DisableMenu`). Before, short `-` opened the menu in a talk and where 16 maps' scripts forbid it. Checked: Port Prisma before and after walking, `Fld_RB_TowerTop` not cleared (`+` refused, `-` opens), a talk and `DisableMenu` (both refused), and 11 cases against the recompiled check functions on the PC (log/iss4a, iss4b).
- **`lzma920` was not implemented (`de9e9a5`):** the 14 `content/ink/*.7z` paint animations never unpacked. All 14 unpack byte for byte like Python's `lzma`; streams and splashes appear in `Fld_KP_KillerHangar` and `Fld_KP_PaintPlant` (log/ink_old against ink_new, ink_pp). The Crimson Tower's ship scene, the paint wave and the last boss were not played. Cemu does not show these animations either, so it is no reference for them.
- **Black paint was white (`a46194d`):** draws wrote infinity. The thin-film paint shaders need 0 * inf = 0 (`WWHD_STRICT_MUL=1` as the proof); now on for pixel shaders with the constant 4560.0, 5 of 288. `kTransVersion` is 6. In `Fld_KP_KillerHangar` 46,177 white pixels before, 0 after, as in Cemu (log/ink_fix, ink_cemu).
- **Before a release:** build `shadercache_dksh.bin` again (the 5 shaders changed), run the checking form with v1.0.1's hooks, and measure the GPU time on the console in `Fld_KP_PaintPlant` and `Fld_V1_MainSpace` [not measured].
- **Open:** the game's reverb (`AXFXReverbHiExp*`, `snduser2`) is not implemented: maps that use it have no echo. `cf.bin` with "Basic + Touch" is turned into "Basic + Buttons" at every load, so that choice does not last.

### Every level loaded once, and the real Switch (2027-01-01) [Ryujinx] [console]

- **268 levels:** 266 load and give control to Mario, or start their scene or battle, in Ryujinx (log/sweep1 with a picture of each of 197, log/leak2 for the rest). `Fld_V1_Theater` ended Ryujinx, and `Fld_Y2_Pitfall`, next in the list, was not reached; both ran on the console in the tour of 2026-12-29. Every level is entered with `map`, so as not cleared and out of the story's order: this is a test of loading, not of playing through.
- **`Fld_V1_Theater` (open):** after 70 other levels in one run with the 100 % save, its script called an actor method (`02517774` to `02261B68`) with no actor: a read near guest address 0. The command was `Hide` of a character that does not exist.
- **Memory:** the run with a full-size picture for each level had no memory left after 134 levels. Without pictures a new level costs about 0.2 MiB, a level seen before nearly nothing (8 levels five times, 71 once); the image heap grows in 64 MiB steps to its limit of 384 MiB. So no leak that matters, and 524 MiB were still free at the end.
- **The checking form with the hooks of v1.0.1** (`gen10c`) ran through the 197 levels with no failure.
- **Console, handheld, stock clocks (log/console_iss4):** in the uncleared `Fld_RB_TowerTop` `+` does nothing, short `-` opens the menu and B closes it. The opening movie has the right colours at 30 fps in six pictures. 30.0 fps and GPU 22 to 33 ms in `Fld_TN_RedArea`, `Fld_RB_TowerTop`, `Fld_KP_KillerHangar`, `Fld_KP_PaintPlant` and `Fld_V1_MainSpace`, 17 to 29 fps only in the 5 seconds of a level change. The ink animations unpack. 4 shaders were compiled on the console (2.6 s): the shader cache has to be built again before a release.
- **Not tested on the console:** the prompt of `+` in Port Prisma and in a cleared level (there is no save on it; passed in Ryujinx).
- **Open, picture:** the far island of `Fld_B2_EnemySpace` has black and green blocks. Not compared with Cemu yet.

### Release v1.0.2, and what is left to test (2027-01-01)

Testing was stopped for the release, on the owner's word. v1.0.2 has the eight commits up to `16e0b87`. To do later:

- **Island in `Fld_B2_EnemySpace` [Ryujinx]:** wrong at every visit, also right after the start; the same island is right in `Fld_B2_PrivateBeach`. The black parts are a checkerboard of texture tiles, in the island and in the shadow behind the cloud. Next: `local/seq.py` with `local/s3.txt` (a late picture and `dump`), once more with `WWHD_DK_FAST_DETILE=0`, then Cemu.
- **`Fld_V1_Theater` with the 100 % save [Ryujinx]:** ends the game at every visit, with a new game it runs (also on the console). The levels' link table has `Fld_V1_Theater_A` for the time after the water is clean, so a finished game should never come to the plain one; probably a fault of `map`, not proven. Next: `local/s4.txt` puts the level's flags back first.
- **Reverb and chorus:** on the local branch `reverb-untested`. The game only ever started `AXFXReverbHiExp` and `AXFXChorusExp`. Its own test passes; it was never built for the Switch or heard, and the tail's fine structure is a model, not the Wii U's.
- **Not built as the normal `.nro`:** the last two code commits (`aa6215a`, `b3e257d`). `aa6215a` ran in the checking build; `b3e257d` changes only when the builder makes the shader cache again. The release's builder was not run from start to end.
- **Console:** `+` in Port Prisma and in a cleared level.

### The open problems, the game's own list of story events, and the shaders of first use (2027-01-01) [Ryujinx]

- **Island in `Fld_B2_EnemySpace` (`0b30766`):** mip level 1 of a swizzled texture was read at `mipAddr` itself, 256 bytes off for a texture with a swizzle. Now level 1 uses the same address rule as the other levels. 195 of 13,455 level textures in 69 levels have a swizzle and mip levels. Only the island was compared by picture (log/isl4 before, log/isl6 after).
- **`Fld_V1_Theater` is not a bug of the port:** the script hides a character that the finished story has removed, because `map` enters the plain level instead of `Fld_V1_Theater_A`. With the level's flags put back (log/th2), or set by `event` from a new game (log/ev0), it loads and its scenes run.
- **Echo and chorus (`9c1ec4d`):** `AXFXReverbHiExp` and `AXFXChorusExp` with the game's values. The unit test reaches 60 dB in the set time. About 7 us for each instance and 3 ms of sound on a PC, nothing while it is silent. Not listened to; not measured on the console.
- **The game has its developers' list of story events** (`content/data/fld/data_evt_evtList.elf.lz`, 781 usable, set up by `EventListSetup`, `0248728C`). The debug server's `event NAME` (`836c2cc`) uses it. Start from a new game: a finished save sets later flags as well and gives crashes that no player can have.
- **Rare crash while a level loads (`3e1fad7`):** once in about 120 events, in `Y4R_BattleAgainstWarders`, second try without it (log/ev1_r1). `0211B634` waits for the files that a file depends on and marks each (`+0xA6`) through its handle. The handle's slot had a newer generation (2, the handle 1), so the lookup gave 0 and the mark went to address 0xA6. The Wii U's code has no check either. The hook writes the mark to the file itself then, which has it already. The crash was not provoked again, so the cure is shown by reading, not by a test.
- **Shaders of first use (`d2454eb`):** the template had 1,184 recorded shaders. The sweeps recorded 2,203; 914 of them were not in v1.0.2's cache, also not among the guessed ones. Three battles with thing cards (bone, cork, dryer), no local caches: 77 shaders compiled while playing and 20,102 draws skipped with v1.0.2's cache (log/sc_old), 0 and 0 with the new one (log/sc_new). The new cache has 4,028 shaders, 17.7 MiB (15.2 before). Its effect on loading time and memory was not measured on the console.
- **A test trap:** Ryujinx' folder had a cache of 2026-12-27 with a quarter of the release's shaders. Copy `build/shadercache_dksh.bin` there, and move the local caches away, before judging missing objects.
- **Another trap:** `shader_manifest.py distill` hangs when PowerShell pipes its output (`2>&1 |`); with the output in files it takes 50 seconds.
- **Thing cards:** all 27 used once in a battle, no crash, pictures right when loaded (log/tt1, log/tt2).
- **The event sweep, whole list of 301 chosen events:** 298 ran to Mario under control, a talk, a scene or a battle (log/ev1, ev2, ev3; the last 127 with the final build and the new shaders). The rest, and why none of them is a fault of the port:
  - `R2Y_GetRedPenkiStar`, `R2F_KenjaReturn1` and at times `Y1F_PanelEventEnd`, `*Y4R_BattleAgainstWarders` end in GAME OVER and the title: the test puts Mario at the list's position before the ground is there, and he falls out of the level (log/star). Without the move they run. Falling out of bounds is Game Over on the Wii U as well (MarioWiki, glitches of Color Splash).
  - `Y4R_ArrivedAtCafeWithKinopio` crashes at every try: a `std::string` from address 0. The list enters `Fld_Y4_DesertPrison` by `Bero_N01`, which the level does not have; the game's link table knows only `Dokan_01A`, `Dokan_01B`, `Dokan_02A` and `Bero_S01`. The same entrance without the event crashes too, the event without the entrance does not (log/c1, c2).
- **The checking form with the new hook** (`gen10c`, `build/check.nro`) ran 56 events without a violation, then stopped in three events of `Y4` at "callee-saved f31 changed across a call in 021E3590". A false alarm: the caller uses only the first half of f31 (`f31_0`), and the callee `021DFA54` saves that half as a double. The second half is a left-over double, which `stfs` rounds. `PPC_KEEP_F` compares both halves. Not changed.
- **Not tested:** the 480 other events of the list, everything of this entry on the console, two scenes without a Wii U picture to compare (`TOP_RedAreaWaterDemo_GateOpen`: white gate; `YBB_YBBossFirstContact`: turquoise paper around the arena).

### The fixes on the real Switch, and the whole Builder from a `.wua` (2027-01-02) [console]

- **Handheld, stock clocks (log/console_v103):** 30.0 fps in `Fld_TN_RedArea`, `Fld_B2_EnemySpace`, `Fld_KP_ConveyorRoom` and `Fld_G3_BackRoad`. The far island has no black blocks. The Bone card shows the bone, its background and the Chain Chomp at once (27 to 30 fps in the pictures). The whole run compiled 2 shaders and skipped 22 draws.
- **Shader cache:** 4,028 shaders load in 341 ms (3,316 took 285 ms) and leave 1,139 MiB of heap free (1,144 before).
- **Echo:** `Fld_KP_ConveyorRoom` starts two reverbs. The "AX frame" thread takes 17 to 22 % of core 2, 16 to 19 % in the run of 2027-01-01 without echo. Nobody has listened to it yet.
- **The Builder from start to end:** the Windows package of `4724573`, unpacked in an empty folder with a space in its name, with only the `.wua`: Python, toolchain, recompilation, build, shaders and SD folder in 29.5 minutes, exit 0. All 8,181 game files equal the extracted dump (SHA-1), the shader cache equals the tested one, the `.nro` differs in 51 bytes. Its `.nro` runs on the console (log/console_builder): `Fld_G1_ForestEntrance` and `Fld_TN_PortArea` at 30.0 fps, no shader compiled, no draw skipped.
- **Not tested:** the Builder's window (the command line was used), its macOS and Linux versions, `.wux`/`.wud`; the prompt of `+` in Port Prisma and in a cleared level: the opening's scene was running, where `+` is rightly ignored, and the console has no save.

### Project-Lumen-Etherion v1.0.2 to v1.5.0 and its open issues, against this port (2027-01-02) [Ryujinx]

This port started from v1.0.1. What later versions have, and what became of it here:

| Lumen | Here |
|---|---|
| White haze above 1x | Had it: at 1.5x the query of the sun counted 518,400 pixels instead of 230,400, and the top of the picture was 14 to 18 levels brighter. The count is divided by the scale squared now (`7749cbe`); the difference to 1x is 0.1 (log/hz10, hz15, hz15c). |
| Buttons in Prisma Cardware and the museum | Were missing: A, X and Y did nothing there. Own code after Lumen's addresses (`cs_cards.cpp`). Two cards sold for 150 coins, one card given to the museum (log/shp). |
| No `+` menu in cutscenes | Since v1.0.2 here. |
| Save states, Restart button, RecompLauncher, NVIDIA and Linux fixes, 240 Hz | Not taken: parts of the PC and Android versions. A save state is the whole guest memory, about 1 GB. |
| Title screen's GLSL error | Lumen's own regression. |
| Shader decompiler's two changes | Tried, no effect on the haze, more GPU work and a new shader cache: reverted. |

The four open issues of 2027-01-02:

- **#13, no controls at "Too many cards! Drop one!":** had it. The script `as_item` opens the menu to choose (`024177B0`, menu `+0x26`) while the level is in state 11, and the pointer waited for states 29 and 30. B is refused in this mode, so only the finger or the right stick's click helped. The pointer now looks at `+0x25` to `+0x27` as well; the question "trash this card?" (`+0x438` of the page of cards) gets the buttons. Tested with 99 cards and the menu opened by the same function from a test line, not by squeezing a thing (log/dis): drag with the stick, hold A and Up, No, Yes, and the level goes on.
- **#11, the menu stays shut after a cutscene:** not seen. Lumen asks that no talk handle is left and that all of Mario's action flags are 0; this port asks only the game's own masks. `local/menusweep.py` presses short `-` after the scene: 54 story events in 41 levels, Morton's scene and the anchor ship among them, open the menu (log/mnu to mnu4). Seven others did not within the time: five were still in a scene, with all of Mario's buttons off, and two were back at the title after a fall out of the level. The green Toad's scene after the fall of the bridge was not reached, a battle came first.
- **#12 and #10:** the launcher on Linux and the frame rate of the monitor. Not here.

The manual's green button in the menu (`?`) does nothing and does no harm: the Wii U's manual is not in the game's files.

The checking form with the seven new hooks (`gen10c`, `build/check.nro`) ran buying, selling and the museum's list without a violation (log/chk); giving a card was only done in the normal form. On the console only the run below.

A test trap: story events can save. The ending and `B3H_Dining_AfterOutSide` leave a save on the world map, and the next start waits there for a level that never comes.

**Console, handheld, stock clocks, v1.0.4's code (log/console_v104) [console]:** selling in `Fld_TN_Shop` with buttons (two cards on the counter, one taken back, one sold, 5000 to 5003 coins) and a card trashed from the menu with A, Up and the question by D-pad and A. 30 fps in all pictures. Not run there: the museum, the menu opened at 99 cards, a resolution above 1x.

### The menu's `?` page without the GamePad (2027-01-02) [Ryujinx]

`Graphics/UI/Fld/Manual.bfres` is a background with the GamePad painted in, and lines and labels as separate pieces. `cs_help_page.cpp` changes the file in memory before the page is made from it (`@0262FF9C`): the GamePad is removed from the game's own background, whose pattern repeats every 146 pixels, and the port's own drawing (`tools/make_help_page.py`) goes in its place. No picture of the game is in the repository. It takes 50 to 140 ms each time the menu is opened in Ryujinx.

What the tests found (log/help):

- The file object has the loaded FRES at `+0x27C`.
- The green book stayed away only the first time: the page's animations `In` and `Out1` carry its height as well (`0x7BBC`, `0x7DE0`).
- "World Map" was black, for the old lighter strip: its material gets the other labels' colour.
- The pieces' textures repeat at their edges. A line that touches the edge shows as a faint line on the other side, so the drawing keeps a margin.

The checking form with the new hook opened the page twice without a violation (log/chk).

Seen: handheld and docked, English, German and Russian, the page opened three times in a row, the settings dialog from it, a press on the book's old place (nothing happens). The World Map label was switched on by writing the game's flag, not by standing in a cleared level. Not seen: the page before the hint and the cut-out are learned, docking while the game runs, the console.

### Seven features of Paint Splash (2027-01-02) [Ryujinx]

Paint Splash (MPL-2.0) is a port for PC and other systems of the same game. Its addresses are the USA version's; the European ones are in `hooks.txt`. Its `bla import.X` replaces an instruction, so most of our sites stand one instruction later.

- **Faster battle card menu:** measured frames in which cards and panels move, off and on: start of the turn 112 and 54, cards away 17 and 6, panel away 17 and 6, after "Done Painting" 29 and 11, next turn 54 and 26. Paint Splash makes whole game steps without a picture. Here that made it slower (4001 to 4858 ms), because a step costs as much as it saves. Instead the turn (`02173098`) and the interface (`02185B8C`) are updated three times in a frame, the battle's clock runs at three times the speed, and so do the interface's seven layouts (track `+0x68` is the speed of an animation). Each of the three alone helps only some of the waits.
- **Piles:** choosing, B, painting, attacking, Y to sort, 51 and 48 equal cards, and the count going down over three turns.
- **Card upgrades:** in the shop a painted Jump for a plain one (question, No, Yes, 3 coins), and an equal card is refused. In the forest a Big Hammer from a block took the place of a Hammer. `0x100B5F44` stays set after a battle; the battle's own flag is `[0x100B5F40]+0x15`.
- **Red bonus room:** three cards made for the same place by the debug command `item` were put at 0, 4.5 and -4.5. Not seen with cards won in the room.
- **Instant text:** the scene at the fountain, battle talk and questions.
- **Shuffled cards:** the number is in two flags that the game never reads. 42 was still 42 after saving, a restart with the option off and another number, and loading.
- **Title:** A during the brown picture goes to the finished title; "Press A" and the demo after it come as before.

Not tested: Battle Spin, Kamek and a battle that ends with piles; the same number in Paint Splash itself.

The checking form with the new hooks (`gen10c`, `build/check.nro`) ran the title, the fountain scene, a battle turn with piles, the shop's trade, the red bonus room and level loads without a violation (log/chk). A card picked up in a level with a full deck was only seen in the normal form.

Two traps: `peek` in the first ten seconds after the start ends the game in Ryujinx, because the game's memory is not there yet. Cards given by `card` during a battle go into the hand and are gone after it.

**Console, handheld, stock clocks (log/console_shortcuts) [console]:** two runs in German.

- The first A during the brown title gave the finished title within a second, the second one started the game.
- Cards and panels moved for 53 frames at the start of a turn, 6 and 6 when a card is chosen and painted, 11 after "Done Painting" and 25 at the next turn. With the option switched off in the menu during the battle: 16, 17, 28 and 54. The game held 30.0 fps in the battle, so the next turn comes 1.0 s earlier. The start of a turn with the option off was not measured there (112 in Ryujinx).
- Piles of 4 and 4 cards, then 3, then 2. The shop's text was there 0.3 s after A, and its trade with 99 cards went from 500 to 483 coins (+3, -20).
- Number 42 filled 6 places, as in Ryujinx.

Not run there: an upgrade picked up in a level, the red bonus room, the shuffled cards after a save. A timed `CS_AT` counts frames, and loading has fewer of them: commands for second 86 came about 15 s late.

### Choosing the enemy to attack (2027-01-02) [Ryujinx]

Each card that is put down has a target number (interface `+0x74 + 0x3C * i`), which `02188130` counts up. `0213A364` finds the target of an attack (`+0x128`, `0x98` bytes each, number at `+0x8C`) with that number. It is used for the mark while the cards are chosen and for the attack itself, so `cs_target.cpp` changes the answer there. A card keeps the handles of its enemy, not the number: the numbers move up when an enemy falls.

The game marks the enemy only when another card is selected. The card page's `+0x2C34` holds the item it was done for; -1 there makes the game do it again after the stick was pushed.

Seen against three Goombas: the mark to the second and third, around the end and back; a hammer on the third, a jump on the second; a card taken back with B; two cards, the left Goomba falls to the first and the second still hits the right one; an "x2" jump whose enemy has fallen goes on to the others by the game's own count; a card without a target (Roy) ignores the stick. Flowers and other cards for all enemies mark and hit all, as before. The checking form ran a battle with the new hooks without a violation (log/chk).

Not tested: bosses with several parts, the menu's touch-only battle controls, the console (it did not answer on the network).
