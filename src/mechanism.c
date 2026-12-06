/*
** mechanism.c
*/

#include "raycaster.h"

/*
** The things of the level the player acts on. A door slides open or
** closed at a constant speed, a full slide taking DOOR_ANIM_NS: it is
** toggled from wherever it is, so toggling it halfway makes it slide back.
** The player uses what is in the cell in front of them (ACT_USE), with
** Space or a click on it in the 3D view: a door that is not linked, or a
** lever. Levers and plates toggle their targets: doors slide the other
** way, secret walls open for good. Plates, teleporters and stairs act
** when the player arrives on them (see player.c); stairs leave it to the
** main loop to change level (take_stairs).
*/

// Part of a wall face, around its center, that a click on a lever must hit
// (the lever and its plate, in the middle of the texture)
#define LEVER_HIT       0.3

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

static t_cell *front_cell(const t_player *player, const t_level *level)
{
  return (level_cell(level, player->cell_x + g_front_x[player->facing],
                     player->cell_y + g_front_y[player->facing]));
}

/*
** The door in the cell in front of the player, or NULL.
*/
t_door        *front_door(const t_player *player, const t_level *level)
{
  const t_cell *cell;

  cell = front_cell(player, level);
  if (!cell || cell->type != CELL_DOOR)
    return (NULL);
  return (&level->doors[cell->door]);
}

/*
** The lever in the cell in front of the player, or NULL.
*/
t_mech        *front_lever(const t_player *player, const t_level *level)
{
  const t_cell *cell;

  cell = front_cell(player, level);
  if (!cell || cell->mech < 0 || level->mechs[cell->mech].type != MECH_LEVER)
    return (NULL);
  return (&level->mechs[cell->mech]);
}

/*
** Whether there is something to use in front of the player: a door that
** no lever or plate drives, or a lever.
*/
bool          can_use(const t_player *player, const t_level *level)
{
  const t_door *door;

  door = front_door(player, level);
  return ((door && !door->linked) || front_lever(player, level));
}

/*
** Opens the secret wall mech for good: its cell becomes its floor, and
** stays explored if it was.
*/
static void   open_secret(t_level *level, t_mech *mech)
{
  t_cell      *cell;
  bool        explored;

  if (mech->on)
    return;
  mech->on = true;
  cell = level_cell(level, mech->x, mech->y);
  explored = cell->explored;
  *cell = mech->open_cell;
  cell->explored = explored;
  cell->mech = (int)(mech - level->mechs);
}

/*
** Whether a target of mech is a door that cannot close now, the player
** standing in it, at the time now.
*/
static bool   target_blocked(t_level *level, const t_mech *mech,
                             const t_player *player, Uint64 now)
{
  const t_cell *cell;
  t_door      *door;

  update_doors(level, now);
  for (int i = 0; i < mech->nb_targets; i++)
  {
    cell = &level->cells[mech->targets[i]];
    if (cell->type != CELL_DOOR)
      continue;
    door = &level->doors[cell->door];
    if (door->target && player_in(player, door->x, door->y))
      return (true);
  }
  return (false);
}

/*
** Triggers a lever (which flips and shows its other texture) or a plate:
** each of its targets, a door, slides the other way, or, a secret wall,
** opens. Nothing happens if a door it drives cannot close on the player,
** so the lever and its doors stay in step.
*/
void          trigger_mech(t_level *level, t_mech *mech, const t_player *player,
                           Uint64 now)
{
  t_cell      *cell;

  if (target_blocked(level, mech, player, now))
    return;
  if (mech->type == MECH_LEVER)
  {
    mech->on = !mech->on;
    cell = level_cell(level, mech->x, mech->y);
    for (int f = 0; f < NB_FACES; f++)
      cell->wall_tex[f] = mech->on ? mech->tex_on : mech->tex_off;
  }
  for (int i = 0; i < mech->nb_targets; i++)
  {
    cell = &level->cells[mech->targets[i]];
    if (cell->type == CELL_DOOR)
      toggle_door(level, &level->doors[cell->door], player, now);
    else if (cell->mech >= 0 && level->mechs[cell->mech].type == MECH_SECRET)
      open_secret(level, &level->mechs[cell->mech]);
  }
}

