/*
** test_level.c
*/

#include "test.h"

static void   test_valid(void)
{
  t_level     level;

  CHECK_INT(parse_text(&level, "start 2 1 n\nmap\n111\n1P1\n1.1\n1p1\n"), 0);
  CHECK_INT(level.size_x, 4);
  CHECK_INT(level.size_y, 3);
  CHECK_INT(level.start_x, 2);
  CHECK_INT(level.start_y, 1);
  CHECK_INT(level.start_facing, FACING_N);
  CHECK_INT(level_cell(&level, 0, 0)->type, CELL_WALL);
  CHECK_INT(level_cell(&level, 2, 1)->type, CELL_FLOOR);
  CHECK_INT(level_cell(&level, 2, 1)->sprite, -1);
  CHECK_INT(level_cell(&level, 1, 1)->sprite, 0);
  CHECK_INT(level_cell(&level, 3, 1)->sprite, 1);
  CHECK(level_cell(&level, 4, 0) == NULL);
  CHECK(level_cell(&level, 0, -1) == NULL);
  CHECK_INT(level.nb_sprites, 2);
  CHECK(level.sprite_solid[0] && !level.sprite_solid[1]);
  CHECK_INT(level.nb_props, 2);
  CHECK_NEAR(level.props[0].x, 1.5, 0);
  CHECK_NEAR(level.props[0].y, 1.5, 0);
  CHECK_INT(level.props[0].sprite, 0);
  CHECK_NEAR(level.props[1].x, 3.5, 0);
  CHECK_INT(level.props[1].sprite, 1);
  free_level(&level);
  CHECK(level.cells == NULL && level.props == NULL);

  // Comments, blank lines, tabs, CRLF and trailing empty lines
  CHECK_INT(parse_text(&level, "# comment\r\n\r\nstart\t0 1\te\r\nmap\r\n"
                       "1..\r\n\r\n\r\n"), 0);
  CHECK_INT(level.size_x, 1);
  CHECK_INT(level.size_y, 3);
  CHECK_INT(level.start_facing, FACING_E);
  CHECK_INT(level.nb_props, 0);
  free_level(&level);

  // Sprite icons, after the optional solid
  CHECK_INT(parse_text(&level, "sprite a a.png icon i.png\n"
                       "sprite b b.png solid icon j.png\n"
                       "start 0 0 s\nmap\n.\n"), 0);
  CHECK(level.sprite_icons[0] == NULL && level.sprite_icons[1] == NULL);
  CHECK(level.sprite_icons[2] && SDL_strcmp(level.sprite_icons[2], "i.png") == 0);
  CHECK(level.sprite_icons[3] && SDL_strcmp(level.sprite_icons[3], "j.png") == 0);
  CHECK(!level.sprite_solid[2] && level.sprite_solid[3]);
  free_level(&level);

  // Per-face walls, and a start on a non solid sprite
  CHECK_INT(parse_text(&level, "texture u pics/stones.png\nwall 2 t u t u\n"
                       "start 0 0 w\nmap\np2\n"), 0);
  CHECK_INT(level_cell(&level, 0, 1)->wall_tex[FACE_N], 0);
  CHECK_INT(level_cell(&level, 0, 1)->wall_tex[FACE_E], 1);
  free_level(&level);

  // Doors, closed, their way along the axis that is not walled in
  CHECK_INT(parse_text(&level, "start 0 1 s\nmap\n1.11\n1D11\n1.1D\n"
                       "...1\n"), 0);
  CHECK_INT(level.nb_doors, 2);
  CHECK_INT(level_cell(&level, 1, 1)->type, CELL_DOOR);
  CHECK_INT(level_cell(&level, 1, 1)->door, 0);
  CHECK_INT(level_cell(&level, 1, 1)->floor_tex, 0);
  CHECK_INT(level_cell(&level, 0, 1)->door, -1);
  CHECK_INT(level.doors[0].x, 1);
  CHECK_INT(level.doors[0].y, 1);
  CHECK_INT(level.doors[0].axis, 0);
  CHECK_INT(level.doors[0].tex, 0);
  CHECK(!level.doors[0].target && level.doors[0].open == 0);
  CHECK_INT(level.doors[1].axis, 1);
  free_level(&level);
  CHECK(level.doors == NULL && level.nb_doors == 0);
}

/*
** Each body must be refused. Every case is freed, so ASan reports a leak
** on any error path that forgets something.
*/
static void   test_errors(void)
{
  static const char *bodies[] =
  {
    "bogus 1\nstart 0 0 n\nmap\n.\n",
    "start 0 0 n\nmap\n.x\n",
    "start 0 0 n\nmap\n..\n.\n",
    "start 0 0 n\n",
    "map\n.\n",
    "start 0 0 n\nmap\n",
    "start 5 0 n\nmap\n.\n",
    "start 0 0 n\nmap\n1\n",
    "start 0 0 n\nmap\nP\n",
    "start 0 0 up\nmap\n.\n",
    "start -1 0 n\nmap\n.\n",
    "texture t pics/wood.png\nstart 0 0 n\nmap\n.\n",
    "floor . t t\nstart 0 0 n\nmap\n.\n",
    "floor ab t t\nstart 0 0 n\nmap\n.\n",
    "floor x nope t\nstart 0 0 n\nmap\n.\n",
    "wall x t t\nstart 0 0 n\nmap\n.\n",
    "sprite plant x.png\nstart 0 0 n\nmap\n.\n",
    "sprite x y.png bogus\nstart 0 0 n\nmap\n.\n",
    "sprite x y.png icon\nstart 0 0 n\nmap\n.\n",
    "sprite x y.png solid i.png\nstart 0 0 n\nmap\n.\n",
    "sprite x y.png icon i.png solid\nstart 0 0 n\nmap\n.\n",
    "prop X . nope\nstart 0 0 n\nmap\n.\n",
    "prop X 1 pillar\nstart 0 0 n\nmap\n.\n",
    "prop X z pillar\nstart 0 0 n\nmap\n.\n",
    "a b c d e f g h i\nstart 0 0 n\nmap\n.\n",
    "door X . nope\nstart 0 0 n\nmap\n.\n",
    "door X 1 t\nstart 0 0 n\nmap\n.\n",
    "door X p t\nstart 0 0 n\nmap\n.\n",
    "door X . t t\nstart 0 0 n\nmap\n.\n",
    "start 0 0 n\nmap\n.D.\n",
    "start 0 0 n\nmap\n.1.\n1D1\n.1.\n",
    "start 0 0 n\nmap\n..\n1D\n",
    "start 1 1 n\nmap\n111\n1D1\n1.1\n",
  };
  t_level     level;

  for (size_t i = 0; i < SDL_arraysize(bodies); i++)
  {
    if (parse_text(&level, bodies[i]) == 0)
      check_failed(__FILE__, __LINE__, "accepted: \"%s\"", bodies[i]);
    g_checks++;
    free_level(&level);
  }
}

static void   test_level_file(void)
{
  t_level     level;

  CHECK_INT(load_level(&level, LEVEL_FILE), 0);
  CHECK(level.size_x > 0 && level.size_y > 0);
  CHECK(level.nb_textures > 0);
  CHECK(level.nb_props > 0);
  free_level(&level);
  CHECK(load_level(&level, "levels/missing.txt") != 0);
  free_level(&level);
}

void          test_level(void)
{
  test_valid();
  test_errors();
  test_level_file();
}
