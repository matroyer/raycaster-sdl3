/*
** test_render.c
*/

#include "test.h"

/*
** Renders without a window: only the buffer and the images are needed.
*/
static int    load_game(t_game *game, const char *text)
{
  SDL_zerop(game);
  game->sdl.buffer = SDL_calloc(WIN_X * WIN_Y, sizeof(Uint32));
  if (!game->sdl.buffer)
    return (-1);
  if (text && parse_level(&game->level, "render", text) != 0)
    return (-1);
  if (!text && load_level(&game->level, LEVEL_FILE) != 0)
    return (-1);
  init_player(&game->player, &game->level);
  if (load_textures(&game->sdl, &game->level) != 0 || load_sprite_textures(&game->sdl, &game->level) != 0 || load_minimap_icons(&game->sdl) != 0)
    return (-1);
  return (0);
}

static void   free_game(t_game *game)
{
  free_taken(game);
  free_textures(&game->sdl);
  free_level(&game->level);
  SDL_free(game->sdl.buffer);
}

/*
** The real level, from its start: every image it uses loads, and the
** scene, the minimap and the full screen map draw without a crash (ASan
** watches every buffer access).
*/
static void   test_smoke(void)
{
  t_game      game;

  if (load_game(&game, NULL) != 0)
    check_failed(__FILE__, __LINE__, "the level or its images do not load");
  else
  {
    CHECK_INT(game.sdl.nb_textures, game.level.nb_textures);
    CHECK_INT(game.sdl.nb_sprite_tex, game.level.nb_sprites);
    for (int facing = 0; facing < 4; facing++)
    {
      turn_player(&game.player, SDL_PI_D / 2 + 0.1 * facing);
      render_scene(&game);
      draw_minimap(&game);
      render_scene(&game);
      draw_full_map(&game);
    }
    // The scene is lit around the player: the bottom center of the view is
    // not black, and the rows of the status bar are left alone
    for (int i = VIEW_H * WIN_X; i < WIN_X * WIN_Y; i++)
      game.sdl.buffer[i] = 0xDEADBEEF;
    render_scene(&game);
    CHECK(game.sdl.buffer[(VIEW_H - 1) * WIN_X + WIN_X / 2] != 0);
    for (int i = VIEW_H * WIN_X; i < WIN_X * WIN_Y; i++)
      if (game.sdl.buffer[i] != 0xDEADBEEF)
      {
        check_failed(__FILE__, __LINE__, "the scene wrote in the status bar");
        break;
      }
  }
  free_game(&game);
}

/*
** Renders the level's start view, the player moved forward by forward
** cells, with and without its props, its doors open by door_open, and
** returns whether the buffers differ; *center tells whether the middle
** column differs.
*/
static bool   props_change_view(const char *text, double door_open, double forward, bool *center)
{
  t_game      game;
  Uint32      *without;
  int         nb_props;
  bool        changed;

  SDL_zero(game);
  changed = false;
  *center = false;
  without = SDL_malloc(WIN_X * WIN_Y * sizeof(Uint32));
  if (!without || load_game(&game, text) != 0)
    check_failed(__FILE__, __LINE__, "the render level does not load");
  else
  {
    for (int i = 0; i < game.level.nb_doors; i++)
      game.level.doors[i].open = door_open;
    game.player.pos_x += forward * game.player.dir_x;
    game.player.pos_y += forward * game.player.dir_y;
    game.player.cell_x = (int)floor(game.player.pos_x);
    game.player.cell_y = (int)floor(game.player.pos_y);
    nb_props = game.level.nb_props;
    game.level.nb_props = 0;
    render_scene(&game);
    SDL_memcpy(without, game.sdl.buffer, WIN_X * WIN_Y * sizeof(Uint32));
    game.level.nb_props = nb_props;
    render_scene(&game);
    for (int i = 0; i < WIN_X * WIN_Y; i++)
      if (game.sdl.buffer[i] != without[i])
      {
        changed = true;
        if (i % WIN_X == WIN_X / 2)
          *center = true;
      }
  }
  free_game(&game);
  SDL_free(without);
  return (changed);
}

