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

/*
** Ends the current animation as if its duration had passed: anim_start is
** moved back by the duration, then update_player runs (and starts the
** queued action, if any, at the time the animation ended).
*/
static void   finish_animation(t_player *player, t_level *level)
{
  player->anim_start -= player->bumping ? BUMP_ANIM_NS : MOVE_ANIM_NS;
  update_player(player, level);
}

/*
** Checks that the player stands still at the center of (x, y), with the
** view of that facing.
*/
static void   check_at(const t_player *player, int x, int y, int facing)
{
  double      angle;

  angle = facing * SDL_PI_D / 2;
  CHECK(!player->moving);
  CHECK_INT(player->cell_x, x);
  CHECK_INT(player->cell_y, y);
  CHECK_INT(player->facing, facing);
  CHECK_NEAR(player->pos_x, x + 0.5, 1e-9);
  CHECK_NEAR(player->pos_y, y + 0.5, 1e-9);
  CHECK_NEAR(player->dir_x, cos(angle), 1e-9);
  CHECK_NEAR(player->dir_y, sin(angle), 1e-9);
  CHECK_NEAR(player->plane_x, PLANE_LEN * sin(angle), 1e-9);
  CHECK_NEAR(player->plane_y, -PLANE_LEN * cos(angle), 1e-9);
}

static void   test_init(t_level *level, t_player *player)
{
  init_player(player, level);
  check_at(player, 4, 3, FACING_N);
  CHECK_INT(player->queued, -1);
  // The square within MINIMAP_REVEAL (3) of (4, 3), clipped to the level
  CHECK(level_cell(level, 1, 0)->explored);
  CHECK(level_cell(level, 5, 6)->explored);
  CHECK(!level_cell(level, 0, 0)->explored);
}

static void   test_can(t_level *level, t_player *player)
{
  t_level     open;

  init_player(player, level);
  CHECK(player_can(player, level, ACT_TURN_LEFT));
  CHECK(player_can(player, level, ACT_TURN_RIGHT));
  CHECK(player_can(player, level, ACT_FORWARD));        // through the plant
  CHECK(!player_can(player, level, ACT_BACK));          // wall
  CHECK(player_can(player, level, ACT_STRAFE_LEFT));
  CHECK(player_can(player, level, ACT_STRAFE_RIGHT));
  player->cell_x = 2;
  CHECK(!player_can(player, level, ACT_FORWARD));       // solid pillar
  // A level without a border: steps stop at its edge
  if (parse_text(&open, "start 0 0 n\nmap\n..\n") == 0)
  {
    init_player(player, &open);
    CHECK(!player_can(player, &open, ACT_FORWARD));
    CHECK(!player_can(player, &open, ACT_BACK));
    CHECK(!player_can(player, &open, ACT_STRAFE_LEFT));
    CHECK(player_can(player, &open, ACT_STRAFE_RIGHT));
  }
  else
    check_failed(__FILE__, __LINE__, "the open level does not parse");
  free_level(&open);
}

static void   test_moves(t_level *level, t_player *player)
{
  init_player(player, level);
  // A step sets the target cell at once, reveals around it right away
  // (row 0 is within MINIMAP_REVEAL of row 3) and animates towards it
  CHECK(!level_cell(level, 0, 0)->explored);
  player_action(player, level, ACT_FORWARD);
  CHECK(player->moving);
  CHECK_INT(player->cell_x, 3);
  CHECK(level_cell(level, 0, 0)->explored);
  finish_animation(player, level);
  check_at(player, 3, 3, FACING_N);
  // Turns
  player_action(player, level, ACT_TURN_LEFT);
  finish_animation(player, level);
  check_at(player, 3, 3, FACING_W);
  player_action(player, level, ACT_TURN_RIGHT);
  finish_animation(player, level);
  check_at(player, 3, 3, FACING_N);
  player_action(player, level, ACT_FORWARD);
  finish_animation(player, level);
  check_at(player, 2, 3, FACING_N);
  // Into the pillar: a bump, and the player stays
  player_action(player, level, ACT_FORWARD);
  CHECK(player->moving && player->bumping);
  CHECK_INT(player->cell_x, 2);
  finish_animation(player, level);
  check_at(player, 2, 3, FACING_N);
  CHECK(!player->bumping);
}

static void   test_queue(t_level *level, t_player *player)
{
  init_player(player, level);
  player_action(player, level, ACT_FORWARD);
  // During the animation, actions are queued and the last one wins
  player_action(player, level, ACT_TURN_LEFT);
  player_action(player, level, ACT_STRAFE_LEFT);
  CHECK_INT(player->queued, ACT_STRAFE_LEFT);
  CHECK_INT(player->cell_y, 3);
  // The queued action starts right when the first one ends
  finish_animation(player, level);
  CHECK(player->moving);
  CHECK_INT(player->queued, -1);
  CHECK_INT(player->cell_x, 3);
  CHECK_INT(player->cell_y, 2);
  finish_animation(player, level);
  check_at(player, 3, 2, FACING_N);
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
    test_can(&level, &player);
    test_moves(&level, &player);
    test_queue(&level, &player);
  }
  free_level(&level);
}
