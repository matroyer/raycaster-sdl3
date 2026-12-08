/*
** test_player.c
*/

#include "test.h"

// A room with a pillar (solid) and a plant (not solid) north of the start:
//   row 0  1111111
//   row 1  1..P..1
//   row 2  1.....1
//   row 3  1..p..1
//   row 4  1.....1   start (4, 3), facing north
//   row 5  1111111
#define ROOM  "start 4 3 n\nmap\n1111111\n1..P..1\n1.....1\n1..p..1\n" \
              "1.....1\n1111111\n"

// A frame time walked in a single step, and the distance walked in it
#define FRAME_NS      40000000
#define FRAME_DIST    (MOVE_SPEED * FRAME_NS / 1e9)
// A slow frame, walked in several steps
#define SLOW_NS       120000000

_Static_assert(FRAME_NS <= MAX_STEP_NS, "FRAME_NS must be a single step");
_Static_assert(SLOW_NS > MAX_STEP_NS && SLOW_NS <= MAX_FRAME_NS,
               "SLOW_NS must take several steps and not be clamped");

/*
** Checks that the view looks along angle.
*/
static void   check_view(const t_player *player, double angle)
{
  CHECK_NEAR(player->angle, angle, 1e-9);
  CHECK_NEAR(player->dir_x, cos(angle), 1e-9);
  CHECK_NEAR(player->dir_y, sin(angle), 1e-9);
  CHECK_NEAR(player->plane_x, PLANE_LEN * sin(angle), 1e-9);
  CHECK_NEAR(player->plane_y, -PLANE_LEN * cos(angle), 1e-9);
}

/*
** Checks that the player stands at (x, y), in its cell.
*/
static void   check_pos(const t_player *player, double x, double y)
{
  CHECK_NEAR(player->pos_x, x, 1e-9);
  CHECK_NEAR(player->pos_y, y, 1e-9);
  CHECK_INT(player->cell_x, (int)floor(x));
  CHECK_INT(player->cell_y, (int)floor(y));
}

/*
** The start, then walking north to the plant's cell, which reveals the
** row MINIMAP_REVEAL further.
*/
static void   test_init(t_level *level, t_player *player)
{
  init_player(player, level);
  check_pos(player, 4.5, 3.5);
  check_view(player, SDL_PI_D);
  // The square within MINIMAP_REVEAL (3) of (4, 3), clipped to the level
  CHECK(level_cell(level, 1, 0)->explored);
  CHECK(level_cell(level, 5, 6)->explored);
  CHECK(!level_cell(level, 0, 0)->explored);
  // Through the plant, which is not solid
  for (int i = 0; i < 5; i++)
    move_player(player, level, -0.2, 0, 0);
  check_pos(player, 3.5, 3.5);
  CHECK(level_cell(level, 0, 0)->explored);
}

/*
** Walls, solid sprites and the edge of a level without a border stop the
** player PLAYER_RADIUS away; a move into a wall slides along it.
*/
static void   test_collide(t_level *level, t_player *player)
{
  t_level     open;

  // The wall south of row 4
  place_player(player, level, 4, 3, FACING_S);
  move_player(player, level, 0.2, 0, 0);
  move_player(player, level, 0.2, 0, 0);
  check_pos(player, 4.7, 3.5);
  CHECK(!can_occupy(level, 5 - PLAYER_RADIUS + 0.01, 3.5));
  CHECK(can_occupy(level, 5 - PLAYER_RADIUS - 0.01, 3.5));
  // Sliding along it
  move_player(player, level, 0.2, 0.2, 0);
  check_pos(player, 4.7, 3.7);
  // The pillar in (1, 3)
  place_player(player, level, 2, 3, FACING_N);
  move_player(player, level, -0.2, 0, 0);
  move_player(player, level, -0.2, 0, 0);
  check_pos(player, 2.3, 3.5);
  CHECK(!cell_walkable(level, 1, 3));
  CHECK(cell_walkable(level, 3, 3));
  // A level without a border: moves stop at its edge
  if (parse_text(&open, "start 0 0 n\nmap\n..\n") == 0)
  {
    init_player(player, &open);
    move_player(player, &open, -0.2, 0, 0);
    move_player(player, &open, -0.2, 0, 0);
    move_player(player, &open, 0, 0.2, 0);
    check_pos(player, 0.3, 0.7);
    CHECK(!cell_walkable(&open, -1, 0));
  }
  else
    check_failed(__FILE__, __LINE__, "the open level does not parse");
  free_level(&open);
}

