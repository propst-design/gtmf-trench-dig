# Graviteam Tactics: Mius-Front — Live Trench Digging Mod

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)

Mid-battle **2-Stage Infantry Trench Digging** for **Graviteam Tactics: Mius-Front** — works **standalone in Single-Player** and **automatically syncs deterministically in 2-Player Co-op** when installed alongside [gtmf-coop](https://github.com/propst-design/gtmf-coop)!

Zero vanilla game files are modified.

---

## Features
- **2-Stage Real Terrain Carving**:
  - **Stage 1 (Hasty Foxholes — default 25s)**: Infantry squads dig individual foxholes using the engine's native terrain heightmap & trench slot system.
  - **Stage 2 (Full Prepared Trench — default +45s)**: Squads continue deepening and connecting their foxholes into a full squad fighting trench facing their current orientation.
- **Diegetic 3D Tactical UI**: Ground-projected facing chevron, 2-stage segmented progress bar (`DIG 1/2 FOXHOLES` -> `DIG 2/2 TRENCH`), stage completion banners, and validation toasts (detects existing trenches, obstructed cells, or squad moving >11m away).
- **Standalone + Co-op Seamless Compatibility**:
  - Ships as `winmm.dll` (zero collision with `gtmf-coop`'s `dinput8.dll`).
  - When `gtmf-coop` is installed, automatically attaches to `gtmf_coop_get_plugin_api()` for lockstep-synced digging across both players and adds `DIG TRENCH (ALT+D)` + speed presets (`FAST` / `STD` / `REAL`) to the `F6 -> BATTLE` menu.
  - When installed solo, runs cleanly in Single-Player with its own lightweight D3D11 overlay.

---

## Install (Ready-to-Play Release)
1. Download **`gtmf-trench-dig-v0.1.0.zip`** from the [Releases](../../releases) page.
2. Extract `winmm.dll` and `gtmf_trench.ini` directly into your **`Graviteam Tactics Mius-Front`** folder (next to `starter_x64.exe`).
3. Launch the game normally from Steam!

## Controls
- **`Alt + D`**: Start (or cancel) 2-stage trench digging for your currently selected friendly infantry squad(s) during Battle Phase.
- **`F6 -> BATTLE`** *(when `gtmf-coop` is also installed)*: Click `DIG TRENCH (ALT+D)` or switch dig speed presets (`FAST 15/30s`, `STD 25/45s`, `REAL 45/90s`).

## Configuration (`gtmf_trench.ini`)
```ini
[trench]
enabled=1
stage1_sec=25
stage2_sec=45
```

## Building from Source
Requires Visual Studio 2019+ x64 Build Tools (`ml64.exe`, `cl.exe`):
```bat
build.bat
```

## Uninstall
Run `uninstall_trench.bat` or delete `winmm.dll` and `gtmf_trench.ini` from your game folder.

---

## License

This project is open source under the [MIT License](LICENSE). Community mod, not affiliated with Graviteam.
