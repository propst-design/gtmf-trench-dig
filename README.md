# Graviteam Tactics: Mius-Front — Live Trench Digging Mod

[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE) ![Status: Early WIP](https://img.shields.io/badge/Status-Early%20WIP-orange.svg)

> [!WARNING]
> **Early Work-in-Progress (WIP):** This mod is in active early development. Expect rough edges, bugs, and frequent changes as features are tested and refined. Please back up any important campaign saves before use and report issues on the [Issues](https://github.com/propst-design/gtmf-trench-dig/issues) page.

Mid-battle **2-Stage Infantry Trench Digging** for **Graviteam Tactics: Mius-Front** — works **standalone in Single-Player** and **automatically syncs deterministically in 2-Player Co-op** when installed alongside [gtmf-coop](https://github.com/propst-design/gtmf-coop)!

Zero vanilla game files are modified.

---

## Features
- **Combat Engineering (`v0.4.0`)**:
  - **Infantry 2-Stage Real Terrain Carving**: Stage 1 hasty foxholes (`type 8`, default `25s`) -> Stage 2 full squad trench (`type 0`, default `+45s`). If a squad cancels or moves after Stage 1, pressing `Alt + D` on that cell resumes Stage 2 deepening directly.
  - **AT / Field Gun / Mortar / MG Emplacements**: Crewed weapons dig their native gun-pit emplacement (`type 1/2/3/7/9`, single-stage, default `120s`).
  - **Armored Vehicle Hull-Down Scrapes**: Tanks, SPGs, and APCs dig native hull-down revetments (`type 4/5/6`, single-stage, default `150s`).
- **Diegetic 3D Tactical UI**: Native antialiased GDI typography in Single-Player, 3D ground-projected entrenchment footprint outlines (parapet bracket / gun-pit horseshoe / hull-down U-berm), facing chevron, distinct progress bars & completion flashes (`FOXHOLES READY`, `TRENCH COMPLETE`, `GUN PIT READY`, `HULL-DOWN READY`), zero-overlap bottom-center active-dig summary pill, and validation toasts.
- **Standalone + Co-op & Plugin Coexistence**:
  - Ships as `winmm.dll` with safe inline hook chaining so it coexists cleanly in Single-Player alongside Universal Plugins such as `gtmf-tactical-qol`.
  - Completely independent in Single-Player with its own lightweight D3D11 overlay, config (`gtmf_trench.ini`), and logs (`gtmf_trench_dig\logs\`).
  - When `gtmf-coop` is also installed, silently attaches to `gtmf_coop_get_plugin_api()` under the hood so digging syncs deterministically in 2-Player Co-op without hook collisions or altering Co-op's UI.

---

## Install (Ready-to-Play Release)
1. Download **`gtmf-trench-dig-v0.4.0.zip`** from the [Releases](../../releases) page (or install via **GTMF Mod Manager**).
2. Extract `winmm.dll` and `gtmf_trench.ini` directly into your **`Graviteam Tactics Mius-Front`** folder (next to `starter_x64.exe`).
3. Launch the game normally from Steam!

## Controls
- **`Alt + D`**: Start (or cancel) trench/emplacement/hull-down digging for your currently selected friendly unit(s) during Battle Phase.
- **`Alt + Shift + D`**: Cancel all active dig jobs across the battlefield.

## Configuration (`gtmf_trench.ini`)
Edit `gtmf_trench.ini` in your game root to toggle the mod or tune dig speed (e.g., Fast `15`/`30`, Standard `25`/`45`, Realistic `45`/`90`):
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

## Logs & Uninstall
- **Logs**: Written to `gtmf_trench_dig\logs\`.
- **Uninstall**: Run `uninstall_trench.bat` or delete `winmm.dll` and `gtmf_trench.ini` from your game folder.

---

## License

This project is open source under the [MIT License](LICENSE). Community mod, not affiliated with Graviteam.
