/*
** mechanism.c
*/

#include "raycaster.h"

/*
** The things of the level the player acts on. A door slides open or
** closed at a constant speed, a full slide taking DOOR_ANIM_NS: it is
** toggled from wherever it is, so toggling it halfway makes it slide back.
** The player uses (Space or E) what they look at, within USE_REACH: a
** door that is not linked, and whose key they hold if it has one, or a lever. Levers and plates toggle their targets: doors slide the other
** way, secret walls open for good. Plates, teleporters and stairs act
** when the player enters them (see player.c); stairs leave it to the
** main loop to change level (take_stairs).
*/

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
** Whether the player's square touches cell (x, y), counting the cells as
** can_occupy does: an edge right on a cell's near border touches it.
*/
static bool   player_in(const t_player *player, int x, int y)
{
  return (floor(player->pos_x - PLAYER_RADIUS) <= x
          && floor(player->pos_x + PLAYER_RADIUS) >= x
          && floor(player->pos_y - PLAYER_RADIUS) <= y
          && floor(player->pos_y + PLAYER_RADIUS) >= y);
}

/*
** Makes the door slide the other way from where it is, at the time now.
** A door does not close on the player, even partly in it. Returns whether
** it toggled.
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
** The cell the player looks at: the first cell after theirs, along their
** direction, that is not a floor (a door, open or not, or a wall), if it
** starts within USE_REACH of them, or NULL. A solid sprite on the way
** hides what is behind it: NULL too. Walks the grid like
** perform_dda in render.c.
*/
t_cell        *aimed_cell(const t_player *player, const t_level *level)
{
  double      delta_x;
  double      delta_y;
  double      side_x;
  double      side_y;
  double      dist;
  t_cell      *cell;
  int         map_x;
  int         map_y;

  map_x = player->cell_x;
  map_y = player->cell_y;
  delta_x = player->dir_x == 0 ? INFINITY : fabs(1 / player->dir_x);
  delta_y = player->dir_y == 0 ? INFINITY : fabs(1 / player->dir_y);
  side_x = (player->dir_x < 0 ? player->pos_x - map_x
            : map_x + 1.0 - player->pos_x) * delta_x;
  side_y = (player->dir_y < 0 ? player->pos_y - map_y
            : map_y + 1.0 - player->pos_y) * delta_y;
  while (true)
  {
    if (side_x < side_y)
    {
      dist = side_x;
      side_x += delta_x;
      map_x += player->dir_x < 0 ? -1 : 1;
    }
    else
    {
      dist = side_y;
      side_y += delta_y;
      map_y += player->dir_y < 0 ? -1 : 1;
    }
    if (dist > USE_REACH)
      return (NULL);
    cell = level_cell(level, map_x, map_y);
    if (!cell || cell->type != CELL_FLOOR)
      return (cell);
    if (cell->sprite >= 0 && level->sprite_solid[cell->sprite])
      return (NULL);
  }
}

/*
** The door the player looks at (see aimed_cell), or NULL.
*/
t_door        *front_door(const t_player *player, const t_level *level)
{
  const t_cell *cell;

  cell = aimed_cell(player, level);
  if (!cell || cell->type != CELL_DOOR)
    return (NULL);
  return (&level->doors[cell->door]);
}

/*
** The lever the player looks at (see aimed_cell), or NULL.
*/
t_mech        *front_lever(const t_player *player, const t_level *level)
{
  const t_cell *cell;

  cell = aimed_cell(player, level);
  if (!cell || cell->mech < 0 || level->mechs[cell->mech].type != MECH_LEVER)
    return (NULL);
  return (&level->mechs[cell->mech]);
}

/*
** Whether the player can use door directly: no lever or plate drives it,
** and they hold its key, if it has one.
*/
static bool   door_usable(const t_player *player, const t_door *door)
{
  return (!door->linked && (player->stats.keys & door->key) == door->key);
}

/*
** Whether the player looks at something to use: a door they can open (see
** door_usable), or a lever.
*/
bool          can_use(const t_player *player, const t_level *level)
{
  const t_door *door;

  door = front_door(player, level);
  return ((door && door_usable(player, door)) || front_lever(player, level));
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
** so the lever and its doors stay in step. Returns whether it triggered.
*/
bool          trigger_mech(t_level *level, t_mech *mech, const t_player *player,
                           Uint64 now)
{
  t_cell      *cell;

  if (target_blocked(level, mech, player, now))
    return (false);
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
  return (true);
}

/*
** Uses what the player looks at, at the time now (see can_use).
*/
void          use_front(t_player *player, t_level *level, Uint64 now)
{
  t_door      *door;
  t_mech      *lever;

  door = front_door(player, level);
  lever = front_lever(player, level);
  if (door && door_usable(player, door))
    toggle_door(level, door, player, now);
  else if (lever)
    trigger_mech(level, lever, player, now);
}

/*
** Removes the pickup of cell (x, y): its item and sprite go from the cell,
** and its prop from the level (the last prop takes its place; draw_sprites
** sorts them again every frame).
*/
void          remove_pickup(t_level *level, int x, int y)
{
  t_cell      *cell;

  cell = level_cell(level, x, y);
  if (!cell || cell->item == PICKUP_NONE)
    return;
  cell->item = PICKUP_NONE;
  cell->sprite = -1;
  for (int i = 0; i < level->nb_props; i++)
    if ((int)level->props[i].x == x && (int)level->props[i].y == y)
    {
      level->props[i] = level->props[--level->nb_props];
      return;
    }
}

/*
** Frees the pickups remembered as taken in the levels left.
*/
void          free_taken(t_game *game)
{
  for (int i = 0; i < game->nb_taken; i++)
    SDL_free(game->taken[i].level);
  SDL_free(game->taken);
  game->taken = NULL;
  game->nb_taken = 0;
}

/*
** Remembers the pickups taken in the level the player is leaving (see
** t_taken), and drops from the level they arrive in those they took
** before. A pickup that cannot be remembered, for lack of memory, comes
** back.
*/
static void   swap_taken(t_game *game, t_level *next)
{
  t_taken     *taken;

  for (int i = 0; i < game->level.nb_taken; i++)
  {
    taken = SDL_realloc(game->taken, (game->nb_taken + 1) * sizeof(t_taken));
    if (!taken)
      break;
    game->taken = taken;
    game->taken[game->nb_taken].level = SDL_strdup(game->level.name);
    game->taken[game->nb_taken].cell = game->level.taken[i];
    if (game->taken[game->nb_taken].level)
      game->nb_taken++;
  }
  for (int i = 0; i < game->nb_taken && next->name; i++)
    if (SDL_strcmp(game->taken[i].level, next->name) == 0)
      remove_pickup(next, game->taken[i].cell / next->size_y,
                    game->taken[i].cell % next->size_y);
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
  if (cell_walkable(&next, stairs->dest_x, stairs->dest_y))
    place_player(&game->player, &next, stairs->dest_x, stairs->dest_y,
                 stairs->dest_facing);
  else
  {
    fprintf(stderr, "The stairs lead to (%d, %d), not a floor of %s\n",
            stairs->dest_x, stairs->dest_y, stairs->level_file);
    place_player(&game->player, &next, next.start_x, next.start_y,
                 next.start_facing);
  }
  swap_taken(game, &next);
  free_level_textures(&game->sdl);
  free_level(&game->level);
  game->level = next;
  game->sdl.textures = images.textures;
  game->sdl.nb_textures = images.nb_textures;
  game->sdl.sprite_tex = images.sprite_tex;
  game->sdl.nb_sprite_tex = images.nb_sprite_tex;
  return (0);
}
