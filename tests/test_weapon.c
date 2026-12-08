/*
** test_weapon.c
*/

#include "test.h"

// A time far from 0, and one frame of the weapon's animation
#define T0        ((Uint64)1000000000)
#define FRAME     WEAPON_FRAME_NS

/*
** Firing costs one ammunition, needs some, and waits FIRE_NS between two
** shots.
*/
static void   test_fire(void)
{
  t_level     level;
  t_player    player;

  if (parse_text(&level, "start 1 1 e\nmap\n111\n1.1\n111\n") != 0)
  {
    check_failed(__FILE__, __LINE__, "the test level does not parse");
    free_level(&level);
    return;
  }
  init_player(&player, &level);
  CHECK(!player.weapon.shot);
  CHECK(fire_weapon(&player, T0));
  CHECK_INT(player.stats.ammo, START_AMMO - 1);
  CHECK(player.weapon.shot && player.weapon.shot_time == T0);
  // Too soon, then on time
  CHECK(!fire_weapon(&player, T0 + FIRE_NS / 2));
  CHECK(!fire_weapon(&player, T0 + FIRE_NS - 1));
  CHECK_INT(player.stats.ammo, START_AMMO - 1);
  CHECK(fire_weapon(&player, T0 + FIRE_NS));
  CHECK_INT(player.stats.ammo, START_AMMO - 2);
  CHECK(player.weapon.shot_time == T0 + FIRE_NS);
  // Out of ammunition: nothing, whatever the time
  player.stats.ammo = 1;
  CHECK(fire_weapon(&player, T0 + 10 * (Uint64)FIRE_NS));
  CHECK_INT(player.stats.ammo, 0);
  CHECK(!fire_weapon(&player, T0 + 20 * (Uint64)FIRE_NS));
  CHECK_INT(player.stats.ammo, 0);
  CHECK(player.weapon.shot_time == T0 + 10 * (Uint64)FIRE_NS);
  free_level(&level);
}

/*
** The animation: at rest before the first shot and after the last frame,
** one frame per WEAPON_FRAME_NS in between.
*/
static void   test_frames(void)
{
  t_player    player;

  SDL_zero(player);
  CHECK_INT(weapon_frame(&player, T0), 0);
  player.stats.ammo = 5;
  CHECK(fire_weapon(&player, T0));
  CHECK_INT(weapon_frame(&player, T0), 1);
  CHECK_INT(weapon_frame(&player, T0 + FRAME - 1), 1);
  CHECK_INT(weapon_frame(&player, T0 + FRAME), 2);
  CHECK_INT(weapon_frame(&player, T0 + (WEAPON_FRAMES - 2) * FRAME), WEAPON_FRAMES - 1);
  CHECK_INT(weapon_frame(&player, T0 + (WEAPON_FRAMES - 1) * FRAME), 0);
  CHECK_INT(weapon_frame(&player, T0 + FIRE_NS), 0);
  CHECK_INT(weapon_frame(&player, T0 - 1), 0);
}

/*
** How far a shot goes, from the player's position: it stops at walls,
** closed doors and solid sprites, not at plants or open doors, and at the
** level's edge.
*/
static void   check_range(const char *body, double range)
{
  t_level     level;
  t_player    player;

  if (parse_text(&level, body) != 0)
    check_failed(__FILE__, __LINE__, "the test level does not parse");
  else
  {
    init_player(&player, &level);
    CHECK_NEAR(shot_range(&player, &level), range, 1e-9);
  }
  free_level(&level);
}

