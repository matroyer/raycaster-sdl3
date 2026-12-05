# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

A small C implementation of Lode's raycasting tutorial (https://lodev.org/cgtutor/raycasting.html): textured walls, floor and ceiling, rendered in software into a pixel buffer.

The code targets **SDL3**: it includes `<SDL3/SDL.h>` and links `-lSDL3`. It was ported from SDL2, so be careful with SDL2-era examples. In SDL3, functions return `bool` (true means success, not `0`), events are named `SDL_EVENT_*`, and the key is read from `event.key.key`. PNGs are loaded with SDL3's built-in `SDL_LoadPNG`, so SDL3_image is not a dependency.

## Build & run

```sh
make          # builds ./raycaster (gcc, -O2 -W -Wall -Wextra -Werror)
./raycaster
make re       # clean rebuild; also: make clean / make fclean
make debug    # rebuild with AddressSanitizer
```

New `.c` files must be added by hand to `SRC` in the Makefile. `-Werror` is on, so any warning breaks the build. There are no tests and no linter. The `raycaster` binary is gitignored.

Textures are loaded from `pics/` relative to the executable's directory (`SDL_GetBasePath`), not the current directory, so the binary must stay in the repo root next to `pics/`.

## Architecture

- `hds/raycaster.h` is the single shared header. It holds all compile-time configuration as `#define`s: window size, player start position/direction/camera plane, movement and rotation speed, `AMB_LIGHT`, texture size (`TEX_W`/`TEX_H`, 256×256, must be powers of 2, enforced by `_Static_assert`), mipmap count (`MIP_LEVELS`, which must be lowered if the textures get smaller), texture slots (`NB_WALL_TEX`, `FLOOR_TEX`, `CEILING_TEX`, `NB_TEX`), the pixel format (`PIXEL_FORMAT`, XRGB8888) and `SHADE_ONE`. It also defines `shade_pixel` as `static inline`, so the per-pixel loops can inline it. It also defines the two state structs:
  - `t_sdl`: the window and renderer, the streaming screen texture, the `WIN_X * WIN_Y` pixel buffer, and the loaded textures (`textures[NB_TEX][MIP_LEVELS]`). Level `l` of a texture is `(TEX_W >> l) * (TEX_H >> l)` `Uint32`s, and all levels share one allocation owned by `[i][0]`. Slot 0 is unused. Wall textures are stored **column-major** (`x * h + y`) because they are drawn as vertical strips; floor and ceiling textures are row-major.
  - `t_raycaster`: the player state (position, direction, camera plane) plus per-ray scratch values (ray direction, DDA step and side distances, hit side, wall distance, line height, draw range). These ray fields are overwritten for every column.
- `src/main.c` runs the whole loop. Each frame starts with `draw_floor_ceiling`, which casts the floor one horizontal scanline at a time and mirrors each row onto the ceiling, filling every pixel of the buffer. It picks a mip level per row and walks texture coordinates in 16.16 fixed point. Then, for each screen column `x`, it calls these in order: `initial_calc` (ray setup) → `perform_dda` (grid traversal until a wall hit) → `calc_wall_height` → `draw_vert_line` (picks a mip level from the vertical and horizontal texel steps, then samples the wall texture column given by `calc_tex_x`). After all columns it calls `draw_minimap` (see `src/minimap.c`), then `render_frame` (upload the buffer to the screen texture and present; the buffer is not cleared, because `draw_floor_ceiling` overwrites every pixel. Before presenting, it also draws the FPS counter in the top left corner with SDL's built-in debug font (`update_fps` / `draw_fps`, configured by the `FPS_*` defines)) and `handle_events`. Input is handled on discrete `KEYDOWN` events, not held-key polling, so movement is one step per key repeat. Collision (`try_move`) checks `worldMap` on each axis separately and keeps the player `PLAYER_MARGIN` away from walls. `calc_wall_height` clamps the wall distance to at least `MIN_WALL_DIST` so it never divides by zero.
- `src/minimap.c` draws a square minimap into the buffer, in the top right corner, centered on the player and north up (it does not rotate). Minimap rows are map `x` (−x is up) and columns are map `y`, the same layout as the array in `map.c`, which matches the 3D view's handedness. Each cell is drawn with a 16×16 icon from `pics/minimap/` (`wall.png` for walls, `floor.png` for empty cells), alpha-blended (`blend`) over the scene darkened to `MINIMAP_DIM`; cells outside the map are bounds-checked and drawn black. `MINIMAP_CELL` equals `MINIMAP_ICON` so icons are drawn 1:1 and don't shimmer when scrolling. The player is `party_marker.png` (an arrow pointing up), rotated per pixel to the facing direction. Size and colors are the `MINIMAP_*` defines.
- `src/map.c` holds `worldMap`, a 24×24 grid indexed `[x][y]`. `0` is empty, and values `1` to `NB_WALL_TEX` are walls. The outer border must stay solid because DDA has no bounds check.
- `src/texture.c` maps each slot to a PNG in `g_texture_files`, using designated indices: wall values `1` to `NB_WALL_TEX`, then `FLOOR_TEX` and `CEILING_TEX`. At load time it transposes the wall textures and builds the mip chain with a 2×2 box filter. `load_textures` refuses to start if the map contains a value outside `0..NB_WALL_TEX`, if a slot has no file, or if a PNG is not `TEX_W`×`TEX_H`. To add a wall type, add its entry and raise `NB_WALL_TEX`. `load_minimap_icons` loads the minimap icons listed in `g_minimap_files` as ARGB8888 (alpha kept) into the fixed `t_sdl.minimap_icons` arrays, and also refuses to start if one is missing or not `MINIMAP_ICON`×`MINIMAP_ICON`; both loaders share `open_png`.
- `src/color.c` handles shading. `night_factor` gives the distance-based "night" darkening, `min(1, AMB_LIGHT / distance)`, as a fixed-point factor (`SHADE_ONE` = full brightness). `shade_pixel` (in the header) scales a pixel's channels by that factor with integer math. `mip_level` takes a pixel's texel footprint along both texture axes and returns floor(log2(sqrt(u * v))), so the level follows the pixel's area. Walls pass the vertical step and the horizontal step between columns (`wall_footprint_x`); the floor passes the step along a row and the step between rows. `shade_pixel` clamps factors to `SHADE_ONE`, and `SHADE_ONE` must stay at most 256. Walls use the wall distance; the floor and ceiling use the row distance. Walls hit on a y-side (`side == 1`) are drawn at half brightness in `draw_vert_line`.

## Code style

The code uses Epitech-style C: `t_`-prefixed typedefs for `s_`-named structs, `return (value);` with parentheses, a `/* ** file */` header comment, and 2-space indentation with aligned declarations.
