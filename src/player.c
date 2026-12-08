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
  player->pending_plate = -1;
  set_view(player);
  reveal_around(player, level);
}

/*
** Starts a game: the player has their starting stats, and stands on the
** level's start cell. The level loader checked that it is a floor inside
** the level.
*/
void          init_player(t_player *player, t_level *level)
{
  init_stats(&player->stats);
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
** Picks up the pickup lying on the player's cell, if they can take it (see
** pick_up): its sprite goes, and the cell is remembered in the level's
** taken, so it stays gone if the player leaves the level and comes back.
*/
static void   take_item(t_player *player, t_level *level)
{
  const t_cell *cell;
  int         *taken;

  cell = level_cell(level, player->cell_x, player->cell_y);
  if (!cell || cell->item == PICKUP_NONE
      || !pick_up(&player->stats, cell->item, cell->amount))
    return;
  taken = SDL_realloc(level->taken, (level->nb_taken + 1) * sizeof(int));
  if (taken)
  {
    level->taken = taken;
    level->taken[level->nb_taken++] = player->cell_x * level->size_y
      + player->cell_y;
  }
  remove_pickup(level, player->cell_x, player->cell_y);
}

/*
** The player just entered their cell, at the time now: a pickup is taken, a
** plate triggers, a
** teleporter sends them to the center of its destination at once, keeping
** their angle (the destination does not act), stairs set the level's exit
** for the main loop to change level. A plate driving a door the player is
** still partly in (behind them, say) cannot trigger yet: it is kept in
** pending_plate and retried as they move (see move_player). Returns
** whether the player was teleported.
*/
static bool   enter_cell(t_player *player, t_level *level, Uint64 now)
{
  const t_cell *cell;
  t_mech      *mech;

  take_item(player, level);
  cell = level_cell(level, player->cell_x, player->cell_y);
  if (!cell || cell->mech < 0)
    return (false);
  mech = &level->mechs[cell->mech];
  if (mech->type == MECH_PLATE && !trigger_mech(level, mech, player, now))
    player->pending_plate = cell->mech;
  else if (mech->type == MECH_TELEPORT)
  {
    player->cell_x = mech->dest_x;
    player->cell_y = mech->dest_y;
    player->pos_x = mech->dest_x + 0.5;
    player->pos_y = mech->dest_y + 0.5;
    reveal_around(player, level);
    return (true);
  }
  else if (mech->type == MECH_STAIRS)
    level->exit = cell->mech;
  return (false);
}

/*
** Follows the player's position into a new cell, if it changed: the
** pending plate is dropped, the new cell is revealed around and acts (see
** enter_cell). Returns whether the player was teleported.
*/
static bool   update_cell(t_player *player, t_level *level, Uint64 now)
{
  int         cx;
  int         cy;

  cx = (int)floor(player->pos_x);
  cy = (int)floor(player->pos_y);
  if (cx == player->cell_x && cy == player->cell_y)
    return (false);
  player->cell_x = cx;
  player->cell_y = cy;
  player->pending_plate = -1;
  reveal_around(player, level);
  return (enter_cell(player, level, now));
}

/*
** Moves the player by (dx, dy), at the time now, along x then along y,
** each only if the player can stand there, so that they slide along the
** walls. Moves must stay shorter than PLAYER_RADIUS. Each axis checks for
** a new cell, so a move across a cell's corner does not skip it; a
** teleport ends the move. Then a pending plate is retried.
*/
void          move_player(t_player *player, t_level *level, double dx, double dy,
                          Uint64 now)
{
  if (can_occupy(level, player->pos_x + dx, player->pos_y))
    player->pos_x += dx;
  if (update_cell(player, level, now))
    return;
  if (can_occupy(level, player->pos_x, player->pos_y + dy))
    player->pos_y += dy;
  if (update_cell(player, level, now))
    return;
  if (player->pending_plate >= 0
      && trigger_mech(level, &level->mechs[player->pending_plate], player, now))
    player->pending_plate = -1;
}

/*
** Applies move over the frame time dt, ending at the time now: walks at
** MOVE_SPEED (times SPRINT_MULT when sprinting) in the direction asked,
** diagonals included. The time is walked in steps of at most MAX_STEP_NS,
** so a slow frame walks as far as several fast ones; only MAX_FRAME_NS of
** it count after a stall. Walking stops at stairs.
*/
void          update_player(t_player *player, t_level *level, const t_move *move,
                            Uint64 dt, Uint64 now)
{
  double      speed;
  double      mx;
  double      my;
  double      len;
  Uint64      step;

  mx = player->dir_x * move->forward + player->dir_y * move->strafe;
  my = player->dir_y * move->forward - player->dir_x * move->strafe;
  len = sqrt(mx * mx + my * my);
  if (len == 0)
    return;
  speed = (move->sprint ? MOVE_SPEED * SPRINT_MULT : MOVE_SPEED) / len / 1e9;
  if (dt > MAX_FRAME_NS)
    dt = MAX_FRAME_NS;
  while (dt > 0 && level->exit < 0)
  {
    step = SDL_min(dt, MAX_STEP_NS);
    move_player(player, level, mx * speed * step, my * speed * step, now);
    dt -= step;
  }
}

/*
** Uses what the player looks at, at the time now (see use_front).
*/
void          player_use(t_player *player, t_level *level, Uint64 now)
{
  use_front(player, level, now);
}
