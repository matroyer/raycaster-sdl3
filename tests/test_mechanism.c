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

// When the tests use things, a time far from 0
#define T0     ((Uint64)1000000000)

/*
** Moves the player n times by (dx, dy).
*/
static void   walk(t_player *player, t_level *level, int n, double dx,
                   double dy)
{
  for (int i = 0; i < n; i++)
    move_player(player, level, dx, dy, T0);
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
  CHECK(aimed_cell(player, level) == level_cell(level, 2, 2));
  CHECK(front_door(player, level) == door);
  CHECK(can_use(player, level));
  CHECK(!cell_walkable(level, 2, 2));
  walk(player, level, 3, -0.2, 0);
  CHECK_NEAR(player->pos_x, 3 + PLAYER_RADIUS + 0.05, 1e-9);
  player_use(player, level, T0);
  CHECK(door->target);
  t0 = door->anim_start;
  CHECK_INT(t0, T0);
  update_doors(level, t0 + DOOR_ANIM_NS / 2);
  CHECK_NEAR(door->open, 0.5, 1e-9);
  CHECK(!cell_walkable(level, 2, 2));
  update_doors(level, t0 + DOOR_ANIM_NS);
  CHECK_NEAR(door->open, 1, 0);
  CHECK(cell_walkable(level, 2, 2));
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
  player_use(player, level, t0 + 3 * DOOR_ANIM_NS);
  CHECK(!door->target);
  update_doors(level, door->anim_start + DOOR_ANIM_NS);
  CHECK_NEAR(door->open, 0, 0);
}

/*
** A door does not close on the player, while any part of them is in it.
*/
static void   test_no_crush(t_level *level, t_player *player)
{
  t_door      *door;

  init_player(player, level);
  door = &level->doors[0];
  door->target = true;
  door->open = 1;
  walk(player, level, 5, -0.2, 0);
  CHECK_INT(player->cell_x, 2);
  CHECK(!front_door(player, level));
  CHECK(!can_use(player, level));
  CHECK(!toggle_door(level, door, player, T0));
  walk(player, level, 3, -0.2, 0);
  CHECK_NEAR(player->pos_x, 1.9, 1e-9);
  CHECK(!toggle_door(level, door, player, T0));
  walk(player, level, 1, -0.2, 0);
  CHECK(toggle_door(level, door, player, T0));
  CHECK(!door->target);
  door->open = 0;
}

/*
** A lever at (0, 1), seen across the corner of the cell (1, 1) from
** (1.5, 0.7), 0.83 away: a pillar in that cell hides it, a floor does not.
*/
static void   aim_lever(t_player *player, const char *text, bool seen)
{
  t_level     level;

  if (parse_text(&level, text) == 0)
  {
    place_player(player, &level, 1, 0, FACING_N);
    player->pos_y = 0.7;
    turn_player(player, atan2(0.8, -0.6) - SDL_PI_D);
    CHECK((front_lever(player, &level) != NULL) == seen);
  }
  else
    check_failed(__FILE__, __LINE__, "the lever level does not parse");
  free_level(&level);
}

static void   test_aim_hidden(t_player *player)
{
  aim_lever(player, "lever L t t\nstart 1 0 n\nmap\n.L\n..\n", true);
  aim_lever(player, "lever L t t\nstart 1 0 n\nmap\n.L\n.P\n", false);
}

/*
** A door does not close on a player whose edge lies right on its border:
** can_occupy counts that as touching it, so the door must too.
*/
static void   test_edge(t_level *level, t_player *player)
{
  t_door      *door;

  door = &level->doors[0];
  door->target = true;
  door->open = 1;
  place_player(player, level, 1, 2, FACING_S);
  walk(player, level, 1, 0.25, 0);
  CHECK_NEAR(player->pos_x, 2 - PLAYER_RADIUS, 0);
  CHECK(!toggle_door(level, door, player, T0));
  walk(player, level, 1, -0.01, 0);
  CHECK(toggle_door(level, door, player, T0));
  door->open = 0;
}

