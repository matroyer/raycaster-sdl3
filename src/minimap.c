/*
** minimap.c
*/

#include "raycaster.h"

_Static_assert((TEX_W >> (MIP_LEVELS - 1)) == 1 && (TEX_H >> (MIP_LEVELS - 1)) == 1,
               "the minimap needs the last mip level to be 1x1 (the average color)");

/*
** Color of the map at (map_x, map_y). Walls use the average color of their
** texture, which is the 1x1 last mip level. Empty cells darken the scene
** behind them, and anything outside the map is drawn as MINIMAP_OUTSIDE.
** load_textures already checked that every map value has a texture.
*/
static Uint32 minimap_cell_color(t_sdl *sdl, double map_x, double map_y, Uint32 behind)
{
  int         cell_x;
  int         cell_y;
  int         cell;

  cell_x = (int)floor(map_x);
  cell_y = (int)floor(map_y);
  if (cell_x < 0 || cell_x >= mapWidth || cell_y < 0 || cell_y >= mapHeight)
    return (MINIMAP_OUTSIDE);
  cell = worldMap[cell_x][cell_y];
  if (cell == 0)
    return (shade_pixel(behind, MINIMAP_DIM));
  return (sdl->textures[cell][MIP_LEVELS - 1][0]);
}

/*
** The player is a disc at the center of the minimap, with a line showing
** where it looks. Screen up is -x on the map and screen right is +y, so a
** direction (dir_x, dir_y) is drawn as (dir_y, dir_x) in pixels.
*/
static void   draw_minimap_player(t_sdl *sdl, t_raycaster *rc, int left, int top)
{
  int         center_x;
  int         center_y;
  int         px;
  int         py;

  center_x = left + MINIMAP_SIZE / 2;
  center_y = top + MINIMAP_SIZE / 2;
  for (double t = 0; t <= MINIMAP_DIR_LEN * MINIMAP_CELL; t += 0.5)
  {
    px = center_x + (int)lround(rc->player_dir_y * t);
    py = center_y + (int)lround(rc->player_dir_x * t);
    if (px >= left + MINIMAP_BORDER && px < left + MINIMAP_SIZE - MINIMAP_BORDER
        && py >= top + MINIMAP_BORDER && py < top + MINIMAP_SIZE - MINIMAP_BORDER)
      sdl->buffer[py * WIN_X + px] = MINIMAP_PLAYER;
  }
  for (int dy = -MINIMAP_PLAYER_R; dy <= MINIMAP_PLAYER_R; dy++)
    for (int dx = -MINIMAP_PLAYER_R; dx <= MINIMAP_PLAYER_R; dx++)
      if (dx * dx + dy * dy <= MINIMAP_PLAYER_R * MINIMAP_PLAYER_R)
        sdl->buffer[(center_y + dy) * WIN_X + center_x + dx] = MINIMAP_PLAYER;
}

/*
** Draws a MINIMAP_SIZE square minimap in the top right corner, centered on
** the player, with north (-x) up: it scrolls under the player without
** rotating. Each pixel is sampled at its center, MINIMAP_CELL pixels per
** map cell, so the minimap rows and columns follow the layout of map.c.
*/
void          draw_minimap(t_sdl *sdl, t_raycaster *rc)
{
  Uint32      *pixel;
  int         left;
  int         top;
  int         border;
  double      map_x;
  double      map_y;

  left = WIN_X - MINIMAP_MARGIN - MINIMAP_SIZE;
  top = MINIMAP_MARGIN;
  for (int j = 0; j < MINIMAP_SIZE; j++)
  {
    map_x = rc->player_pos_x + (j + 0.5 - MINIMAP_SIZE / 2.0) / MINIMAP_CELL;
    for (int i = 0; i < MINIMAP_SIZE; i++)
    {
      pixel = sdl->buffer + (top + j) * WIN_X + left + i;
      border = (i < MINIMAP_BORDER || i >= MINIMAP_SIZE - MINIMAP_BORDER
                || j < MINIMAP_BORDER || j >= MINIMAP_SIZE - MINIMAP_BORDER);
      if (border)
      {
        *pixel = MINIMAP_FRAME;
        continue;
      }
      map_y = rc->player_pos_y + (i + 0.5 - MINIMAP_SIZE / 2.0) / MINIMAP_CELL;
      *pixel = minimap_cell_color(sdl, map_x, map_y, *pixel);
    }
  }
  draw_minimap_player(sdl, rc, left, top);
}
