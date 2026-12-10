# HEIST — Top-Down Stealth & Heist Engine in C11

A deterministic 2D tactical heist simulation built from scratch in **C11** and **Raylib**, inspired by *Payday*, *Monaco*, and *GTA V Heist Planning*.

## Key Engineering Highlights

- **Strict Architectural Decoupling (`core/` vs `ui/`):** All simulation state, grid physics, raycasted line-of-sight, guard finite-state machines, and deterministic replay logs live in pure C11 (`src/core/`) with zero graphics dependencies.
- **Fixed-Timestep Simulation & Deterministic Replay:** Runs at a locked `60 Hz` (`FIXED_DT = 1/60s`) with input command logging (`ReplayLog`), allowing full post-heist deterministic playback (`[P]`).
- **Pre-Heist Blueprint Planning:** Players choose between **Ghost Stealth** and **Coordinated Assault** approaches as well as dual insertion points (**West Alley** vs **South Duct**), dynamically altering security parameters and spawn topology.
- **Multi-Specialist Squad & Acoustic Stealth:**
  - **1. Mastermind (Infiltrator):** Silent melee takedowns (`[Q]`) against unarmored guards.
  - **2. Hacker:** Electromagnetic Pulse (`[Q]`) disabling security cameras and laser grids, plus accelerated server firewall breaching.
  - **3. Breacher:** Thermal vault drill (`[Q]`) emitting acoustic ripples that draw nearby patrols.
  - **4. Ghost Logistics:** Acoustic distraction decoys ([F]) and heavy loot transport without speed penalties.

  - **Squad Follow / Hold ([X]):** Toggle whether teammates follow the active operator or hold position.
  
  - **Offshore Progression & Black Market ([T]):** Spend earned offshore cash on permanent squad upgrades (plasma drill speed, extended EMP battery, extra decoys, silent boots) and toggle agent skins ([C]).

  -**Zero-Asset Procedural Audio & Dynamic FX:** Real-time 16-bit PCM music synthesis shifting between stealth and lockdown intensity, layered SFX, additive 2D lighting halos, screen shake, and a 256-particle system.

## Controls

| Key | Action |
| :--- | :--- |
| `1` / `2` / `3`/ `4` or `TAB` | Switch active specialist |
| `W A S D` / `Arrows` | Move specialist / Select insertion in Blueprint |
| `E` | Open/close doors / Hack or Collect objectives |
| `Q` | Use specialist role ability (Takedown / EMP / Thermal Drill) |
| `F` | Throw acoustic distraction decoy |
| `X` | Toggle squad follow / hold |
| `SPACE` | Tactical pause |
| `P` | Watch deterministic replay |
| `N` | Advance to next heist (Federal Reserve) after victory |
| `R` | Reset to Blueprint planning |
| `M` | Return to main menu |
| `T` | Open Offshore Market & Specialists (from main menu) |
| `F11` | Toggle fullscreen |

## Build & Run

```bash
make test   # Compile and run headless deterministic unit tests
make run    # Compile and launch the game