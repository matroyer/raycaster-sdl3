/*
** player.c
*/

#include "raycaster.h"

/*
** Free movement, Wolfenstein 3D style. The player stands at (pos_x, pos_y)
** and looks along angle: dir = (cos, sin) and the camera plane, on the
** player's right, is PLANE_LEN * (sin, -cos). Turning left adds to the
** angle. For the collisions the player is a square of half side
** PLAYER_RADIUS, which must stay on cells they can walk on; a move is
** tried along x then along y, so the player slides along the walls.
** Entering a cell reveals around it and acts: plates trigger, teleporters
** send the player away, stairs lead to another level.
*/

static void   set_view(t_player *player)
{
  double      c;
  double      s;

  c = cos(player->angle);
  s = sin(player->angle);
  player->dir_x = c;
  player->dir_y = s;
  player->plane_x = PLANE_LEN * s;
  player->plane_y = -PLANE_LEN * c;
}

/*
** Marks the cells within MINIMAP_REVEAL of the player's cell as explored,
** a square clipped to the level. Walls do not block it.
*/
static void   reveal_around(const t_player *player, t_level *level)
{
  t_cell      *cell;

  for (int x = player->cell_x - MINIMAP_REVEAL; x <= player->cell_x + MINIMAP_REVEAL; x++)
    for (int y = player->cell_y - MINIMAP_REVEAL; y <= player->cell_y + MINIMAP_REVEAL; y++)
    {
      cell = level_cell(level, x, y);
      if (cell)
        cell->explored = true;
    }
}

/*
** Puts the player at the center of cell (x, y), facing facing, and reveals
** around them. The caller checks that the cell is a floor.
*/
void          place_player(t_player *player, t_level *level, int x, int y,
                           int facing)
{
  player->cell_x = x;
  player->cell_y = y;
  player->pos_x = x + 0.5;
  player->pos_y = y + 0.5;
  player->angle = facing * SDL_PI_D / 2;
  set_view(player);
  reveal_around(player, level);
}

/*
** Puts the player on the level's start cell. The level loader checked that
** it is a floor inside the level.
*/
void          init_player(t_player *player, t_level *level)
{
  place_player(player, level, level->start_x, level->start_y,
               level->start_facing);
}

/*
** Turns the player by delta radians, to the left if positive. The angle is
** kept within [0, 2 pi).
*/
void          turn_player(t_player *player, double delta)
{
  player->angle = fmod(player->angle + delta, 2 * SDL_PI_D);
  if (player->angle < 0)
    player->angle += 2 * SDL_PI_D;
  set_view(player);
}

/*
** Whether the player can stand on cell (x, y): a floor inside the level
** that no solid sprite blocks, or a door that is fully open.
*/
bool          cell_walkable(const t_level *level, int x, int y)
{
  const t_cell *cell;

  cell = level_cell(level, x, y);
  if (cell && cell->type == CELL_DOOR)
    return (door_passable(&level->doors[cell->door]));
  return (cell && cell->type == CELL_FLOOR
          && (cell->sprite < 0 || !level->sprite_solid[cell->sprite]));
}

/*
** Whether the player can stand at (x, y): every cell their square
** touches is walkable.
*/
bool          can_occupy(const t_level *level, double x, double y)
{
  int         x0;
  int         x1;
  int         y0;
  int         y1;

  x0 = (int)floor(x - PLAYER_RADIUS);
  x1 = (int)floor(x + PLAYER_RADIUS);
  y0 = (int)floor(y - PLAYER_RADIUS);
  y1 = (int)floor(y + PLAYER_RADIUS);
  for (int cx = x0; cx <= x1; cx++)
    for (int cy = y0; cy <= y1; cy++)
      if (!cell_walkable(level, cx, cy))
        return (false);
  return (true);
}

/*
** The player just entered their cell, at the time now: a plate triggers, a
** teleporter sends them to the center of its destination at once, keeping
** their angle (the destination does not act), stairs set the level's exit
** for the main loop to change level.
*/
static void   enter_cell(t_player *player, t_level *level, Uint64 now)
{
  const t_cell *cell;
  t_mech      *mech;

  cell = level_cell(level, player->cell_x, player->cell_y);
  if (!cell || cell->mech < 0)
    return;
  mech = &level->mechs[cell->mech];
  if (mech->type == MECH_PLATE)
    trigger_mech(level, mech, player, now);
  else if (mech->type == MECH_TELEPORT)
  {
    player->cell_x = mech->dest_x;
    player->cell_y = mech->dest_y;
    player->pos_x = mech->dest_x + 0.5;
    player->pos_y = mech->dest_y + 0.5;
    reveal_around(player, level);
  }
  else if (mech->type == MECH_STAIRS)
    level->exit = cell->mech;
}

/*
** Moves the player by (dx, dy), at the time now, along x then along y,
** each only if the player can stand there, so that they slide along the
** walls. Moves must stay shorter than PLAYER_RADIUS. When the player
** changes cell, the new one is revealed around and acts (see enter_cell).
*/
void          move_player(t_player *player, t_level *level, double dx, double dy,
                          Uint64 now)
{
  int         cx;
  int         cy;

  if (can_occupy(level, player->pos_x + dx, player->pos_y))
    player->pos_x += dx;
  if (can_occupy(level, player->pos_x, player->pos_y + dy))
    player->pos_y += dy;
  cx = (int)floor(player->pos_x);
  cy = (int)floor(player->pos_y);
  if (cx == player->cell_x && cy == player->cell_y)
    return;
  player->cell_x = cx;
  player->cell_y = cy;
  reveal_around(player, level);
  enter_cell(player, level, now);
}

/*
** Applies move over the frame time dt (at most MAX_FRAME_NS), ending at
** the time now: turns, then walks at MOVE_SPEED in the direction asked,
** diagonals included.
*/
void          update_player(t_player *player, t_level *level, const t_move *move,
                            Uint64 dt, Uint64 now)
{
  double      secs;
  double      mx;
  double      my;
  double      len;

  if (dt > MAX_FRAME_NS)
    dt = MAX_FRAME_NS;
  secs = dt / 1e9;
  if (move->turn)
    turn_player(player, move->turn * TURN_SPEED * secs);
  mx = player->dir_x * move->forward + player->dir_y * move->strafe;
  my = player->dir_y * move->forward - player->dir_x * move->strafe;
  len = sqrt(mx * mx + my * my);
  if (len == 0)
    return;
  mx *= MOVE_SPEED * secs / len;
  my *= MOVE_SPEED * secs / len;
  move_player(player, level, mx, my, now);
}

/*
** Uses what the player looks at, at the time now (see use_front).
*/
void          player_use(t_player *player, t_level *level, Uint64 now)
{
  use_front(player, level, now);
}
