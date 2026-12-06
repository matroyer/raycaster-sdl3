# C/SDL3 Raycaster

[![CI](https://github.com/matroyer/raycaster-sdl3/actions/workflows/ci.yml/badge.svg)](https://github.com/matroyer/raycaster-sdl3/actions/workflows/ci.yml)

Quick implementation of [Lode's Raycaster Tutorial](https://lodev.org/cgtutor/raycasting.html) in C using SDL3. 

## Setup

- Make sure that SDL3 (3.4 or later) is installed on your computer
- Clone this repository
- Compile it with the `make` command (click [here](https://github.com/matroyer/simple-makefile) to see all of the Makefile's rules)
- Launch the project with `./raycaster`
- Run the tests with `make test`, and build a version with AddressSanitizer with `make debug` (`./raycaster_debug`)

## How to use

The player moves on the grid, one cell or one quarter turn at a time. This Raycaster uses the following inputs:

- `W` / `Up` Move forward
- `S` / `Down` Move backward
- `A` / `D` Strafe left / right
- `Q` / `Left` Turn left
- `E` / `Right` Turn right
- `Space` Open or close the door in front
- `M` / `Tab` Open or close the map
- `Escape` Close the map, or the game

The letter keys are read by position: on AZERTY they are `Z` / `S`, `Q` / `D` and `A` / `E`. A key pressed during a step is played right after it, so holding a key keeps walking. Walking into a wall bumps against it.

The six buttons at the bottom of the screen move, strafe and turn with a left click. A click on the door in front of the player opens or closes it, like `Space`. Doors slide aside, and can only be walked through once fully open.

The player carries the light, so nearby cells are bright and distant ones fade into the dark. The minimap in the top right corner starts hidden and is revealed three cells around the player as they explore.

## Levels

The level is loaded from `levels/level1.txt`. It is a text file: it declares the textures and the sprite images (PNGs with transparency, some of them solid), then the tiles (a character each: a floor with its floor and ceiling textures, a wall with one texture or one per face, a floor with a sprite standing in the middle of the cell, or a door between two walls), the start cell and facing, and finally the grid, north at the top. The format is described at the top of the file.
