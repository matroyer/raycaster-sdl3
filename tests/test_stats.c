/*
** test_stats.c
*/

#include "test.h"

// A corridor of pickups east of the start: a medkit h, ammo a, a treasure
// of 500 t and a gold key k
#define PICKUPS  "item h . plant health 25\nitem a . plant ammo\n"          \
                 "item t . plant treasure 500\nitem k . plant gold_key\n"   \
                 "start 1 1 e\nmap\n1111111111\n1.hatk...1\n1111111111\n"

// A gold door and a silver one, the player south of the gold one, facing it
#define LOCKS    "door G . t gold\ndoor S . t silver\nstart 3 2 n\nmap\n"  \
                 "11111111\n1...1..1\n11G11S11\n1...1..1\n11111111\n"

// A frame time of the bar's tests
#define T0       ((Uint64)1000000000)

/*
** Moves the player n times by (dx, dy).
*/
static void   walk(t_player *player, t_level *level, int n, double dx, double dy)
{
  for (int i = 0; i < n; i++)
    move_player(player, level, dx, dy, T0);
}

/*
** The starting stats, and what each pickup does: it is taken only when it
** helps, and health and ammunition stop at their maximum.
*/
static void   test_pick_up(void)
{
  t_stats     stats;

  init_stats(&stats);
  CHECK_INT(stats.health, MAX_HEALTH);
  CHECK_INT(stats.ammo, START_AMMO);
  CHECK_INT(stats.score, 0);
  CHECK_INT(stats.lives, START_LIVES);
  CHECK_INT(stats.keys, 0);
  // Full health: the medkit stays where it is
  CHECK(!pick_up(&stats, PICKUP_HEALTH, 25));
  CHECK_INT(stats.health, MAX_HEALTH);
  stats.health = 40;
  CHECK(pick_up(&stats, PICKUP_HEALTH, 25));
  CHECK_INT(stats.health, 65);
  CHECK(pick_up(&stats, PICKUP_HEALTH, 90));
  CHECK_INT(stats.health, MAX_HEALTH);
  CHECK(pick_up(&stats, PICKUP_AMMO, 8));
  CHECK_INT(stats.ammo, START_AMMO + 8);
  CHECK(pick_up(&stats, PICKUP_AMMO, 1000));
  CHECK_INT(stats.ammo, MAX_AMMO);
  CHECK(!pick_up(&stats, PICKUP_AMMO, 8));
  CHECK(pick_up(&stats, PICKUP_TREASURE, 100));
  CHECK(pick_up(&stats, PICKUP_TREASURE, 250));
  CHECK_INT(stats.score, 350);
  CHECK(pick_up(&stats, PICKUP_KEY_SILVER, 0));
  CHECK_INT(stats.keys, KEY_SILVER);
  CHECK(pick_up(&stats, PICKUP_KEY_GOLD, 0));
  CHECK_INT(stats.keys, KEY_GOLD | KEY_SILVER);
  CHECK(!pick_up(&stats, PICKUP_NONE, 5));
}

