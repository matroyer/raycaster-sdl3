/*
** player.c
*/

#include "raycaster.h"

/*
** Grid movement. The player stands at the center of cell (cell_x, cell_y)
** and faces one of 4 directions: facing f looks along angle f * pi / 2,
** so dir = (cos, sin) and the camera plane, on the player's right, is
** PLANE_LEN * (sin, -cos). Turning left adds a quarter turn.
** An action moves cell_x, cell_y and facing to the target right away and
** animates pos, dir and plane towards it over
** MOVE_ANIM_NS. A step that is not possible bumps instead: the view moves a
** little towards the wall and back. An action asked during an animation is
** queued (only the last one is kept) and starts right when it ends.
*/

// Cell offset of a step towards each facing
static const int g_step_x[4] = {1, 0, -1, 0};
static const int g_step_y[4] = {0, 1, 0, -1};

/*
** Facing of the step taken by a move action: forward, back, or to the
** left or right of the current facing. -1 for the other actions.
*/
static int    step_facing(const t_player *player, int action)
{
  if (action == ACT_FORWARD)
    return (player->facing);
  if (action == ACT_BACK)
    return ((player->facing + 2) % 4);
  if (action == ACT_STRAFE_LEFT)
    return ((player->facing + 1) % 4);
  if (action == ACT_STRAFE_RIGHT)
    return ((player->facing + 3) % 4);
  return (-1);
}

static void   set_view(t_player *player, double x, double y, double angle)
{
  double      c;
  double      s;

  c = cos(angle);
  s = sin(angle);
  player->pos_x = x;
  player->pos_y = y;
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
** Puts the player on cell (x, y), facing facing, standing still, and
** reveals around them. The caller checks that the cell is a floor.
*/
void          place_player(t_player *player, t_level *level, int x, int y,
                           int facing)
{
  player->cell_x = x;
  player->cell_y = y;
  player->facing = facing;
  player->moving = false;
  player->anim_start = 0;
  player->bumping = false;
  player->queued = -1;
  player->to_angle = player->facing * SDL_PI_D / 2;
  set_view(player, player->cell_x + 0.5, player->cell_y + 0.5, player->to_angle);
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
** Turns are always possible. A step is possible if the target cell is a
** floor inside the level that no solid sprite blocks, or a door that is
** fully open. Using needs something to use in front (see can_use).
** Checked against the target of the current animation, if any.
*/
int           player_can(const t_player *player, const t_level *level, int action)
{
  const t_cell *target;
  int         f;

  if (action == ACT_USE)
    return (can_use(player, level));
  f = step_facing(player, action);
  if (f < 0)
    return (action == ACT_TURN_LEFT || action == ACT_TURN_RIGHT);
  target = level_cell(level, player->cell_x + g_step_x[f],
                      player->cell_y + g_step_y[f]);
  if (target && target->type == CELL_DOOR)
    return (door_passable(&level->doors[target->door]));
  return (target && target->type == CELL_FLOOR
          && (target->sprite < 0 || !level->sprite_solid[target->sprite]));
}

/*
** Starts action at time start, from the cell center the player stands on.
** A step that is not possible starts a bump towards it. Using acts on
** what is in front at once, without an animation.
*/
static void   start_action(t_player *player, t_level *level, int action,
                           Uint64 start)
{
  int         f;

  if (action == ACT_USE)
  {
    use_front(player, level, start);
    return;
  }
  f = step_facing(player, action);
  player->from_x = player->pos_x;
  player->from_y = player->pos_y;
  player->from_angle = player->to_angle;
  if (!player_can(player, level, action))
  {
    if (f < 0)
      return;
    player->bumping = true;
    player->bump_facing = f;
  }
  else if (f >= 0)
  {
    player->cell_x += g_step_x[f];
    player->cell_y += g_step_y[f];
    reveal_around(player, level);
  }
  else if (action == ACT_TURN_LEFT)
  {
    player->facing = (player->facing + 1) % 4;
    player->to_angle += SDL_PI_D / 2;
  }
  else
  {
    player->facing = (player->facing + 3) % 4;
    player->to_angle -= SDL_PI_D / 2;
  }
  player->moving = true;
  player->anim_start = start;
}

void          player_action(t_player *player, t_level *level, int action)
{
  update_player(player, level);
  if (player->moving)
    player->queued = action;
  else
    start_action(player, level, action, SDL_GetTicksNS());
}

/*
** The player just arrived on their cell at the end of a step, at the time
** now: a plate triggers, a teleporter sends them to its destination at
** once, keeping their facing, stairs set the level's exit for the main
** loop to change level.
*/
static void   arrive(t_player *player, t_level *level, Uint64 now)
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
    set_view(player, player->cell_x + 0.5, player->cell_y + 0.5,
             player->to_angle);
    reveal_around(player, level);
  }
  else if (mech->type == MECH_STAIRS)
    level->exit = cell->mech;
}

/*
** Moves the view along the current animation. Steps and turns are eased in
** and out with a smoothstep; a bump goes out and back along a sine. At the
** end the angle is wrapped back to facing * pi / 2 so it does not grow with
** every turn; a step ends with the player's arrival on their cell (see
** arrive); then the queued action, if any, starts from the time the
** animation ended, so held keys chain steps without a pause.
*/
void          update_player(t_player *player, t_level *level)
{
  Uint64      duration;
  double      t;
  double      to_x;
  double      to_y;
  int         action;
  bool        stepped;

  if (!player->moving)
    return;
  to_x = player->cell_x + 0.5;
  to_y = player->cell_y + 0.5;
  duration = player->bumping ? BUMP_ANIM_NS : MOVE_ANIM_NS;
  t = (double)(SDL_GetTicksNS() - player->anim_start) / duration;
  if (t >= 1)
  {
    stepped = !player->bumping
      && ((int)player->from_x != player->cell_x
          || (int)player->from_y != player->cell_y);
    player->moving = false;
    player->bumping = false;
    player->to_angle = player->facing * SDL_PI_D / 2;
    set_view(player, to_x, to_y, player->to_angle);
    if (stepped)
      arrive(player, level, player->anim_start + duration);
    if (player->queued < 0)
      return;
    action = player->queued;
    player->queued = -1;
    start_action(player, level, action, player->anim_start + duration);
    update_player(player, level);
    return;
  }
  if (player->bumping)
  {
    t = BUMP_DIST * sin(SDL_PI_D * t);
    set_view(player, to_x + g_step_x[player->bump_facing] * t,
             to_y + g_step_y[player->bump_facing] * t, player->to_angle);
    return;
  }
  t = t * t * (3 - 2 * t);
  set_view(player, player->from_x + (to_x - player->from_x) * t,
           player->from_y + (to_y - player->from_y) * t,
           player->from_angle + (player->to_angle - player->from_angle) * t);
}
