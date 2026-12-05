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
** animates player_pos, player_dir and player_plane towards it over
** MOVE_ANIM_NS; actions are ignored until the animation ends.
*/

// Cell offset of a step towards each facing
static const int g_step_x[4] = {1, 0, -1, 0};
static const int g_step_y[4] = {0, 1, 0, -1};

/*
** Facing of the step taken by a move action: forward, back, or to the
** left or right of the current facing. -1 for the turn actions.
*/
static int    step_facing(t_raycaster *rc, int action)
{
  if (action == ACT_FORWARD)
    return (rc->facing);
  if (action == ACT_BACK)
    return ((rc->facing + 2) % 4);
  if (action == ACT_STRAFE_LEFT)
    return ((rc->facing + 1) % 4);
  if (action == ACT_STRAFE_RIGHT)
    return ((rc->facing + 3) % 4);
  return (-1);
}

static void   set_view(t_raycaster *rc, double x, double y, double angle)
{
  double      c;
  double      s;

  c = cos(angle);
  s = sin(angle);
  rc->player_pos_x = x;
  rc->player_pos_y = y;
  rc->player_dir_x = c;
  rc->player_dir_y = s;
  rc->player_plane_x = PLANE_LEN * s;
  rc->player_plane_y = -PLANE_LEN * c;
}

/*
** Marks the cells within MINIMAP_REVEAL of the player's cell as explored,
** a square clipped to the map. Walls do not block it.
*/
static void   reveal_around(t_raycaster *rc)
{
  for (int x = rc->cell_x - MINIMAP_REVEAL; x <= rc->cell_x + MINIMAP_REVEAL; x++)
    for (int y = rc->cell_y - MINIMAP_REVEAL; y <= rc->cell_y + MINIMAP_REVEAL; y++)
      if (x >= 0 && x < mapWidth && y >= 0 && y < mapHeight)
        rc->explored[x][y] = true;
}

void          init_player(t_raycaster *rc)
{
  rc->cell_x = INIT_P_CELL_X;
  rc->cell_y = INIT_P_CELL_Y;
  rc->facing = INIT_P_FACING;
  rc->moving = false;
  rc->anim_start = 0;
  rc->to_angle = rc->facing * SDL_PI_D / 2;
  set_view(rc, rc->cell_x + 0.5, rc->cell_y + 0.5, rc->to_angle);
  SDL_memset(rc->explored, 0, sizeof(rc->explored));
  reveal_around(rc);
}

/*
** Turns are always possible. A step is possible if the target cell is
** empty; the map border is solid, so the target is always inside the map.
** Checked against the target of the current animation, if any.
*/
int           player_can(t_raycaster *rc, int action)
{
  int         f;

  f = step_facing(rc, action);
  if (f < 0)
    return (action == ACT_TURN_LEFT || action == ACT_TURN_RIGHT);
  return (worldMap[rc->cell_x + g_step_x[f]][rc->cell_y + g_step_y[f]] == 0);
}

void          player_action(t_raycaster *rc, int action)
{
  int         f;

  if (rc->moving || !player_can(rc, action))
    return;
  rc->from_x = rc->player_pos_x;
  rc->from_y = rc->player_pos_y;
  rc->from_angle = rc->to_angle;
  f = step_facing(rc, action);
  if (f >= 0)
  {
    rc->cell_x += g_step_x[f];
    rc->cell_y += g_step_y[f];
    reveal_around(rc);
  }
  else if (action == ACT_TURN_LEFT)
  {
    rc->facing = (rc->facing + 1) % 4;
    rc->to_angle += SDL_PI_D / 2;
  }
  else
  {
    rc->facing = (rc->facing + 3) % 4;
    rc->to_angle -= SDL_PI_D / 2;
  }
  rc->moving = true;
  rc->anim_start = SDL_GetTicksNS();
}

/*
** Moves the view along the current animation, eased in and out with a
** smoothstep. At the end the angle is wrapped back to facing * pi / 2 so
** it does not grow with every turn.
*/
void          update_player(t_raycaster *rc)
{
  double      t;
  double      to_x;
  double      to_y;

  if (!rc->moving)
    return;
  to_x = rc->cell_x + 0.5;
  to_y = rc->cell_y + 0.5;
  t = (double)(SDL_GetTicksNS() - rc->anim_start) / MOVE_ANIM_NS;
  if (t >= 1)
  {
    rc->moving = false;
    rc->to_angle = rc->facing * SDL_PI_D / 2;
    set_view(rc, to_x, to_y, rc->to_angle);
    return;
  }
  t = t * t * (3 - 2 * t);
  set_view(rc, rc->from_x + (to_x - rc->from_x) * t,
           rc->from_y + (to_y - rc->from_y) * t,
           rc->from_angle + (rc->to_angle - rc->from_angle) * t);
}