/*
** Turning wraps the angle into [0, 2 pi), left adding to it.
*/
static void   test_turn(t_level *level, t_player *player)
{
  place_player(player, level, 4, 3, FACING_N);
  turn_player(player, SDL_PI_D / 2);
  check_view(player, 3 * SDL_PI_D / 2);         // west, -y
  turn_player(player, SDL_PI_D);
  check_view(player, SDL_PI_D / 2);              // east, +y
  turn_player(player, -SDL_PI_D);
  check_view(player, 3 * SDL_PI_D / 2);
  turn_player(player, 2 * SDL_PI_D + 0.5);
  check_view(player, 3 * SDL_PI_D / 2 + 0.5);    // a full turn changes nothing
}

/*
** Walking: forward, back, strafing to the right of the view, diagonals at
** the same speed, sprinting, slow frames walked in full and stalls
** clamped to MAX_FRAME_NS.
*/
static void   test_walk(t_level *level, t_player *player)
{
  t_move      move;

  place_player(player, level, 4, 3, FACING_N);
  move = (t_move){1, 0, false};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5 - FRAME_DIST, 3.5);
  move = (t_move){-1, 0, false};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5, 3.5);
  // Facing north, the right is east, +y
  move = (t_move){0, 1, false};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5, 3.5 + FRAME_DIST);
  move = (t_move){0, -1, false};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5, 3.5);
  move = (t_move){1, 1, false};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5 - FRAME_DIST / sqrt(2), 3.5 + FRAME_DIST / sqrt(2));
  // Sprinting walks SPRINT_MULT times as far, diagonals included
  place_player(player, level, 4, 3, FACING_N);
  move = (t_move){1, 0, true};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5 - FRAME_DIST * SPRINT_MULT, 3.5);
  move = (t_move){-1, 1, true};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5 - FRAME_DIST * SPRINT_MULT + FRAME_DIST * SPRINT_MULT / sqrt(2),
            3.5 + FRAME_DIST * SPRINT_MULT / sqrt(2));
  // A slow frame walks as far as several fast ones
  place_player(player, level, 4, 3, FACING_N);
  move = (t_move){1, 0, false};
  update_player(player, level, &move, SLOW_NS, 0);
  check_pos(player, 4.5 - MOVE_SPEED * SLOW_NS / 1e9, 3.5);
  // A stall of a second walks no further than MAX_FRAME_NS, sprinting too
  place_player(player, level, 4, 3, FACING_N);
  move = (t_move){1, 0, true};
  update_player(player, level, &move, 1000000000, 0);
  check_pos(player, 4.5 - MOVE_SPEED * SPRINT_MULT * MAX_FRAME_NS / 1e9, 3.5);
  place_player(player, level, 4, 3, FACING_N);
  move = (t_move){1, 0, false};
  update_player(player, level, &move, 1000000000, 0);
  check_pos(player, 4.5 - MOVE_SPEED * MAX_FRAME_NS / 1e9, 3.5);
  // Nothing held, nothing moves
  move = (t_move){0, 0, false};
  update_player(player, level, &move, FRAME_NS, 0);
  check_pos(player, 4.5 - MOVE_SPEED * MAX_FRAME_NS / 1e9, 3.5);
}

void          test_player(void)
{
  t_level     level;
  t_player    player;

  if (parse_text(&level, ROOM) != 0)
    check_failed(__FILE__, __LINE__, "the test room does not parse");
  else
  {
    test_init(&level, &player);
    test_collide(&level, &player);
    test_turn(&level, &player);
    test_walk(&level, &player);
  }
  free_level(&level);
}
