/*
** minimap.c
*/

#include "raycaster.h"

// Half side of the box around the center that holds the player icon at any
// angle: at least MINIMAP_ICON * sqrt(2) / 2
#define PLAYER_BOX      ((MINIMAP_ICON * 3 + 3) / 4)

_Static_assert(PLAYER_BOX <= MINIMAP_SIZE / 2 - MINIMAP_BORDER,
               "the rotated player icon does not fit in the minimap");

/*
** Draws the ARGB8888 pixel src over the XRGB8888 pixel dst. The alpha is
** mapped from 0..255 to 0..256, so that 255 copies src exactly. Red and blue
** are blended with a single multiply, as in shade_pixel.
*/
static inline Uint32 blend(Uint32 dst, Uint32 src)
{
  Uint32      a;
  Uint32      rb;
  Uint32      g;

  a = src >> 24;
  a += a >> 7;
  rb = (((src & 0xFF00FF) * a + (dst & 0xFF00FF) * (256 - a)) >> 8) & 0xFF00FF;
  g = (((src & 0x00FF00) * a + (dst & 0x00FF00) * (256 - a)) >> 8) & 0x00FF00;
  return (rb | g);
}

/*
** Color of the map at (map_x, map_y), drawn over the scene pixel behind.
** Outside the map is MINIMAP_OUTSIDE. Inside, the scene is darkened and the
** wall or floor icon is drawn over it, one icon per cell: icon rows follow
** map x and icon columns map y, like the minimap itself.
*/
static Uint32 minimap_cell_color(t_sdl *sdl, double map_x, double map_y, Uint32 behind)
{
  const Uint32 *icon;
  int         cell_x;
  int         cell_y;
  int         u;
  int         v;

  cell_x = (int)floor(map_x);
  cell_y = (int)floor(map_y);
  if (cell_x < 0 || cell_x >= mapWidth || cell_y < 0 || cell_y >= mapHeight)
    return (MINIMAP_OUTSIDE);
  icon = sdl->minimap_icons[worldMap[cell_x][cell_y] == 0 ? MINIMAP_FLOOR : MINIMAP_WALL];
  u = (int)((map_y - cell_y) * MINIMAP_ICON);
  v = (int)((map_x - cell_x) * MINIMAP_ICON);
  if (u >= MINIMAP_ICON)
    u = MINIMAP_ICON - 1;
  if (v >= MINIMAP_ICON)
    v = MINIMAP_ICON - 1;
  return (blend(shade_pixel(behind, MINIMAP_DIM), icon[v * MINIMAP_ICON + u]));
}

/*
** Draws the player icon at the center of the minimap, rotated so that its
** top points where the player looks. Screen up is -x on the map and screen
** right is +y, so the facing direction on screen is f = (dir_y, dir_x) and
** the player's right is r = (-f_y, f_x), which is the camera plane on screen.
** Each pixel is mapped back to the icon: u along r, v along -f.
** dir stays a unit vector, since rotate only rotates it.
*/
static void   draw_minimap_player(t_sdl *sdl, t_raycaster *rc, int left, int top)
{
  const Uint32 *icon;
  Uint32      *pixel;
  double      f_x;
  double      f_y;
  double      o_x;
  double      o_y;
  int         center_x;
  int         center_y;
  int         u;
  int         v;

  icon = sdl->minimap_icons[MINIMAP_PLAYER];
  f_x = rc->player_dir_y;
  f_y = rc->player_dir_x;
  center_x = left + MINIMAP_SIZE / 2;
  center_y = top + MINIMAP_SIZE / 2;
  for (int py = center_y - PLAYER_BOX; py < center_y + PLAYER_BOX; py++)
    for (int px = center_x - PLAYER_BOX; px < center_x + PLAYER_BOX; px++)
    {
      if (px < left + MINIMAP_BORDER || px >= left + MINIMAP_SIZE - MINIMAP_BORDER
          || py < top + MINIMAP_BORDER || py >= top + MINIMAP_SIZE - MINIMAP_BORDER)
        continue;
      o_x = px + 0.5 - center_x;
      o_y = py + 0.5 - center_y;
      u = (int)floor(-o_x * f_y + o_y * f_x + MINIMAP_ICON / 2.0);
      v = (int)floor(-(o_x * f_x + o_y * f_y) + MINIMAP_ICON / 2.0);
      if (u < 0 || u >= MINIMAP_ICON || v < 0 || v >= MINIMAP_ICON)
        continue;
      pixel = sdl->buffer + py * WIN_X + px;
      *pixel = blend(*pixel, icon[v * MINIMAP_ICON + u]);
    }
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
