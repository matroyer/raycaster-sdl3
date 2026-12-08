/*
** weapon.c
*/

#include "raycaster.h"

/*
** The weapon in hand. The player fires (left click) if they have ammunition
** and the last shot is at least FIRE_NS ago; the shot lasts a few frames of
** animation, WEAPON_FRAME_NS each (see weapon_frame and draw_weapon in
** hud.c). A shot is a hitscan: it goes straight along the view and stops at
** the first wall, closed door or solid sprite (shot_range), which is what
** the enemies will be tested against.
*/

/*
** Fires at the time now. Returns whether the weapon fired: it costs one
** ammunition, and does nothing when the player has none or fired less
** than FIRE_NS ago.
*/
bool          fire_weapon(t_player *player, Uint64 now)
{
  if (player->stats.ammo <= 0)
    return (false);
  if (player->weapon.shot && now >= player->weapon.shot_time
      && now - player->weapon.shot_time < FIRE_NS)
    return (false);
  player->stats.ammo--;
  player->weapon.shot = true;
  player->weapon.shot_time = now;
  return (true);
}

/*
** The frame of pics/hud/pistol.png to draw at the time now: 0 at rest, then
** one frame per WEAPON_FRAME_NS after a shot (frames 1 to WEAPON_FRAMES - 1),
** and back to rest.
*/
int           weapon_frame(const t_player *player, Uint64 now)
{
  Uint64      frame;

  if (!player->weapon.shot || now < player->weapon.shot_time)
    return (0);
  frame = (now - player->weapon.shot_time) / WEAPON_FRAME_NS;
  if (frame >= WEAPON_FRAMES - 1)
    return (0);
  return ((int)frame + 1);
}

/*
** How far along the view a shot goes: to the near side of the first cell
** that stops it, a wall, a door that is not fully open or a solid sprite's
** cell, or to the level's edge.
*/
double        shot_range(const t_player *player, const t_level *level)
{
  t_dda       dda;
  const t_cell *cell;
  double      dist;

  dda_start(&dda, player);
  while (true)
  {
    dist = dda_next(&dda);
    cell = level_cell(level, dda.map_x, dda.map_y);
    if (!cell || cell->type == CELL_WALL
        || (cell->type == CELL_DOOR && !door_passable(&level->doors[cell->door]))
        || (cell->type == CELL_FLOOR && cell->sprite >= 0
            && level->sprite_solid[cell->sprite]))
      return (dist);
  }
}
