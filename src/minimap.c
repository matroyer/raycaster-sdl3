/*
** minimap.c
*/

#include "raycaster.h"

// Half side of the box around the center that holds the player icon at any
// angle, at least MINIMAP_ICON * sqrt(2) / 2: the box draw_player_icon uses
// on the minimap
#define PLAYER_BOX      ((MINIMAP_ICON * 3 + 3) / 4)

_Static_assert(PLAYER_BOX <= MINIMAP_SIZE / 2 - MINIMAP_BORDER,
               "the rotated player icon does not fit in the minimap");

/*
** Icon of the mechanism of a cell, or NULL: a lever, a pressure plate, the
** passage of a secret wall once opened (closed, it must look like a wall).
*/
static const Uint32 *mech_icon(const t_game *game, const t_cell *cell)
{
  const t_mech *mech;

  if (cell->mech < 0)
    return (NULL);
  mech = &game->level.mechs[cell->mech];
  if (mech->type == MECH_LEVER)
    return (game->sdl.minimap_icons[MINIMAP_LEVER]);
  if (mech->type == MECH_PLATE)
    return (game->sdl.minimap_icons[MINIMAP_PLATE]);
  if (mech->type == MECH_SECRET && mech->on)
    return (game->sdl.minimap_icons[MINIMAP_DOOR_SECRET]);
  return (NULL);
}

/*
** Icon of cell (x, y): cells not explored yet, and everything outside the
** level, show the unexplored icon, so the level's edge is not given away.
** A floor cell with a sprite shows the sprite's icon if it has one (stairs
** and teleporters have one, set by the level). Then come the mechanisms
** and the doors, a locked one if levers or plates drive it or it needs a key.
*/
static const Uint32 *cell_icon(t_game *game, int x, int y)
{
  const t_cell *cell;
  const Uint32 *icon;

  cell = level_cell(&game->level, x, y);
  if (!cell || !cell->explored)
    return (game->sdl.minimap_icons[MINIMAP_UNEXPLORED]);
  if (cell->type == CELL_FLOOR && cell->sprite >= 0
      && game->sdl.sprite_tex[cell->sprite].icon)
    return (game->sdl.sprite_tex[cell->sprite].icon);
  icon = mech_icon(game, cell);
  if (icon)
    return (icon);
  if (cell->type == CELL_FLOOR)
    return (game->sdl.minimap_icons[MINIMAP_FLOOR]);
  if (cell->type == CELL_DOOR)
    return (game->sdl.minimap_icons[game->level.doors[cell->door].linked
            || game->level.doors[cell->door].key
            ? MINIMAP_DOOR_LOCKED : MINIMAP_DOOR]);
  return (game->sdl.minimap_icons[MINIMAP_WALL]);
}

/*
** Color of the map at (map_x, map_y), drawn over the scene pixel behind:
** the scene is darkened and the cell's icon is drawn over it, one icon per
** cell. Icon rows follow map x and icon columns map y, like the minimap.
*/
static Uint32 minimap_cell_color(t_game *game, double map_x, double map_y,
                                 Uint32 behind)
{
  const Uint32 *icon;
  int         cell_x;
  int         cell_y;
  int         u;
  int         v;

  cell_x = (int)floor(map_x);
  cell_y = (int)floor(map_y);
  icon = cell_icon(game, cell_x, cell_y);
  u = (int)((map_y - cell_y) * MINIMAP_ICON);
  v = (int)((map_x - cell_x) * MINIMAP_ICON);
  if (u >= MINIMAP_ICON)
    u = MINIMAP_ICON - 1;
  if (v >= MINIMAP_ICON)
    v = MINIMAP_ICON - 1;
  return (blend_pixel(shade_pixel(behind, MINIMAP_DIM), icon[v * MINIMAP_ICON + u]));
}