/*
** The z-buffer, with two sprites straight ahead of the player at (4, 2),
** looking north: a barrel in the open is drawn in the middle of the view,
** a pillar right behind a wall is hidden entirely (the pillar's image is
** narrower than the wall in front of it). A barrel behind a door is hidden
** while it is closed, and seen through it once it is open, also from
** inside the door's cell.
*/
static void   test_zbuffer(void)
{
  static const char *head = "texture w assets/textures/concrete_wall.png\ntexture f assets/textures/cobblestones.png\n"
    "floor . f f\nwall 1 w\n"
    "sprite pillar assets/sprites/pillar.png solid\n"
    "sprite barrel assets/sprites/barrel.png solid\n"
    "prop P . pillar\nprop B . barrel\ntexture d assets/textures/door.png\n"
    "door D . d\nstart 4 2 n\nmap\n";
  char        *text;
  bool        center;

  if (SDL_asprintf(&text, "%s11111\n1...1\n1.B.1\n1...1\n1...1\n11111\n", head) < 0)
    return;
  CHECK(props_change_view(text, 0, 0, &center));
  CHECK(center);
  SDL_free(text);
  if (SDL_asprintf(&text, "%s11111\n1.P.1\n1.1.1\n1...1\n1...1\n11111\n", head) < 0)
    return;
  CHECK(!props_change_view(text, 0, 0, &center));
  SDL_free(text);
  if (SDL_asprintf(&text, "%s11111\n1.B.1\n11D11\n1...1\n1...1\n11111\n", head) < 0)
    return;
  CHECK(!props_change_view(text, 0, 0, &center));
  CHECK(props_change_view(text, 1, 0, &center));
  CHECK(center);
  CHECK(props_change_view(text, 1, 2, &center));
  CHECK(center);
  SDL_free(text);
}

/*
** Largest difference of a color channel between the views with and without
** the props, with the player moved by back cells towards the south, and
** the number of pixels that differ.
*/
static int    props_max_diff(t_game *game, double back, int *changed)
{
  Uint32      *without;
  int         nb_props;
  int         diff;
  int         max;

  max = 0;
  *changed = 0;
  without = SDL_malloc(WIN_X * WIN_Y * sizeof(Uint32));
  if (!without)
    return (-1);
  game->player.pos_x = game->player.cell_x + 0.5 + back;
  nb_props = game->level.nb_props;
  game->level.nb_props = 0;
  render_scene(game);
  SDL_memcpy(without, game->sdl.buffer, WIN_X * WIN_Y * sizeof(Uint32));
  game->level.nb_props = nb_props;
  render_scene(game);
  for (int i = 0; i < WIN_X * WIN_Y; i++)
    for (int shift = 0; shift < 24; shift += 8)
    {
      diff = SDL_abs((int)((game->sdl.buffer[i] >> shift) & 0xFF) - (int)((without[i] >> shift) & 0xFF));
      max = SDL_max(max, diff);
      *changed += (diff != 0 && shift == 0);
    }
  SDL_free(without);
  return (max);
}

/*
** The fade of the sprites up close: a plant at (3, 2), right in front of
** the player in (4, 2) looking north, is at depth 1 + back when the player
** is moved back by back cells. It is drawn fully from SPRITE_FADE, faintly
** (a tenth of the way from SPRITE_NEAR to SPRITE_FADE: the opacity is linear
** in the depth) and not at all below SPRITE_NEAR.
*/
static void   test_fade(void)
{
  t_game      game;
  int         full;
  int         faint;
  int         changed;

  if (load_game(&game, "texture w assets/textures/concrete_wall.png\n" "texture f assets/textures/cobblestones.png\nfloor . f f\nwall 1 w\n" "sprite plant assets/sprites/plant.png\nprop p . plant\n" "start 4 2 n\nmap\n11111\n1...1\n1...1\n1.p.1\n1...1\n" "11111\n") != 0)
    check_failed(__FILE__, __LINE__, "the fade level does not load");
  else
  {
    full = props_max_diff(&game, SPRITE_FADE - 1 + 0.01, &changed);
    CHECK(changed > 0);
    faint = props_max_diff(&game, SPRITE_NEAR + (SPRITE_FADE - SPRITE_NEAR) / 10 - 1, &changed);
    CHECK(changed > 0);
    CHECK(faint * 4 < full);
    props_max_diff(&game, SPRITE_NEAR - 1 - 0.01, &changed);
    CHECK_INT(changed, 0);
  }
  free_game(&game);
}

/*
** Solid sprites do not fade: a pillar where a plant would be is drawn as
** strongly up close as from further away, even closer than SPRITE_NEAR
** (which the player can get at a grazing angle).
*/
static void   test_solid_near(void)
{
  t_game      game;
  int         full;
  int         near;
  int         changed;

  if (load_game(&game, "texture w assets/textures/concrete_wall.png\n" "texture f assets/textures/cobblestones.png\nfloor . f f\nwall 1 w\n" "sprite pillar assets/sprites/pillar.png solid\n" "prop P . pillar\nstart 4 2 n\nmap\n11111\n1...1\n1...1\n" "1.P.1\n1...1\n11111\n") != 0)
    check_failed(__FILE__, __LINE__, "the pillar level does not load");
  else
  {
    full = props_max_diff(&game, SPRITE_FADE - 1 + 0.01, &changed);
    CHECK(changed > 0);
    near = props_max_diff(&game, SPRITE_NEAR + (SPRITE_FADE - SPRITE_NEAR) / 10 - 1, &changed);
    CHECK(changed > 0);
    CHECK(near * 2 >= full);
    props_max_diff(&game, SPRITE_NEAR - 1 - 0.05, &changed);
    CHECK(changed > 0);
  }
  free_game(&game);
}