/*
** Uses what is in front of the player, at the time now (see can_use).
*/
void          use_front(t_player *player, t_level *level, Uint64 now)
{
  t_door      *door;
  t_mech      *lever;

  door = front_door(player, level);
  lever = front_lever(player, level);
  if (door && !door->linked)
    toggle_door(level, door, player, now);
  else if (lever)
    trigger_mech(level, lever, player, now);
}

/*
** Whether the player can stand on cell (x, y) of level: a floor that no
** solid sprite blocks.
*/
static bool   can_stand(const t_level *level, int x, int y)
{
  const t_cell *cell;

  cell = level_cell(level, x, y);
  return (cell && cell->type == CELL_FLOOR
          && (cell->sprite < 0 || !level->sprite_solid[cell->sprite]));
}

/*
** Takes the stairs of the level's exit: loads their level and its images,
** then replaces the current ones and puts the player on the stairs'
** destination, or on the level's start if that is not a floor. When the
** new level or an image fails to load, the player stays where they are.
** The fog of the level left is lost.
*/
int           take_stairs(t_game *game)
{
  const t_mech *stairs;
  t_level     next;
  t_sdl       images;

  stairs = &game->level.mechs[game->level.exit];
  game->level.exit = -1;
  SDL_zero(images);
  if (load_level(&next, stairs->level_file) != 0
      || load_textures(&images, &next) != 0
      || load_sprite_textures(&images, &next) != 0)
  {
    fprintf(stderr, "The stairs to %s are blocked\n", stairs->level_file);
    free_level_textures(&images);
    free_level(&next);
    return (-1);
  }
  if (can_stand(&next, stairs->dest_x, stairs->dest_y))
    place_player(&game->player, &next, stairs->dest_x, stairs->dest_y,
                 stairs->dest_facing);
  else
  {
    fprintf(stderr, "The stairs lead to (%d, %d), not a floor of %s\n",
            stairs->dest_x, stairs->dest_y, stairs->level_file);
    init_player(&game->player, &next);
  }
  free_level_textures(&game->sdl);
  free_level(&game->level);
  game->level = next;
  game->sdl.textures = images.textures;
  game->sdl.nb_textures = images.nb_textures;
  game->sdl.sprite_tex = images.sprite_tex;
  game->sdl.nb_sprite_tex = images.nb_sprite_tex;
  return (0);
}

/*
** Whether the screen point (x, y) is on what can be used in front of the
** player (see can_use). A door's panel is a cell wide and a cell tall,
** across the middle of the next cell, so it projects like a sprite at the
** center of that cell (see project_prop in sprite.c); the whole frame of
** the door counts, open or not, so an open door can be clicked to close
** it. A lever is on the face of the next cell turned to the player, half
** a cell closer, in the LEVER_HIT middle part of it. Nothing can stand
** between the player and the next cell.
*/
bool          view_use_at(const t_level *level, const t_player *player,
                          float x, float y)
{
  double      sx;
  double      sy;
  double      det;
  double      depth;
  double      center;
  double      half_w;
  double      half_h;
  double      part;

  if (!can_use(player, level))
    return (false);
  part = 1;
  sx = player->cell_x + 0.5 + g_front_x[player->facing] - player->pos_x;
  sy = player->cell_y + 0.5 + g_front_y[player->facing] - player->pos_y;
  if (front_lever(player, level))
  {
    sx -= g_front_x[player->facing] * 0.5;
    sy -= g_front_y[player->facing] * 0.5;
    part = LEVER_HIT;
  }
  det = player->plane_x * player->dir_y - player->dir_x * player->plane_y;
  if (det == 0)
    return (false);
  depth = (player->plane_x * sy - player->plane_y * sx) / det;
  if (depth <= 0)
    return (false);
  center = WIN_X / 2.0 * (1 + (player->dir_y * sx - player->dir_x * sy)
                          / det / depth);
  half_w = part * WIN_X / (4 * fabs(det) * depth);
  half_h = part * WIN_Y / (2 * depth);
  return (fabs(x - center) <= half_w && fabs(y - WIN_Y / 2.0) <= half_h);
}
