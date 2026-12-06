/*
** test_mechanism.c
*/

#include "test.h"

// A door between two rooms, the player south of it, facing it:
//   row 0  11111
//   row 1  1...1
//   row 2  11D11   the door (2, 2), its way along x
//   row 3  1...1   start (3, 2), facing north
//   row 4  11111
#define ROOMS  "start 3 2 n\nmap\n11111\n1...1\n11D11\n1...1\n11111\n"

/*
** Ends the player's current animation, as in test_player.c.
*/
static void   finish_animation(t_player *player, t_level *level)
{
  player->anim_start -= player->bumping ? BUMP_ANIM_NS : MOVE_ANIM_NS;
  update_player(player, level);
}

/*
** Opening with the use action, at once, then sliding over DOOR_ANIM_NS:
** the way is closed until the door is fully open.
*/
static void   test_open(t_level *level, t_player *player)
{
  t_door      *door;
  Uint64      t0;

  init_player(player, level);
  door = &level->doors[0];
  CHECK(front_door(player, level) == door);
  CHECK(player_can(player, level, ACT_USE));
  CHECK(!player_can(player, level, ACT_FORWARD));
  player_action(player, level, ACT_USE);
  CHECK(!player->moving);
  CHECK(door->target);
  t0 = door->anim_start;
  update_doors(level, t0 + DOOR_ANIM_NS / 2);
  CHECK_NEAR(door->open, 0.5, 1e-9);
  CHECK(!player_can(player, level, ACT_FORWARD));
  update_doors(level, t0 + DOOR_ANIM_NS);
  CHECK_NEAR(door->open, 1, 0);
  CHECK(player_can(player, level, ACT_FORWARD));
  update_doors(level, t0 + 3 * DOOR_ANIM_NS);
  CHECK_NEAR(door->open, 1, 0);
  // Toggled halfway back, it slides back from where it is
  CHECK(toggle_door(level, door, player, t0 + 2 * DOOR_ANIM_NS));
  update_doors(level, t0 + 2 * DOOR_ANIM_NS + DOOR_ANIM_NS / 4);
  CHECK_NEAR(door->open, 0.75, 1e-9);
  CHECK(toggle_door(level, door, player, t0 + 2 * DOOR_ANIM_NS + DOOR_ANIM_NS / 4));
  CHECK(door->target);
  update_doors(level, t0 + 2 * DOOR_ANIM_NS + DOOR_ANIM_NS / 2);
  CHECK_NEAR(door->open, 1, 0);
  // Closed again with the use action
  player_action(player, level, ACT_USE);
  CHECK(!door->target);
  update_doors(level, door->anim_start + DOOR_ANIM_NS);
  CHECK_NEAR(door->open, 0, 0);
}

/*
** A door does not close on the player, standing in it or stepping out.
*/
static void   test_no_crush(t_level *level, t_player *player)
{
  t_door      *door;

  init_player(player, level);
  door = &level->doors[0];
  door->target = true;
  door->open = 1;
  player_action(player, level, ACT_FORWARD);
  finish_animation(player, level);
  CHECK_INT(player->cell_x, 2);
  CHECK(!front_door(player, level));
  CHECK(!player_can(player, level, ACT_USE));
  CHECK(!toggle_door(level, door, player, SDL_GetTicksNS()));
  player_action(player, level, ACT_FORWARD);
  CHECK(player->moving && player->cell_x == 1);
  CHECK(!toggle_door(level, door, player, SDL_GetTicksNS()));
  finish_animation(player, level);
  CHECK(toggle_door(level, door, player, SDL_GetTicksNS()));
  CHECK(!door->target);
  door->open = 0;
}

/*
** Clicks in the 3D view: on the door in front (a cell away, it spans the
** whole height of the view and the middle of its width), not beside it,
** and not when facing a wall.
*/
static void   test_click(t_level *level, t_player *player)
{
  init_player(player, level);
  CHECK(view_use_at(level, player, WIN_X / 2, WIN_Y / 2));
  CHECK(view_use_at(level, player, WIN_X / 2 - 300, 10));
  CHECK(view_use_at(level, player, WIN_X / 2 + 300, WIN_Y - 10));
  CHECK(!view_use_at(level, player, 10, WIN_Y / 2));
  CHECK(!view_use_at(level, player, WIN_X - 10, WIN_Y / 2));
  player_action(player, level, ACT_TURN_LEFT);
  finish_animation(player, level);
  CHECK(!view_use_at(level, player, WIN_X / 2, WIN_Y / 2));
  CHECK(!player_can(player, level, ACT_USE));
  // Using with nothing in front does nothing
  player_action(player, level, ACT_USE);
  CHECK(!player->moving && !level->doors[0].target);
}

void          test_mechanism(void)
{
  t_level     level;
  t_player    player;

  if (parse_text(&level, ROOMS) != 0)
    check_failed(__FILE__, __LINE__, "the test rooms do not parse");
  else
  {
    test_open(&level, &player);
    test_no_crush(&level, &player);
    test_click(&level, &player);
  }
  free_level(&level);
}
