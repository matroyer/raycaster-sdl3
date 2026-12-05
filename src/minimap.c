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
** Color of the map at (map_x, map_y), drawn over the scene pixel behind:
** the scene is darkened and the cell's icon is drawn over it, one icon per
** cell. Icon rows follow map x and icon columns map y, like the minimap.
** Cells not explored yet, and everything outside the level, show the
** unexplored icon, so the level's edge is not given away either.
*/
static Uint32 minimap_cell_color(t_game *game, double map_x, double map_y,
                                 Uint32 behind)
{
  const Uint32 *icon;
  const t_cell *cell;
  int         cell_x;
  int         cell_y;
  int         u;
  int         v;

  cell_x = (int)floor(map_x);
  cell_y = (int)floor(map_y);
  cell = level_cell(&game->level, cell_x, cell_y);
  if (!cell || !cell->explored)
    icon = game->sdl.minimap_icons[MINIMAP_UNEXPLORED];
  else if (cell->type == CELL_FLOOR)
    icon = game->sdl.minimap_icons[MINIMAP_FLOOR];
  else
    icon = game->sdl.minimap_icons[MINIMAP_WALL];
  u = (int)((map_y - cell_y) * MINIMAP_ICON);
  v = (int)((map_x - cell_x) * MINIMAP_ICON);
  if (u >= MINIMAP_ICON)
    u = MINIMAP_ICON - 1;
  if (v >= MINIMAP_ICON)
    v = MINIMAP_ICON - 1;
  return (blend_pixel(shade_pixel(behind, MINIMAP_DIM), icon[v * MINIMAP_ICON + u]));
}

/*
** Draws the player icon at the center of the minimap, rotated so that its
** top points where the player looks. Screen up is -x on the map and screen
** right is +y, so the facing direction on screen is f = (dir_y, dir_x) and
** the player's right is r = (-f_y, f_x), which is the camera plane on screen.
** Each pixel is mapped back to the icon: u along r, v along -f.
** dir stays a unit vector, since set_view takes it from cos and sin.
*/
static void   draw_minimap_player(t_sdl *sdl, const t_player *player, int left,
                                  int top)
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
  f_x = player->dir_y;
  f_y = player->dir_x;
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
      *pixel = blend_pixel(*pixel, icon[v * MINIMAP_ICON + u]);
    }
}

/*
** Blends the frame over the whole minimap square. Its center is transparent
** and its inner edge is a soft shadow over the map.
*/
static void   draw_minimap_frame(t_sdl *sdl, int left, int top)
{
  Uint32      *row;

  for (int j = 0; j < MINIMAP_SIZE; j++)
  {
    row = sdl->buffer + (top + j) * WIN_X + left;
    for (int i = 0; i < MINIMAP_SIZE; i++)
      row[i] = blend_pixel(row[i], sdl->minimap_frame[j * MINIMAP_SIZE + i]);
  }
}

/*
** Draws a MINIMAP_SIZE square minimap in the top right corner, centered on
** the player, with north (-x) up: it scrolls under the player without
** rotating. Each pixel is sampled at its center, MINIMAP_CELL pixels per
** map cell, so the minimap rows and columns follow the lines and characters of the level file.
** The frame is drawn last, so the map is only drawn inside MINIMAP_BORDER.
*/
void          draw_minimap(t_game *game)
{
  t_sdl       *sdl;
  Uint32      *pixel;
  int         left;
  int         top;
  double      map_x;
  double      map_y;

  sdl = &game->sdl;
  left = WIN_X - MINIMAP_MARGIN - MINIMAP_SIZE;
  top = MINIMAP_MARGIN;
  for (int j = MINIMAP_BORDER; j < MINIMAP_SIZE - MINIMAP_BORDER; j++)
  {
    map_x = game->player.pos_x + (j + 0.5 - MINIMAP_SIZE / 2.0) / MINIMAP_CELL;
    for (int i = MINIMAP_BORDER; i < MINIMAP_SIZE - MINIMAP_BORDER; i++)
    {
      pixel = sdl->buffer + (top + j) * WIN_X + left + i;
      map_y = game->player.pos_y + (i + 0.5 - MINIMAP_SIZE / 2.0) / MINIMAP_CELL;
      *pixel = minimap_cell_color(game, map_x, map_y, *pixel);
    }
  }
  draw_minimap_player(sdl, &game->player, left, top);
  draw_minimap_frame(sdl, left, top);
}