/*
** Walking onto pickups: a medkit is left alone at full health, then taken
** when hurt, and its sprite goes from the cell and from the level's props.
*/
static void   test_walk_items(void)
{
  t_level     level;
  t_player    player;

  if (parse_text(&level, PICKUPS) != 0)
  {
    check_failed(__FILE__, __LINE__, "the pickups do not parse");
    free_level(&level);
    return;
  }
  init_player(&player, &level);
  CHECK_INT(level.nb_props, 4);
  // Five steps of 0.2 would stop on the border of the next cell
  walk(&player, &level, 6, 0, 0.2);
  CHECK_INT(player.cell_y, 2);
  CHECK_INT(player.stats.health, MAX_HEALTH);
  CHECK_INT(level.nb_props, 4);
  CHECK(level_cell(&level, 1, 2)->sprite >= 0);
  // Back and onto it again, hurt
  walk(&player, &level, 5, 0, -0.2);
  player.stats.health = 50;
  walk(&player, &level, 5, 0, 0.2);
  CHECK_INT(player.stats.health, 75);
  CHECK_INT(level.nb_props, 3);
  CHECK_INT(level_cell(&level, 1, 2)->sprite, -1);
  CHECK_INT(level_cell(&level, 1, 2)->item, PICKUP_NONE);
  for (int i = 0; i < level.nb_props; i++)
    CHECK(!((int)level.props[i].x == 1 && (int)level.props[i].y == 2));
  // The rest of the corridor
  walk(&player, &level, 5, 0, 0.2);
  CHECK_INT(player.stats.ammo, START_AMMO + 8);
  walk(&player, &level, 5, 0, 0.2);
  CHECK_INT(player.stats.score, 500);
  walk(&player, &level, 5, 0, 0.2);
  CHECK_INT(player.stats.keys, KEY_GOLD);
  CHECK_INT(level.nb_props, 0);
  // Nothing left to take: walking back changes nothing
  walk(&player, &level, 20, 0, -0.2);
  CHECK_INT(player.stats.score, 500);
  CHECK_INT(player.stats.ammo, START_AMMO + 8);
  free_level(&level);
}

/*
** A locked door opens only for the key of its color, which a player who
** has none cannot use, and which other keys do not replace.
*/
static void   test_locks(void)
{
  t_level     level;
  t_player    player;
  t_door      *door;

  if (parse_text(&level, LOCKS) != 0)
  {
    check_failed(__FILE__, __LINE__, "the locked doors do not parse");
    free_level(&level);
    return;
  }
  init_player(&player, &level);
  door = &level.doors[0];
  CHECK_INT(door->key, KEY_GOLD);
  CHECK_INT(level.doors[1].key, KEY_SILVER);
  CHECK(front_door(&player, &level) == door);
  CHECK(!can_use(&player, &level));
  player_use(&player, &level, T0);
  CHECK(!door->target);
  player.stats.keys = KEY_SILVER;
  CHECK(!can_use(&player, &level));
  player_use(&player, &level, T0);
  CHECK(!door->target);
  player.stats.keys = KEY_GOLD;
  CHECK(can_use(&player, &level));
  player_use(&player, &level, T0);
  CHECK(door->target);
  // An ordinary door needs no key
  CHECK_INT(level_cell(&level, 2, 2)->amount, 0);
  free_level(&level);
}

/*
** The face looks one of three ways, changing with time, hurts one level more
** every FACE_HEALTH_STEP health points, and is dead without health.
*/
static void   test_face(void)
{
  bool        seen[FACE_LOOKS];

  CHECK_INT(face_image(0, 0), FACE_DEAD);
  CHECK_INT(face_image(-5, 3 * FACE_NS), FACE_DEAD);
  SDL_zeroa(seen);
  for (int t = 0; t < 200; t++)
  {
    int       face;

    face = face_image(MAX_HEALTH, (Uint64)t * FACE_NS);
    CHECK(face >= 0 && face < FACE_LOOKS);
    if (face >= 0 && face < FACE_LOOKS)
      seen[face] = true;
    // Stable within one FACE_NS
    CHECK_INT(face_image(MAX_HEALTH, (Uint64)t * FACE_NS + FACE_NS - 1), face);
    // The same look, one level of injury lower
    CHECK_INT(face_image(MAX_HEALTH - FACE_HEALTH_STEP, (Uint64)t * FACE_NS), face + FACE_LOOKS);
  }
  for (int i = 0; i < FACE_LOOKS; i++)
    CHECK(seen[i]);
  CHECK_INT(face_image(1, 0) / FACE_LOOKS, FACE_LEVELS - 1);
  CHECK_INT(face_image(MAX_HEALTH - FACE_HEALTH_STEP + 1, 0) / FACE_LOOKS, 0);
  CHECK_INT(face_image(MAX_HEALTH - FACE_HEALTH_STEP, 0) / FACE_LOOKS, 1);
}

