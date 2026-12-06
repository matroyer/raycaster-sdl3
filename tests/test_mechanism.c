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
** Checks that the player stands still on cell (x, y), facing facing.
*/
static void   check_still(const t_player *player, int x, int y, int facing)
{
  CHECK(!player->moving);
  CHECK_INT(player->cell_x, x);
  CHECK_INT(player->cell_y, y);
  CHECK_INT(player->facing, facing);
  CHECK_NEAR(player->pos_x, x + 0.5, 1e-9);
  CHECK_NEAR(player->pos_y, y + 0.5, 1e-9);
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

// The mechanisms:
//   row 0  1111111
//   row 1  1T..+.1   teleporter (1, 1) to (3, 5), plate (1, 4)
//   row 2  1LD1S11   lever (2, 1) and the door (2, 2) it drives, the
//   row 3  1.....1   secret wall (2, 4) the plate opens; start (3, 2)
//   row 4  1111111   facing north
#define MECHS  "texture u pics/stones.png\nlever L t u\nplate + .\n"         \
               "secret S 1 .\nteleport T .\nlink 2 1 2 2\nlink 1 4 2 4\n" \
               "link 1 1 3 5\nstart 3 2 n\nmap\n1111111\n1T..+.1\n"       \
               "1LD1S11\n1.....1\n1111111\n"

/*
** Puts the player on cell (x, y), standing still and facing facing.
*/
static void   place(t_player *player, t_level *level, int x, int y,
                    int facing)
{
  level->start_x = x;
  level->start_y = y;
  level->start_facing = facing;
  init_player(player, level);
}

/*
** A lever, used from the front, flips its texture and toggles its door,
** which cannot be used itself.
*/
static void   test_lever(t_level *level, t_player *player)
{
  t_door      *door;
  t_mech      *lever;

  place(player, level, 3, 2, FACING_N);
  door = &level->doors[0];
  lever = &level->mechs[level_cell(level, 2, 1)->mech];
  CHECK(door->linked);
  CHECK(front_door(player, level) == door);
  CHECK(!can_use(player, level));
  CHECK(!view_use_at(level, player, WIN_X / 2, WIN_Y / 2));
  player_action(player, level, ACT_USE);
  CHECK(!door->target);
  place(player, level, 3, 1, FACING_N);
  CHECK(front_lever(player, level) == lever);
  CHECK(player_can(player, level, ACT_USE));
  CHECK(view_use_at(level, player, WIN_X / 2, WIN_Y / 2));
  CHECK(!view_use_at(level, player, WIN_X / 2, 20));
  CHECK(!view_use_at(level, player, 20, WIN_Y / 2));
  player_action(player, level, ACT_USE);
  CHECK(lever->on);
  CHECK_INT(level_cell(level, 2, 1)->wall_tex[FACE_S], lever->tex_on);
  CHECK(door->target);
  update_doors(level, door->anim_start + DOOR_ANIM_NS);
  place(player, level, 3, 2, FACING_N);
  CHECK(player_can(player, level, ACT_FORWARD));
  // Used again, it closes the door
  place(player, level, 3, 1, FACING_N);
  player_action(player, level, ACT_USE);
  CHECK(!lever->on && !door->target);
  CHECK_INT(level_cell(level, 2, 1)->wall_tex[FACE_N], lever->tex_off);
}

/*
** A plate triggers when a step ends on it, not when turning on it; the
** secret wall it targets opens for good.
*/
static void   test_plate(t_level *level, t_player *player)
{
  t_cell      *secret;

  place(player, level, 1, 3, FACING_E);
  secret = level_cell(level, 2, 4);
  CHECK_INT(secret->type, CELL_WALL);
  player_action(player, level, ACT_FORWARD);
  CHECK_INT(secret->type, CELL_WALL);
  finish_animation(player, level);
  CHECK_INT(secret->type, CELL_FLOOR);
  CHECK_INT(level->mechs[secret->mech].type, MECH_SECRET);
  CHECK(level->mechs[secret->mech].on);
  CHECK(player_can(player, level, ACT_STRAFE_RIGHT));
  player_action(player, level, ACT_TURN_LEFT);
  finish_animation(player, level);
  player_action(player, level, ACT_BACK);
  finish_animation(player, level);
  player_action(player, level, ACT_FORWARD);
  finish_animation(player, level);
  CHECK_INT(player->cell_x, 1);
  CHECK_INT(player->cell_y, 4);
  CHECK_INT(secret->type, CELL_FLOOR);
}

/*
** A teleporter moves the player to its destination when a step ends on
** it, keeping the facing, and reveals around the destination.
*/
static void   test_teleport(t_level *level, t_player *player)
{
  place(player, level, 1, 2, FACING_W);
  level_cell(level, 4, 6)->explored = false;
  player_action(player, level, ACT_FORWARD);
  CHECK_INT(player->cell_y, 1);
  finish_animation(player, level);
  check_still(player, 3, 5, FACING_W);
  CHECK(level_cell(level, 4, 6)->explored);
  // A queued step goes on from the destination
  place(player, level, 1, 2, FACING_W);
  player_action(player, level, ACT_FORWARD);
  player_action(player, level, ACT_FORWARD);
  finish_animation(player, level);
  CHECK(player->moving && !player->bumping);
  finish_animation(player, level);
  check_still(player, 3, 4, FACING_W);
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
  if (parse_text(&level, MECHS) != 0)
    check_failed(__FILE__, __LINE__, "the mechanisms do not parse");
  else
  {
    test_lever(&level, &player);
    test_plate(&level, &player);
    test_teleport(&level, &player);
  }
  free_level(&level);
}
