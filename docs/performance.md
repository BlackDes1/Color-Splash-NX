# Performance (Switch Handheld, Stock Clocks)

All measurements below were recorded on a real Nintendo Switch in **handheld mode at stock clocks** (`CPU 1020 MHz, GPU 384 MHz, memory 1331 MHz`) with the 1,553-shader offline DKSH cache (`[console]`).

| Location / Scenario | FPS (5 s windows) | Draws / frame | Audio gaps | deko3d errors |
| --- | --- | --- | --- | --- |
| Port Prisma (`Fld_TN_PortArea`) | **30.0** × 8 | 594–643 | 0 ms | 0 |
| `Fld_KP_PaintPlant` (post-dialogue walking) | **30.0** (all windows) | 781–1231 | 0 ms | 0 |
| `Fld_Y2_Pitfall` (moving) | **30.0** × 5 | 1908–1928 | 0 ms | 0 |
| `Fld_V1_Theater` (moving) | **30.0** × 6 | 1700–1708 | 0 ms | 0 |
| `Fld_V1_MainSpace` (moving) | **30.0** × 12 | ~1200 | 0 ms | 0 |
| `Fld_G1_ForestEntrance` (3-Goomba battle, 6 cards) | **30.0** × 8 | 659–763 | 0 ms | 0 |
| `Fld_RB_TowerTop` (Morton boss arena & battle) | **30.0** (all steady windows) | 162–427 | 0 ms | 0 |

- **Runtime shader compiles across tested maps & battles:** `0` with offline `shadercache_dksh.bin` (`185 ms` load at startup).
- **Hidden-draw check mode (`WWHD_DK_HIDDEN_DRAWS=2`):** `0 samples lost` across maps, menus, 3x forest battle, and Morton boss battle.
- **Not yet measured on hardware:** Docked mode (`1080p` output), multi-hour sessions.
