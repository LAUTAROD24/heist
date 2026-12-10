# Tactical Heist 2D — Top-Down Stealth & Heist Engine in C11

A deterministic 2D tactical heist simulation built from scratch in **C11** and **Raylib**, inspired by *Payday*, *Monaco*, and *GTA V Heist Planning*.

## Key Engineering Highlights

- **Strict Architectural Decoupling (`core/` vs `ui/`):** All simulation state, grid physics, raycasted line-of-sight, guard finite-state machines, and deterministic replay logs live in pure C11 (`src/core/`) with zero graphics dependencies.
- **Fixed-Timestep Simulation & Deterministic Replay:** Runs at a locked `60 Hz` (`FIXED_DT = 1/60s`) with input command logging (`ReplayLog`), allowing full post-heist deterministic playback (`[P]`).
- **Pre-Heist Blueprint Planning:** Players choose between **Ghost Stealth** and **Coordinated Assault** approaches as well as dual insertion points (**West Alley** vs **South Duct**), dynamically altering security parameters and spawn topology.
- **Multi-Specialist Squad & Acoustic Stealth:**
  - **1. Mastermind (Infiltrator):** Silent melee takedowns (`[Q]`) against unarmored guards.
  - **2. Hacker:** Electromagnetic Pulse (`[Q]`) disabling security cameras and laser grids, plus accelerated server firewall breaching.
  - **3. Breacher:** Thermal vault drill (`[Q]`) emitting acoustic ripples that draw nearby patrols.
  - **Acoustic Decoys (`[F]`):** Sound propagation waves that lure patrolling guards away from chokepoints.
- **Zero-Asset Procedural Audio:** Synthesizes 16-bit PCM waveforms in memory at startup for EMP pulses, thermal drills, alarms, and pickups.

## Controls

| Key | Action |
| :--- | :--- |
| `1` / `2` / `3` or `TAB` | Switch active specialist |
| `W A S D` / `Arrows` | Move specialist / Select insertion in Blueprint |
| `E` | Open/close doors / Collect vault loot |
| `Q` | Use specialist role ability (Takedown / EMP / Thermal Drill) |
| `F` | Throw acoustic distraction decoy |
| `SPACE` | Tactical pause |
| `P` | Watch deterministic replay |
| `N` | Advance to next heist (Federal Reserve) after victory |
| `R` | Reset to Blueprint planning |
| `F11` | Toggle fullscreen |

## Build & Run

```bash
make test   # Compile and run headless deterministic unit tests
make run    # Compile and launch the game