/*
** The index of the first stairs of the level, or -1.
*/
static int    find_stairs(const t_level *level)
{
  for (int i = 0; i < level->nb_mechs; i++)
    if (level->mechs[i].type == MECH_STAIRS)
      return (i);
  return (-1);
}

/*
** Draws the scene and both maps of the current level (ASan watches).
*/
static void   draw_all(t_game *game)
{
  render_scene(game);
  draw_minimap(game);
  render_scene(game);
  draw_full_map(game);
}

/*
** Down the stairs of level 1 to level 2 and back up: the level and its
** images are replaced and the player stands on the stairs' destination.
** Stairs to a missing level or a bad cell keep the player safe.
*/
static void   test_stairs(void)
{
  t_game      game;
  t_mech      *stairs;

  if (load_game(&game, NULL) != 0)
    check_failed(__FILE__, __LINE__, "the level does not load");
  else
  {
    // Walking onto the stairs sets the exit
    stairs = &game.level.mechs[find_stairs(&game.level)];
    place_player(&game.player, &game.level, stairs->x - 1, stairs->y, FACING_S);
    for (int i = 0; i < 3; i++)
      move_player(&game.player, &game.level, 0.2, 0, 0);
    CHECK_INT(game.level.exit, find_stairs(&game.level));
    CHECK_INT(take_stairs(&game), 0);
    CHECK_INT(game.level.exit, -1);
    CHECK_INT(game.level.size_x, 9);
    CHECK_INT(game.sdl.nb_textures, game.level.nb_textures);
    CHECK_INT(game.sdl.nb_sprite_tex, game.level.nb_sprites);
    CHECK_INT(game.player.cell_x, 1);
    CHECK_INT(game.player.cell_y, 2);
    CHECK_NEAR(game.player.angle, FACING_E * SDL_PI_D / 2, 1e-9);
    CHECK(level_cell(&game.level, 1, 2)->explored);
    draw_all(&game);
    // Back up
    game.level.exit = find_stairs(&game.level);
    CHECK_INT(take_stairs(&game), 0);
    CHECK_INT(game.level.size_x, 24);
    CHECK_INT(game.player.cell_x, 21);
    CHECK_INT(game.player.cell_y, 22);
    CHECK_NEAR(game.player.angle, FACING_N * SDL_PI_D / 2, 1e-9);
    draw_all(&game);
    // Blocked stairs: the level stays
    stairs = &game.level.mechs[find_stairs(&game.level)];
    SDL_free(stairs->level_file);
    stairs->level_file = SDL_strdup("levels/missing.txt");
    game.level.exit = find_stairs(&game.level);
    CHECK_INT(take_stairs(&game), -1);
    CHECK_INT(game.level.exit, -1);
    CHECK_INT(game.level.size_x, 24);
    CHECK_INT(game.player.cell_x, 21);
    // Stairs to a wall lead to the start
    SDL_free(stairs->level_file);
    stairs->level_file = SDL_strdup("levels/level2.txt");
    stairs->dest_x = 0;
    game.level.exit = find_stairs(&game.level);
    CHECK_INT(take_stairs(&game), 0);
    CHECK_INT(game.player.cell_x, game.level.start_x);
    CHECK_INT(game.player.cell_y, game.level.start_y);
  }
  free_game(&game);
}

