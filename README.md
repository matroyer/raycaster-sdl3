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

The player moves freely, first person shooter style, and turns with the mouse, which the game captures. This Raycaster uses the following inputs:

- `W` Move forward
- `S` Move backward
- `Shift` Sprint
- `A` / `D` Strafe left / right
- Mouse Turn
- Left click Fire (hold to keep firing)
- `Space` / `E` Use what the player looks at: open or close a door, pull a lever
- `M` / `Tab` Open or close the map (which releases the mouse)
- `Escape` Close the map, or the game

The letter keys are read by position: on AZERTY they are `Z` / `S`, `Q` / `D` and `E`. The player slides along the walls.

The weapon, a pistol, is in hand at the bottom of the view and costs one ammunition per shot; there is nothing to hit yet. The status bar at the bottom shows the score, lives, health, ammunition and keys. Walking onto a medkit, ammo, a treasure or a key picks it up (a medkit or ammo stays where it is when the player is full); a gold or silver door only opens, with `Space` / `E`, for a player holding the key of its color.

Doors slide aside, and can only be walked through once fully open; some only move through a lever or a pressure plate. Plates also open secret walls, teleporters send the player elsewhere in the level, and stairs lead to another level.

The player carries the light, so nearby cells are bright and distant ones fade into the dark. The minimap in the top right corner starts hidden and is revealed three cells around the player as they explore.

The images of the status bar, of the pickups and of the locked doors are placeholders, drawn by `python3 tools/make_placeholders.py` (needs Pillow).

## Levels

The game starts in `levels/level1.txt`, whose stairs lead down to `levels/level2.txt`. A level is a text file: it declares the textures and the sprite images (PNGs with transparency, some of them solid), then the tiles (a character each: a floor with its floor and ceiling textures, a wall with one texture or one per face, a floor with a sprite standing in the middle of the cell, a pickup (medkit, ammo, treasure or key), a door between two walls, locked with a key or not, a lever, a pressure plate, a secret wall, a teleporter or stairs to a cell of another level), the links between the mechanisms and what they drive, the start cell and facing, and finally the grid, north at the top. The format is described at the top of the file.