/*
** Only what the player looks at within USE_REACH can be used: a door
** turned away from, or too far, cannot.
*/
static void   test_aim(t_level *level, t_player *player)
{
  t_level     hall;

  init_player(player, level);
  turn_player(player, SDL_PI_D / 2);
  CHECK(!aimed_cell(player, level));
  CHECK(!can_use(player, level));
  // Using with nothing to use does nothing
  player_use(player, level, T0);
  CHECK(!level->doors[0].target);
  // A door 1.5 cells away, then 0.9
  if (parse_text(&hall, "start 3 1 n\nmap\n1.1\n1D1\n1.1\n1.1\n") == 0)
  {
    init_player(player, &hall);
    CHECK(!aimed_cell(player, &hall));
    CHECK(!front_door(player, &hall));
    walk(player, &hall, 3, -0.2, 0);
    CHECK(front_door(player, &hall) == &hall.doors[0]);
    // Looking at it askew
    turn_player(player, 0.3);
    CHECK(front_door(player, &hall) == &hall.doors[0]);
  }
  else
    check_failed(__FILE__, __LINE__, "the hall does not parse");
  free_level(&hall);
  test_aim_hidden(player);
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
** A lever, used when looked at, flips its texture and toggles its door,
** which cannot be used itself.
*/
static void   test_lever(t_level *level, t_player *player)
{
  t_door      *door;
  t_mech      *lever;

  place_player(player, level, 3, 2, FACING_N);
  door = &level->doors[0];
  lever = &level->mechs[level_cell(level, 2, 1)->mech];
  CHECK(door->linked);
  CHECK(front_door(player, level) == door);
  CHECK(!can_use(player, level));
  player_use(player, level, T0);
  CHECK(!door->target);
  place_player(player, level, 3, 1, FACING_N);
  CHECK(front_lever(player, level) == lever);
  CHECK(can_use(player, level));
  player_use(player, level, T0);
  CHECK(lever->on);
  CHECK_INT(level_cell(level, 2, 1)->wall_tex[FACE_S], lever->tex_on);
  CHECK(door->target);
  update_doors(level, door->anim_start + DOOR_ANIM_NS);
  CHECK(cell_walkable(level, 2, 2));
  // Used again, it closes the door
  player_use(player, level, T0 + DOOR_ANIM_NS);
  CHECK(!lever->on && !door->target);
  CHECK_INT(level_cell(level, 2, 1)->wall_tex[FACE_N], lever->tex_off);
  update_doors(level, T0 + 2 * DOOR_ANIM_NS);
}

/*
** A plate triggers when the player enters it; the secret wall it targets
** opens for good.
*/
static void   test_plate(t_level *level, t_player *player)
{
  t_cell      *secret;

  place_player(player, level, 1, 3, FACING_E);
  secret = level_cell(level, 2, 4);
  CHECK_INT(secret->type, CELL_WALL);
  walk(player, level, 2, 0, 0.2);
  CHECK_INT(player->cell_y, 3);
  CHECK_INT(secret->type, CELL_WALL);
  walk(player, level, 1, 0, 0.2);
  CHECK_INT(player->cell_y, 4);
  CHECK_INT(secret->type, CELL_FLOOR);
  CHECK_INT(level->mechs[secret->mech].type, MECH_SECRET);
  CHECK(level->mechs[secret->mech].on);
  CHECK(cell_walkable(level, 2, 4));
  // Off the plate and back on: the wall stays open
  walk(player, level, 1, 0, -0.2);
  CHECK_INT(player->cell_y, 3);
  walk(player, level, 1, 0, 0.2);
  CHECK_INT(player->cell_y, 4);
  CHECK_INT(secret->type, CELL_FLOOR);
}

/*
** A teleporter moves the player to the center of its destination when
** they enter it, keeping the angle, and reveals around the destination.
*/
static void   test_teleport(t_level *level, t_player *player)
{
  place_player(player, level, 1, 2, FACING_W);
  turn_player(player, 0.1);
  level_cell(level, 4, 6)->explored = false;
  walk(player, level, 2, 0, -0.2);
  CHECK_INT(player->cell_y, 2);
  walk(player, level, 1, 0, -0.2);
  CHECK_INT(player->cell_x, 3);
  CHECK_INT(player->cell_y, 5);
  CHECK_NEAR(player->pos_x, 3.5, 1e-9);
  CHECK_NEAR(player->pos_y, 5.5, 1e-9);
  CHECK_NEAR(player->angle, FACING_W * SDL_PI_D / 2 + 0.1, 1e-9);
  CHECK(level_cell(level, 4, 6)->explored);
  // Moving on from the destination
  walk(player, level, 1, 0, -0.2);
  CHECK_NEAR(player->pos_y, 5.3, 1e-9);
}

/*
** A trap: a plate right behind a door it drives. Walking through the open
** door onto the plate, the player is still partly in the door: the plate
** waits, and closes the door once the player is out of it.
**   row 0  1.1   start (0, 1), facing south
**   row 1  1D1   the door
**   row 2  1+1   the plate
**   row 3  1.1
*/
static void   test_trap(t_player *player)
{
  t_level     level;
  t_door      *door;

  if (parse_text(&level, "plate + .\nlink 2 1 1 1\nstart 0 1 s\nmap\n"
                 "1.1\n1D1\n1+1\n1.1\n") != 0)
  {
    check_failed(__FILE__, __LINE__, "the trap does not parse");
    free_level(&level);
    return;
  }
  door = &level.doors[0];
  door->target = true;
  door->open = 1;
  init_player(player, &level);
  walk(player, &level, 8, 0.2, 0);
  CHECK_INT(player->cell_x, 2);
  CHECK(door->target);
  CHECK_INT(player->pending_plate, level_cell(&level, 2, 1)->mech);
  walk(player, &level, 1, 0.2, 0);
  CHECK(!door->target);
  CHECK_INT(player->pending_plate, -1);
  free_level(&level);
}

/*
** A move across the corner of a plate's cell, in it after the move along
** x and out of it after the one along y, still triggers it.
**   row 0  ...S   the secret wall (0, 3)
**   row 1  .+..   the plate (1, 1)
**   row 2  ....
*/
static void   test_corner(t_player *player)
{
  t_level     level;

  if (parse_text(&level, "plate + .\nsecret S 1 .\nlink 1 1 0 3\n"
                 "start 0 0 s\nmap\n...S\n.+..\n....\n") != 0)
  {
    check_failed(__FILE__, __LINE__, "the corner level does not parse");
    free_level(&level);
    return;
  }
  place_player(player, &level, 0, 1, FACING_S);
  player->pos_x = 0.95;
  player->pos_y = 1.92;
  move_player(player, &level, 0.1, 0.1, T0);
  CHECK_INT(player->cell_x, 1);
  CHECK_INT(player->cell_y, 2);
  CHECK_INT(level_cell(&level, 0, 3)->type, CELL_FLOOR);
  free_level(&level);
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
    test_aim(&level, &player);
    test_edge(&level, &player);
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
  test_trap(&player);
  test_corner(&player);
}
