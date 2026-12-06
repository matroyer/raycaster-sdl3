/*
** mechanism.c
*/

#include "raycaster.h"

/*
** The things of the level the player acts on. A door slides open or
** closed at a constant speed, a full slide taking DOOR_ANIM_NS: it is
** toggled from wherever it is, so toggling it halfway makes it slide back.
** The player uses what is in the cell in front of them (ACT_USE), with
** Space or a click on it in the 3D view.
*/

// Cell offset towards each facing, as in player.c
static const int g_front_x[4] = {1, 0, -1, 0};
static const int g_front_y[4] = {0, 1, 0, -1};

/*
** A door can be walked through once it has fully slid open.
*/
bool          door_passable(const t_door *door)
{
  return (door->target && door->open >= 1);
}

/*
** Slides every door towards its target, at the time now. The slide from
** `from` lasts in proportion to the distance to go.
*/
void          update_doors(t_level *level, Uint64 now)
{
  t_door      *door;
  double      to;
  double      t;

  for (int i = 0; i < level->nb_doors; i++)
  {
    door = &level->doors[i];
    to = door->target ? 1 : 0;
    if (door->open == to)
      continue;
    t = (double)(now - door->anim_start) / DOOR_ANIM_NS;
    if (now < door->anim_start)
      t = 0;
    if (door->from < to)
      door->open = SDL_min(to, door->from + t);
    else
      door->open = SDL_max(to, door->from - t);
  }
}

/*
** Whether the player stands in, or is stepping out of, cell (x, y).
*/
static bool   player_in(const t_player *player, int x, int y)
{
  if (player->cell_x == x && player->cell_y == y)
    return (true);
  return (player->moving && !player->bumping
          && (int)player->from_x == x && (int)player->from_y == y);
}

/*
** Makes the door slide the other way from where it is, at the time now.
** A door does not close on the player. Returns whether it toggled.
*/
bool          toggle_door(t_level *level, t_door *door, const t_player *player,
                          Uint64 now)
{
  update_doors(level, now);
  if (door->target && player_in(player, door->x, door->y))
    return (false);
  door->target = !door->target;
  door->from = door->open;
  door->anim_start = now;
  return (true);
}

/*
** The door in the cell in front of the player, or NULL.
*/
t_door        *front_door(const t_player *player, const t_level *level)
{
  const t_cell *cell;

  cell = level_cell(level, player->cell_x + g_front_x[player->facing],
                    player->cell_y + g_front_y[player->facing]);
  if (!cell || cell->type != CELL_DOOR)
    return (NULL);
  return (&level->doors[cell->door]);
}

/*
** Whether the screen point (x, y) is on the door in front of the player:
** its panel is a cell wide and a cell tall, across the middle of that
** cell, so it projects like a sprite at the center of the cell (see
** project_prop in sprite.c). The whole frame of the door counts, open or
** not, so an open door can be clicked to close it. Nothing can stand
** between the player and the next cell.
*/
bool          view_use_at(const t_level *level, const t_player *player,
                          float x, float y)
{
  const t_door *door;
  double      sx;
  double      sy;
  double      det;
  double      depth;
  double      center;
  double      half_w;
  double      half_h;

  door = front_door(player, level);
  if (!door)
    return (false);
  sx = door->x + 0.5 - player->pos_x;
  sy = door->y + 0.5 - player->pos_y;
  det = player->plane_x * player->dir_y - player->dir_x * player->plane_y;
  if (det == 0)
    return (false);
  depth = (player->plane_x * sy - player->plane_y * sx) / det;
  if (depth <= 0)
    return (false);
  center = WIN_X / 2.0 * (1 + (player->dir_y * sx - player->dir_x * sy)
                          / det / depth);
  half_w = WIN_X / (4 * fabs(det) * depth);
  half_h = WIN_Y / (2 * depth);
  return (fabs(x - center) <= half_w && fabs(y - WIN_Y / 2.0) <= half_h);
}
