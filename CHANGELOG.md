# Changelog

## v1.2.0 — Choose Your Target

- **New option "Choose the enemy to attack"** in the Gameplay tab (off at first): while you choose cards, the Right Stick moves the mark to another enemy, and each card attacks the enemy that was marked when you put it down.

## v1.1.0 — New Gameplay Options

- **New options in the Gameplay tab, from [Paint Splash](https://github.com/SomeComputerGuy/paintsplash) by SomeComputerGuy.** All are off until you switch them on, except the title.
  - **Faster battle card menu:** the cards and panels come and go in less than half the time.
  - **Equal battle cards on one pile**, which shows how many there are.
  - **Card upgrades:** with 99 cards, a better card replaces its weaker version. The card shop asks first and pays for the old card.
  - **Instant text:** a page of text appears at once.
  - **Shuffled cards in a new game:** the battle cards in the levels change places by a number. The same number puts them in the same places, and the save keeps it.
  - **A skips the title animation** (on).
- **Cards won in the red bonus room land side by side** instead of on top of each other.
- **The menu's `?` page shows your console instead of the Wii U GamePad:** a handheld in handheld mode, a controller on the TV. The lines end at the Switch's buttons, and the page now also names **`-`** (menu), **`+`** (World Map, where the game allows it) and the right stick (scissors), in all eight languages. The green button of the Wii U's electronic manual, which the game's files do not contain, is gone. After docking or undocking, the picture changes when the menu is opened again.

## v1.0.4 — Bugfix Release

- **Selling at Prisma Cardware and giving cards to the museum work with buttons.** Until now both needed the touchscreen, so they could not be used on a TV. The buttons are in [docs/controls.md](docs/controls.md). From Project-Lumen-Etherion v1.0.2 to v1.5.0.
- **"Too many cards! Drop one!" can be answered without the touchscreen:** with 99 cards, a new card opened the menu, but no pointer appeared, and the menu cannot be left without dropping a card (Project-Lumen-Etherion's issue #13).
- **White haze outdoors at a resolution above 1x:** the game measures how much of the sun is visible in pixels, and a higher resolution counted too many. The default resolution (1x) was not affected. The same fault was fixed in Project-Lumen-Etherion.

## v1.0.3 — Bugfix Release

- **The game's echo and chorus:** the sounds that the Wii U game plays with reverb or chorus now have them. The decay time and levels are the game's own; the fine structure of the echo is a model, not a sample-exact copy.
- **Black blocks in distant textures:** the second mip level of 195 textures in 69 levels was read 256 bytes off. It showed on the far island of `Fld_B2_EnemySpace`.
- **Objects appeared late on first use:** the shader list of the release now has 2,203 recorded shaders instead of 1,184. The missing ones belonged mostly to the thing cards and to story scenes. They had to be compiled while playing, and were invisible until then.
- **A rare crash while a level loads:** the game marks a file that another file depends on, without checking whether it was unloaded in the meantime.

## v1.0.2 — Bugfix Release

- **Fixed a softlock when leaving a level in the middle of its story (#4):** **`+`** now returns to the World Map only where the Wii U game allows it, in levels that are already cleared. v1.0.1 had the condition the wrong way round: it allowed it in levels that were not cleared, and not in cleared ones.
- **The Game Menu no longer opens where the Wii U game forbids it:** short **`-`** is ignored during dialogue and in the scenes whose scripts switch the menu off.
- **Missing paint animations:** the 14 `.7z` files in `content/ink` (Port Prisma's fountain, the paint of the Crimson Tower's ship, the waterfalls, splashes and faucets of Bowser's castle, and an attack of the last boss) were never unpacked, because the console's `lzma920` library was not implemented.
- **White areas on black paint (Bowser's castle):** the paint shaders rely on the Wii U GPU's rule that 0 times infinity is 0. They now use it, and black paint is black.
- **The choice "Basic + Touch" stays:** v1.0.1 changed it back to "Basic + Buttons" at every start. An older options file is now changed once.

Known problems:

- The game's echo (reverb) and chorus effects are not implemented yet: those sounds play without them.
- In the beach level `Fld_B2_EnemySpace` the far island has black blocks in its texture.

## v1.0.1 — Bugfix Release

- **Fixed opening boat cutscene flickering (#1):** `DMAECopyMem` now synchronizes with the render thread before overwriting the ping-pong NV12 video buffers and emits `OP_INVALIDATE` (`CPU_TEXTURE`) so deko3d re-uploads both Y and UV planes cleanly every frame.
- **Added World Map button in levels (#2):** **`+`** now opens the native Return to World Map prompt in levels, **short `-`** opens/closes the Game Menu (without triggering Wii U TV/GamePad switching), and **hold `-` (0.5 s)** opens the Settings Overlay.
- **Fixed touch-only battle control softlock (#3):** Upgraded loaded `cf.bin` touch default (`0 → 1`) and enabled the virtual touch pointer automatically during battle card selection whenever a touch-only battle control mode (`Basic + Touch` or `Advanced + Touch`) is active on a controller.

## v1.0.0 — Initial Release

- Native Nintendo Switch `.nro` port of *Paper Mario: Color Splash* (PAL `CNFP01`, `00050000-1F600B00`) using static PowerPC-to-AArch64 recompilation and native deko3d rendering.
- Locked 30.0 fps handheld at stock clocks (`CPU 1020 MHz / GPU 384 MHz / mem 1331 MHz`) across tested maps and 6-card battles.
- Full TV / no-touchscreen controller support (single-screen mode from boot, Simple + Button Controls from start, automatic card flick, card paint + Left Stick Down fix, right-stick scissors, `+` game menu, controller pointer for menus/shops, right-stick click pointer toggle) with handheld touchscreen always active.
- In-game Settings Overlay (hold `Minus` for 0.5 s) with Gameplay, Picture, Controls, Audio, Language / About, and Dev tabs.
- Native opening-movie playback via pinned devkitPro FFmpeg 7.1-5 (`--no-movies` option available).
- Zero-dependency player-side builders for Windows (x64), macOS (Apple Silicon & Intel), and Linux (x64 & arm64).
- Automated copyright cleanliness check (`tools/check_copyright.py`) verifying zero game files, keys, save states, shader caches, or decompiled code in the repository.