/*
** Draws the player icon, size pixels square, centered on (center_x,
** center_y) and rotated so that its top points where the player looks; only
** the pixels inside clip are drawn. Screen up is -x on the map and screen
** right is +y, so the facing direction on screen is f = (dir_y, dir_x) and
** the player's right is r = (-f_y, f_x), which is the camera plane on screen.
** Each pixel is mapped back to the icon: u along r, v along -f.
** dir stays a unit vector, since set_view takes it from cos and sin.
*/
static void   draw_player_icon(t_sdl *sdl, const t_player *player,
                               double center_x, double center_y, int size,
                               SDL_Rect clip)
{
  const Uint32 *icon;
  Uint32      *pixel;
  double      scale;
  double      f_x;
  double      f_y;
  double      o_x;
  double      o_y;
  int         box;
  int         u;
  int         v;

  icon = sdl->minimap_icons[MINIMAP_PLAYER];
  scale = (double)MINIMAP_ICON / size;
  f_x = player->dir_y;
  f_y = player->dir_x;
  box = (size * 3 + 3) / 4;
  for (int py = (int)floor(center_y - box); py < (int)ceil(center_y + box); py++)
    for (int px = (int)floor(center_x - box); px < (int)ceil(center_x + box); px++)
    {
      if (px < clip.x || px >= clip.x + clip.w
          || py < clip.y || py >= clip.y + clip.h)
        continue;
      o_x = (px + 0.5 - center_x) * scale;
      o_y = (py + 0.5 - center_y) * scale;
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
  draw_player_icon(sdl, &game->player, left + MINIMAP_SIZE / 2,
                   top + MINIMAP_SIZE / 2, MINIMAP_ICON,
                   (SDL_Rect){left + MINIMAP_BORDER, top + MINIMAP_BORDER,
                              MINIMAP_SIZE - 2 * MINIMAP_BORDER,
                              MINIMAP_SIZE - 2 * MINIMAP_BORDER});
  draw_minimap_frame(sdl, left, top);
}

/*
** Draws the whole level over the darkened scene, centered, with the
** player at its current (animated) position. Cells are as large as fits
** within FULLMAP_MARGIN, rounded down to a multiple of MINIMAP_ICON when
** possible so the icons stay crisp. Unexplored cells keep the fog icon.
** A level too large for one pixel per cell is cropped to the window.
*/
void          draw_full_map(t_game *game)
{
  const t_level *level;
  const Uint32 *icon;
  Uint32      *row;
  int         cell;
  int         left;
  int         top;
  int         u;
  int         v;

  level = &game->level;
  cell = SDL_min((WIN_X - 2 * FULLMAP_MARGIN) / level->size_y,
                 (WIN_Y - 2 * FULLMAP_MARGIN) / level->size_x);
  if (cell >= MINIMAP_ICON)
    cell -= cell % MINIMAP_ICON;
  if (cell < 1)
    cell = 1;
  left = (WIN_X - cell * level->size_y) / 2;
  top = (WIN_Y - cell * level->size_x) / 2;
  for (int i = 0; i < WIN_X * WIN_Y; i++)
    game->sdl.buffer[i] = shade_pixel(game->sdl.buffer[i], MINIMAP_DIM);
  for (int j = SDL_max(0, -top); j < SDL_min(cell * level->size_x, WIN_Y - top); j++)
  {
    row = game->sdl.buffer + (top + j) * WIN_X + left;
    v = j % cell * MINIMAP_ICON / cell;
    for (int i = SDL_max(0, -left); i < SDL_min(cell * level->size_y, WIN_X - left); i++)
    {
      icon = cell_icon(game, j / cell, i / cell);
      u = i % cell * MINIMAP_ICON / cell;
      row[i] = blend_pixel(row[i], icon[v * MINIMAP_ICON + u]);
    }
  }
  draw_player_icon(&game->sdl, &game->player,
                   left + game->player.pos_y * cell,
                   top + game->player.pos_x * cell, cell,
                   (SDL_Rect){0, 0, WIN_X, WIN_Y});
}
