# Fahrenheit on goodluckOS (work in progress)

An experiment to run *Fahrenheit* (*Indigo Prophecy*, 2005) on a very small handheld: the GA36-MB / R36S clones with an Allwinner A33 (four Cortex-A7 cores, Mali-400 GPU, 512 MB of RAM) running [goodluckOS](https://github.com/CodeZombie/goodluckOS).

**There is nothing to play here yet.** This repository holds the first step, a rendering benchmark, and the notes on how it was made. The first playable chapter is being worked on.

**No game files are included, and none will be.** The models, textures, sounds and scripts belong to their owners. Everything here was done with a legally bought copy.

| | |
|---|---|
| ![Diner](screenshots/diner.png) | ![Diner with people](screenshots/diner-people.png) |
| ![Snowy park](screenshots/park.png) | ![Apartment](screenshots/apartment.png) |

*Benchmark scenes drawn by the new renderer. These pictures come from an emulator, not from the console's screen.*

## The question

Can this hardware draw the game's real rooms, with animated people in them, at a playable speed? The benchmark walks through six original locations with eight animated characters and measures each one.

## Results on the console

Measured on a GA36-MB at 640×480 with the open source `lima` driver, before most optimizations. The screen refreshes at about 55 Hz, so 55 is the ceiling.

| Location | Frames per second |
|---|---|
| Diner | 54.4 |
| Snowy park | 55.1 |
| Lucas's apartment | 53.0 |
| Military base | 48.4 |
| Large apartment | 41.3 |
| Apartment with hallway | 35.7 |

So the answer is yes. What made the difference is explained in [docs/rendering.md](docs/rendering.md), and how the game's files were understood is in [docs/process.md](docs/process.md).

## What's in here

- `src/benchmark/`: the benchmark, in C with SDL2 and OpenGL ES 2.0. Comments are in Spanish.
- `docs/`: how it was done.

The benchmark can't be run from this repository alone, because it needs scene files converted from the game. The converter isn't published yet.

## Status

- [x] Read the game's rooms, characters and animations
- [x] Draw them at a playable speed on the console
- [ ] First playable chapter, driven by the game's own scripts (in progress)
- [ ] Converter that works from your own copy of the game

## Credits and license

*Fahrenheit* was created by Quantic Dream. This is an unofficial fan project, not affiliated with or endorsed by Quantic Dream, Aspyr or any other rights holder.

The code is under the [MIT license](LICENSE). The screenshots show the original game's artwork, which is not covered by it.
