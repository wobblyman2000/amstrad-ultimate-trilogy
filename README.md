# Amstrad CPC Ultimate Trilogy (Desktop Linux & MiSTer FPGA)

Three classic 1984–1985 Amstrad CPC games reimagined in standalone **C++17 + SDL2** 32-bit Collector's Editions — with 100% authentic gameplay, 4×-supersampled 32-bit artwork, painterly backdrops, new soundtracks (with toggleable original CPC music), controller hot-plugging, and **60 FPS native ARMv7 builds for MiSTer FPGA**!

## Included Games
1. **[Sorcery Ultra](SorceryUltra/)** *(inspired by The Gang of Five / Virgin Games, 1985)*
   - All 40 authentic rooms, 8 trapped apprentices, 17 items, locked barriers & trapdoors, authentic flight gravity, Fire/Space doors, 9 painterly zone backdrops, animated waterfalls/water/torches/cauldrons, in-game Play Guide, faithful cinematic orchestral + original CPC title music toggle, and low-energy flashing warning.
2. **[Quack-A-Jack Ultimate](QuackAJackUltimate/)** *(inspired by Paul Shirley / AMSOFT, 1984)*
   - Authentic 20×11 shifting-row grid, cracking & tumbling tiles, open chasm cutouts, 6 painterly chasm backdrops, 16 sculpted 3D floor themes, all 16 animated level chasers, 4-frame spinning coins, bubbling cooking pots with steam wisps, cracking danger Terraductile egg, 16-Enemy Animated Bestiary, arcade high-score name entry, and authentic `1–9, 17` level selector.
3. **[Frank 'N' Stein Ultimate](FrankNSteinUltimate/)** *(inspired by P.S.S. Ltd, 1985)*
   - All 50 alternating Build & Chase/Plunger levels, authentic 7-bone full-skeleton assembly & slab reanimation over the bones with Tesla lightning, Gothic stone stairs, fireman's poles, ice slipping + SFX, radioactive slime, springs, jet pads, 3 rotating Gothic lab backdrops, in-game Lab Guide & Bestiary, and Gothic Pipe-Organ + original CPC title music.

---

## Easy MiSTer FPGA Installation (No Compiling Needed!)
Download the ready-to-install MiSTer SD Card `.zip` from the **[Releases](../../releases)** page:
- **All 3 Games Pack**: `AmstradUltimateTrilogy-All3-MiSTer-SD.zip` *(recommended)*
- Or grab any individual game pack: `SorceryUltra-MiSTer-SD.zip`, `QuackAJackUltimate-MiSTer-SD.zip`, `FrankNSteinUltimate-MiSTer-SD.zip`.

**How to install (2 steps):**
1. Extract the `.zip` directly into the root of your MiSTer SD card (`/media/fat/`). It places:
   - Launcher scripts in `/media/fat/Scripts/` (`SorceryUltra.sh`, `QuackAJackUltimate.sh`, `FrankNSteinUltimate.sh`)
   - Game folders & static ARMv7 60 FPS binaries in `/media/fat/games/`
2. On your MiSTer FPGA, open **OSD Menu → Scripts** and select any of the three games!

> **Note:** All MiSTer binaries are statically linked `arm-linux-musleabihf` Cortex-A9 executables with overscan-safe scaling, 1-`memcpy` room/playfield caching for locked 60 FPS, low-latency ALSA audio, and full USB/Bluetooth/SNAC controller support.

### MiSTer Controls Quick Reference
| Game | Move / Fly | Action | In-Game Guide / Bestiary | Music Toggle | Quit to MiSTer |
|---|---|---|---|---|---|
| **Sorcery Ultra** | D-Pad / Stick (Up to hover) | Fire / Space (Doors, Items, Cast) | `Select` / `F2` | `LB` (`L1`) or `M` (Music On/Off); `Y`/`E` on Title (Cinematic/CPC) | `ESC` / `Q` |
| **Quack-A-Jack Ultimate** | D-Pad / Stick | Fire+L/R or `LB`/`RB` (Shift Row) | `Select` / `F2` | `M` (Music On/Off); `Y`/`E` on Title (Ultimate/CPC) | `ESC` / `Q` |
| **Frank 'N' Stein Ultimate** | D-Pad / Stick | Fire / Up (Spring), Down / Fire (Pole) | `Select` / `F2` | `M` (Music On/Off); `Y`/`E` on Title (Organ/CPC) | `ESC` / `Q` |

---

## Building for Desktop Linux (C++17 + SDL2)
Each game builds cleanly with CMake and SDL2 (`libsdl2-dev` / `sdl2`):
```bash
cd SorceryUltra        # or QuackAJackUltimate, or FrankNSteinUltimate
cmake -B build && cmake --build build -j
./run.sh
```
Press **`F11`** to toggle fullscreen/windowed, **`P` / `Start`** to pause, **`Tab` / `Select`** for the in-game guide, and **`M`** to mute.