/*
** A pickup taken stays taken when the player leaves the level and comes
** back, which reloads it from its file; the others are still there, and
** only a pickup that is taken counts.
*/
static void   test_taken(void)
{
  t_game      game;
  int         props;
  int         at;

  if (load_game(&game, NULL) != 0)
  {
    check_failed(__FILE__, __LINE__, "the level does not load");
    free_game(&game);
    return;
  }
  props = game.level.nb_props;
  at = -1;
  for (int i = 0; i < game.level.size_x * game.level.size_y; i++)
    if (game.level.cells[i].item == PICKUP_TREASURE)
      at = i;
  CHECK(at >= 0);
  if (at >= 0)
  {
    // Entering the treasure's cell from the one before it
    place_player(&game.player, &game.level, at / game.level.size_y, at % game.level.size_y, FACING_S);
    game.player.cell_x--;
    move_player(&game.player, &game.level, 0.01, 0, 0);
    CHECK_INT(game.player.stats.score, 100);
    CHECK_INT(game.level.nb_props, props - 1);
    // Down the stairs and back up
    game.level.exit = find_stairs(&game.level);
    CHECK_INT(take_stairs(&game), 0);
    game.level.exit = find_stairs(&game.level);
    CHECK_INT(take_stairs(&game), 0);
    CHECK_INT(game.level.nb_props, props - 1);
    CHECK_INT(game.level.cells[at].item, PICKUP_NONE);
    CHECK_INT(game.level.cells[at].sprite, -1);
    CHECK_INT(game.player.stats.score, 100);
    // Another pickup of the level is still there
    for (int i = 0; i < game.level.size_x * game.level.size_y; i++)
      if (i != at && game.level.cells[i].item != PICKUP_NONE)
        at = -2;
    CHECK_INT(at, -2);
  }
  free_game(&game);
}

/*
** The CRT effect on a plain image: the middle of the screen shows it
** unchanged, the corners are black (rounded off), the edges are darker
** than the middle, and the middle of each edge still shows the image (the
** bulge only takes the corners off).
*/
static void   test_crt(void)
{
  t_sdl       sdl;
  Uint32      color;

  SDL_zero(sdl);
  color = 0xC08040;
  sdl.buffer = SDL_malloc(WIN_X * WIN_Y * sizeof(Uint32));
  if (!sdl.buffer || init_crt(&sdl) != 0)
    check_failed(__FILE__, __LINE__, "the CRT effect does not initialize");
  else
  {
    for (int i = 0; i < WIN_X * WIN_Y; i++)
      sdl.buffer[i] = color;
    apply_crt(&sdl);
    CHECK_INT(sdl.crt_buffer[WIN_Y / 2 * WIN_X + WIN_X / 2], color);
    CHECK_INT(sdl.crt_buffer[0], 0);
    CHECK_INT(sdl.crt_buffer[WIN_X - 1], 0);
    CHECK_INT(sdl.crt_buffer[(WIN_Y - 1) * WIN_X], 0);
    CHECK_INT(sdl.crt_buffer[WIN_X * WIN_Y - 1], 0);
    CHECK(sdl.crt_buffer[WIN_Y / 2 * WIN_X] != 0);
    CHECK(sdl.crt_buffer[WIN_X / 2] != 0);
    CHECK((sdl.crt_buffer[WIN_Y / 2 * WIN_X] & 0xFF) < (color & 0xFF));
    // Rows are all lit alike: the scanlines are not in the image
    CHECK_INT(sdl.crt_buffer[(WIN_Y / 2 + 1) * WIN_X + WIN_X / 2], color);
    CHECK_INT(sdl.crt_buffer[(WIN_Y / 2 + 2) * WIN_X + WIN_X / 2], color);
    // Seen through the effect, a gradient keeps its direction
    for (int i = 0; i < WIN_X * WIN_Y; i++)
      sdl.buffer[i] = (i % WIN_X) * 255 / (WIN_X - 1);
    apply_crt(&sdl);
    CHECK((sdl.crt_buffer[WIN_Y / 2 * WIN_X + WIN_X / 4] & 0xFF) < (sdl.crt_buffer[WIN_Y / 2 * WIN_X + 3 * WIN_X / 4] & 0xFF));
  }
  SDL_free(sdl.buffer);
  free_crt(&sdl);
}

/*
** The scanlines keep their share of rows at any window size, in whole
** pixels: the pitch grows with the scale, every line has a thickness that
** leaves room between them.
*/
static void   test_scanlines(void)
{
  int         thickness;

  CHECK_INT(scanline_pitch(WIN_Y, &thickness), CRT_SCAN_PERIOD);
  CHECK_INT(thickness, 1);
  CHECK_INT(scanline_pitch(2 * WIN_Y, &thickness), 2 * CRT_SCAN_PERIOD);
  CHECK_INT(thickness, 2);
  CHECK_INT(scanline_pitch(WIN_Y / 2, &thickness), 2);
  CHECK_INT(thickness, 1);
  for (int h = WIN_Y / 2; h <= 4 * WIN_Y; h += 37)
  {
    int pitch = scanline_pitch(h, &thickness);
    CHECK(thickness >= 1 && thickness < pitch);
  }
}

void          test_render(void)
{
  test_crt();
  test_scanlines();
  test_smoke();
  test_zbuffer();
  test_fade();
  test_solid_near();
  test_stairs();
  test_taken();
}
