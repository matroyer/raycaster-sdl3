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
** MOVE_ANIM_NS; actions are ignored until the animation ends.
*/

// Cell offset of a step towards each facing
static const int g_step_x[4] = {1, 0, -1, 0};
static const int g_step_y[4] = {0, 1, 0, -1};

/*
** Facing of the step taken by a move action: forward, back, or to the
** left or right of the current facing. -1 for the turn actions.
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
** Puts the player on the level's start cell. The level loader checked that
** it is a floor inside the level.
*/
void          init_player(t_player *player, t_level *level)
{
  player->cell_x = level->start_x;
  player->cell_y = level->start_y;
  player->facing = level->start_facing;
  player->moving = false;
  player->anim_start = 0;
  player->to_angle = player->facing * SDL_PI_D / 2;
  set_view(player, player->cell_x + 0.5, player->cell_y + 0.5, player->to_angle);
  reveal_around(player, level);
}

/*
** Turns are always possible. A step is possible if the target cell is a
** floor inside the level. Checked against the target of the current
** animation, if any.
*/
int           player_can(const t_player *player, const t_level *level, int action)
{
  const t_cell *target;
  int         f;

  f = step_facing(player, action);
  if (f < 0)
    return (action == ACT_TURN_LEFT || action == ACT_TURN_RIGHT);
  target = level_cell(level, player->cell_x + g_step_x[f],
                      player->cell_y + g_step_y[f]);
  return (target && target->type == CELL_FLOOR);
}

void          player_action(t_player *player, t_level *level, int action)
{
  int         f;

  if (player->moving || !player_can(player, level, action))
    return;
  player->from_x = player->pos_x;
  player->from_y = player->pos_y;
  player->from_angle = player->to_angle;
  f = step_facing(player, action);
  if (f >= 0)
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
  player->anim_start = SDL_GetTicksNS();
}

/*
** Moves the view along the current animation, eased in and out with a
** smoothstep. At the end the angle is wrapped back to facing * pi / 2 so
** it does not grow with every turn.
*/
void          update_player(t_player *player)
{
  double      t;
  double      to_x;
  double      to_y;

  if (!player->moving)
    return;
  to_x = player->cell_x + 0.5;
  to_y = player->cell_y + 0.5;
  t = (double)(SDL_GetTicksNS() - player->anim_start) / MOVE_ANIM_NS;
  if (t >= 1)
  {
    player->moving = false;
    player->to_angle = player->facing * SDL_PI_D / 2;
    set_view(player, to_x, to_y, player->to_angle);
    return;
  }
  t = t * t * (3 - 2 * t);
  set_view(player, player->from_x + (to_x - player->from_x) * t,
           player->from_y + (to_y - player->from_y) * t,
           player->from_angle + (player->to_angle - player->from_angle) * t);
}