/*
** The status bar covers exactly the rows under the 3D view, and shows the
** stats: other numbers or keys change its pixels. Odd values must not
** overflow.
*/
static void   test_hud(void)
{
  t_game      game;
  Uint32      *plain;
  size_t      size;

  SDL_zero(game);
  size = (size_t)WIN_X * WIN_Y * sizeof(Uint32);
  game.sdl.buffer = SDL_calloc(WIN_X * WIN_Y, sizeof(Uint32));
  plain = SDL_malloc(size);
  if (!game.sdl.buffer || !plain || load_hud_images(&game.sdl) != 0)
  {
    check_failed(__FILE__, __LINE__, "the HUD images do not load");
    SDL_free(plain);
    free_textures(&game.sdl);
    SDL_free(game.sdl.buffer);
    return;
  }
  init_stats(&game.player.stats);
  draw_border(&game.sdl);
  draw_hud(&game, 0);
  // The view's border in the color of the bar's corner, the view untouched
  // inside it, the bar's own pixels in its corner
  CHECK_INT(game.sdl.buffer[0], game.sdl.hud_bar[0]);
  CHECK_INT(game.sdl.buffer[(VIEW_H - 1) * WIN_X + WIN_X - 1], game.sdl.hud_bar[0]);
  CHECK_INT(game.sdl.buffer[HUD_BORDER * WIN_X + HUD_BORDER], HUD_EDGE_DARK);
  CHECK_INT(game.sdl.buffer[(VIEW_H - 1) * WIN_X + WIN_X / 2], HUD_EDGE_LIGHT);
  CHECK_INT(game.sdl.buffer[(VIEW_H / 2) * WIN_X + WIN_X - HUD_BORDER - 1], HUD_EDGE_LIGHT);
  CHECK_INT(game.sdl.buffer[(HUD_BORDER + HUD_EDGE) * WIN_X + HUD_BORDER + HUD_EDGE], 0);
  CHECK_INT(game.sdl.buffer[(VIEW_H / 2) * WIN_X + WIN_X / 2], 0);
  CHECK_INT(game.sdl.buffer[VIEW_H * WIN_X], game.sdl.hud_bar[0]);
  CHECK_INT(game.sdl.buffer[(WIN_Y - 1) * WIN_X + WIN_X - 1], game.sdl.hud_bar[HUD_H * WIN_X - 1]);
  SDL_memcpy(plain, game.sdl.buffer, size);
  game.player.stats.score = 8888;
  draw_border(&game.sdl);
  draw_hud(&game, 0);
  CHECK(SDL_memcmp(plain, game.sdl.buffer, size) != 0);
  init_stats(&game.player.stats);
  draw_border(&game.sdl);
  draw_hud(&game, 0);
  CHECK(SDL_memcmp(plain, game.sdl.buffer, size) == 0);
  game.player.stats.keys = KEY_GOLD;
  draw_border(&game.sdl);
  draw_hud(&game, 0);
  CHECK(SDL_memcmp(plain, game.sdl.buffer, size) != 0);
  init_stats(&game.player.stats);
  game.player.stats.health = 30;
  draw_border(&game.sdl);
  draw_hud(&game, 0);
  CHECK(SDL_memcmp(plain, game.sdl.buffer, size) != 0);
  game.player.stats.keys = KEY_GOLD | KEY_SILVER;
  game.player.stats.score = SDL_MAX_SINT32;
  game.player.stats.ammo = -5;
  draw_border(&game.sdl);
  draw_hud(&game, 0);
  SDL_free(plain);
  free_textures(&game.sdl);
  SDL_free(game.sdl.buffer);
}

void          test_stats(void)
{
  test_pick_up();
  test_walk_items();
  test_locks();
  test_face();
  test_hud();
}
