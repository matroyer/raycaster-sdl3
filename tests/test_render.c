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
  if (load_textures(&game->sdl, &game->level) != 0
      || load_sprite_textures(&game->sdl, &game->level) != 0
      || load_minimap_icons(&game->sdl) != 0)
    return (-1);
  return (0);
}

static void   free_game(t_game *game)
{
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
      game.player.facing = facing;
      game.player.to_angle = facing * SDL_PI_D / 2;
      game.player.dir_x = cos(game.player.to_angle);
      game.player.dir_y = sin(game.player.to_angle);
      game.player.plane_x = PLANE_LEN * game.player.dir_y;
      game.player.plane_y = -PLANE_LEN * game.player.dir_x;
      render_scene(&game);
      draw_minimap(&game);
      render_scene(&game);
      draw_full_map(&game);
    }
    // The scene is lit around the player: the bottom center is not black
    render_scene(&game);
    CHECK(game.sdl.buffer[(WIN_Y - 1) * WIN_X + WIN_X / 2] != 0);
  }
  free_game(&game);
}

/*
** Renders the level's start view with and without its props and returns
** whether the buffers differ; *center tells whether the middle column
** differs.
*/
static bool   props_change_view(const char *text, bool *center)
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
** narrower than the wall in front of it).
*/
static void   test_zbuffer(void)
{
  static const char *head =
    "texture w pics/concrete_wall.png\ntexture f pics/cobblestones.png\n"
    "floor . f f\nwall 1 w\n"
    "sprite pillar pics/sprites/pillar.png solid\n"
    "sprite barrel pics/sprites/barrel.png solid\n"
    "prop P . pillar\nprop B . barrel\nstart 4 2 n\nmap\n";
  char        *text;
  bool        center;

  if (SDL_asprintf(&text, "%s11111\n1...1\n1.B.1\n1...1\n1...1\n11111\n", head) < 0)
    return;
  CHECK(props_change_view(text, &center));
  CHECK(center);
  SDL_free(text);
  if (SDL_asprintf(&text, "%s11111\n1.P.1\n1.1.1\n1...1\n1...1\n11111\n", head) < 0)
    return;
  CHECK(!props_change_view(text, &center));
  SDL_free(text);
}

void          test_render(void)
{
  test_smoke();
  test_zbuffer();
}
