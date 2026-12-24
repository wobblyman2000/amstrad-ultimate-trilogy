# Sorcery Ultra — 32-Bit Collector's Edition (Standalone C++17 / SDL2)

A standalone, over-the-top **1280×800 C++17 / SDL2** reimagining of **Sorcery** (The Gang of Five / Virgin Games, 1985), completely separate from `SorceryRemake`.

## Highlights
- **Pure C++17 + Hardware-Accelerated SDL2** (`1280×800` crisp viewport, `VSync` 60 FPS).
- **4 Bespoke Painterly Fantasy Backdrops** (`1280×576`): Gothic Castle Dungeon, Moonlit Stonehenge Sanctuary, Enchanted Ancient Forest, and Twilight Medieval Village & Chateau, plus the **1280×800 Sorcery Ultra Cover Screen**.
- **Cover-Art-Inspired 96×96 Sprites**: Flowing lavender-robed Sorcerer with yellow-and-white striped hat & glowing aqua pom-pom, yellow-hooded Executioner, luminous red-eyed Ghost, sculpted golden-crimson Floating Mask, veined Eyeball, fierce Wild Boar, waving Trapped Apprentices, and polished items, explosions, and rescue stars.
- **Dynamic Additive Lighting & Magic Particles**: Soft glowing halos around the Sorcerer, items, cauldrons, and apprentices, drifting ambient fireflies/stardust, and sparkling flight trails.
- **100% Authentic 1985 Gameplay**: All 40 rooms, 5 random starting rooms + matching poisoned cauldrons, 17 items & counter-weapons, Shooting Star (8-way) & Sack of Spells (4-way), animated Sanctuary pedestals, 15:22 timer, and original Amstrad CPC music & SFX.

## Build & Run
```bash
cd /home/dave/cpp_projects/SorceryUltra
./run.sh
```
Or build manually with CMake:
```bash
cmake -B build && cmake --build build -j
./build/SorceryUltra .
```

## Controls
- **Arrow Keys / WASD / Gamepad D-Pad & Stick**: Fly
- **Space / Enter / Gamepad Fire (`A`/`B`/`X`/`Y`)**: Pick up / Swap / Use Counter-Weapon / Cast Spell
- **F11**: Toggle Fullscreen
- **M**: Mute / Unmute Audio
- **Esc / Q**: Return to Title Screen (or Quit from Title)
