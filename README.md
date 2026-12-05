# C/SDL3 Raycaster

Quick implementation of [Lode's Raycaster Tutorial](https://lodev.org/cgtutor/raycasting.html) in C using SDL3. 

## Setup

- Make sure that SDL3 libraries are installed on your computer
- Clone this repository
- Compile it with the `make` command (click [here](https://github.com/matroyer/simple-makefile) to see all of the Makefile's rules)
- Launch the project with `./raycaster`

## How to use

The player moves on the grid, one cell or one quarter turn at a time. This Raycaster uses the following inputs:

- `Up` Move forward
- `Down` Move backward
- `Left` Turn left
- `Right` Turn right
- `Q` / `E` Strafe left / right (`A` / `E` on AZERTY: the keys are read by position)
- `Escape` Close the game

The six buttons at the bottom of the screen move, strafe and turn with a left click.

The player carries the light, so nearby cells are bright and distant ones fade into the dark. The minimap in the top right corner starts hidden and is revealed three cells around the player as they explore.

## Levels

The level is loaded from `levels/level1.txt`. It is a text file: it declares the textures, then the tiles (a character each, a floor with its floor and ceiling textures, or a wall with one texture or one per face), the start cell and facing, and finally the grid, north at the top. The format is described at the top of the file.
