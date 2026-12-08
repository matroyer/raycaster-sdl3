/*
** dda.c
*/

#include "raycaster.h"

/*
** Starts a walk through the grid from the player's cell, along their
** direction: the same digital differential analysis as perform_dda in
** render.c, for what the player aims at and shoots (see mechanism.c and
** weapon.c).
*/
void          dda_start(t_dda *dda, const t_player *player)
{
  dda->map_x = player->cell_x;
  dda->map_y = player->cell_y;
  dda->step_x = player->dir_x < 0 ? -1 : 1;
  dda->step_y = player->dir_y < 0 ? -1 : 1;
  dda->delta_x = player->dir_x == 0 ? INFINITY : fabs(1 / player->dir_x);
  dda->delta_y = player->dir_y == 0 ? INFINITY : fabs(1 / player->dir_y);
  dda->side_x = (player->dir_x < 0 ? player->pos_x - dda->map_x
                 : dda->map_x + 1.0 - player->pos_x) * dda->delta_x;
  dda->side_y = (player->dir_y < 0 ? player->pos_y - dda->map_y
                 : dda->map_y + 1.0 - player->pos_y) * dda->delta_y;
}

/*
** Steps into the next cell of the walk (map_x, map_y), and returns how
** far along the direction it starts.
*/
double        dda_next(t_dda *dda)
{
  double      dist;

  if (dda->side_x < dda->side_y)
  {
    dist = dda->side_x;
    dda->side_x += dda->delta_x;
    dda->map_x += dda->step_x;
  }
  else
  {
    dist = dda->side_y;
    dda->side_y += dda->delta_y;
    dda->map_y += dda->step_y;
  }
  return (dist);
}