static void   test_range(void)
{
  t_level     level;
  t_player    player;

  check_range("start 1 1 e\nmap\n1111111\n1.....1\n1111111\n", 4.5);
  check_range("start 1 1 e\nmap\n11111111\n1..P...1\n11111111\n", 1.5);
  check_range("start 1 1 e\nmap\n11111111\n1..p...1\n11111111\n", 5.5);
  // Closed door, then open
  if (parse_text(&level, "start 1 1 e\nmap\n11111111\n1..D...1\n11111111\n") == 0)
  {
    init_player(&player, &level);
    CHECK_NEAR(shot_range(&player, &level), 1.5, 1e-9);
    level.doors[0].target = true;
    level.doors[0].open = 0.5;
    CHECK_NEAR(shot_range(&player, &level), 1.5, 1e-9);
    level.doors[0].open = 1;
    CHECK_NEAR(shot_range(&player, &level), 5.5, 1e-9);
  }
  else
    check_failed(__FILE__, __LINE__, "the door level does not parse");
  free_level(&level);
  // No border: the edge of the level, straight and across
  check_range("start 0 0 e\nmap\n.....\n", 4.5);
  if (parse_text(&level, "start 2 2 s\nmap\n.....\n.....\n.....\n.....\n.....\n") == 0)
  {
    init_player(&player, &level);
    CHECK_NEAR(shot_range(&player, &level), 2.5, 1e-9);
    turn_player(&player, SDL_PI_D / 4);
    CHECK_NEAR(shot_range(&player, &level), 2.5 / cos(SDL_PI_D / 4), 1e-9);
    turn_player(&player, SDL_PI_D / 2);
    CHECK_NEAR(shot_range(&player, &level), 2.5 / cos(SDL_PI_D / 4), 1e-9);
  }
  else
    check_failed(__FILE__, __LINE__, "the open level does not parse");
  free_level(&level);
}

/*
** The weapon is drawn in its rectangle at the bottom center of the view and
** nowhere else, and its frame changes with the shot.
*/
static void   test_draw(void)
{
  t_game      game;
  Uint32      *rest;
  int         x0;
  int         y0;
  bool        outside;

  SDL_zero(game);
  game.sdl.buffer = SDL_malloc((size_t)WIN_X * WIN_Y * sizeof(Uint32));
  rest = SDL_malloc((size_t)WIN_X * WIN_Y * sizeof(Uint32));
  if (!game.sdl.buffer || !rest || load_hud_images(&game.sdl) != 0)
  {
    check_failed(__FILE__, __LINE__, "the weapon images do not load");
    SDL_free(rest);
    free_textures(&game.sdl);
    SDL_free(game.sdl.buffer);
    return;
  }
  for (int i = 0; i < WIN_X * WIN_Y; i++)
    game.sdl.buffer[i] = 0x00123456;
  draw_weapon(&game, T0);
  SDL_memcpy(rest, game.sdl.buffer, (size_t)WIN_X * WIN_Y * sizeof(Uint32));
  x0 = (WIN_X - WEAPON_W) / 2;
  y0 = VIEW_H - WEAPON_H;
  outside = false;
  for (int y = 0; y < WIN_Y; y++)
    for (int x = 0; x < WIN_X; x++)
      if ((x < x0 || x >= x0 + WEAPON_W || y < y0 || y >= VIEW_H) && rest[y * WIN_X + x] != 0x00123456)
        outside = true;
  CHECK(!outside);
  // The weapon draws something at rest, and something else mid-shot
  CHECK(rest[(VIEW_H - 1) * WIN_X + WIN_X / 2] != 0x00123456);
  game.player.stats.ammo = 3;
  CHECK(fire_weapon(&game.player, T0));
  for (int i = 0; i < WIN_X * WIN_Y; i++)
    game.sdl.buffer[i] = 0x00123456;
  draw_weapon(&game, T0 + 1);
  CHECK(SDL_memcmp(rest, game.sdl.buffer, (size_t)WIN_X * WIN_Y * sizeof(Uint32)) != 0);
  SDL_free(rest);
  free_textures(&game.sdl);
  SDL_free(game.sdl.buffer);
}

void          test_weapon(void)
{
  test_fire();
  test_frames();
  test_range();
  test_draw();
}
