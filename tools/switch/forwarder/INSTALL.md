# HOME-Screen Icon (Forwarder NSP)

A forwarder `.nsp` installs a **Color Splash NX** icon on the Switch HOME menu that launches `sdmc:/switch/colorsplash-nx/colorsplash-nx.nro` directly in full-RAM application mode (without holding `R` over another game to open the Homebrew Menu).

- Built locally with your own console's `prod.keys` (never copied into the repository).
- The NRO **must** remain at `sdmc:/switch/colorsplash-nx/colorsplash-nx.nro` — the forwarder only contains the loader. To update the port, replace the `.nro`; the `.nsp` does not need to be reinstalled unless the icon or title metadata changes.

## Requirements
- Atmosphère with up-to-date sigpatches for your firmware.
- `sdmc:/switch/colorsplash-nx/colorsplash-nx.nro` present on your SD card.

## Install
- **DBI:** copy the `.nsp` to `sdmc:/NSP/`, open DBI → *Browse SD card* → select the `.nsp` → *Install* (or use DBI's MTP responder).
- **Goldleaf:** *Explore SD card* → select the `.nsp` → *Install* → *SD card*.

The `.nsp` file can be deleted from the SD card after installation.
