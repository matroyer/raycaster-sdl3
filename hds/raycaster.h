/*
** raycaster.h
*/

#ifndef RAYCASTER_H_
#define RAYCASTER_H_

// System includes
#include <SDL3/SDL.h>
#include <stdio.h>
#include <math.h>

// Window. The status bar (see hud.c) takes the HUD_H bottom rows, the 3D
// view the VIEW_H rows above it. The view is projected as if it were
// WIN_Y tall, then cropped to VIEW_H, so the bar does not squash it.
#define WIN_X           1280
#define WIN_Y           720
#define HUD_H           160
#define VIEW_H          (WIN_Y - HUD_H)

_Static_assert(VIEW_H % 2 == 0, "VIEW_H must be even");

// Level loaded at start, relative to the executable (format in level.c)
#define LEVEL_FILE      "levels/level1.txt"
// Most textures a level can declare
#define MAX_TEXTURES    32
// Most sprite images a level can declare (see level.c and sprite.c)
#define MAX_SPRITES     32
// Sprites fade out as they come closer than SPRITE_FADE (in cells, along
// the view) and vanish at SPRITE_NEAR, so walking through a non solid one
// does not blow it up to fill the screen. Solid ones do not fade: the
// player can come close to them, but not through them.
#define SPRITE_NEAR     0.2
#define SPRITE_FADE     0.7
// Pickups (see stats.c): a sprite on a floor that the player picks up by
// walking onto it, if it helps: a medkit adds `amount` to the health, up
// to MAX_HEALTH, ammo adds to the ammunition, up to MAX_AMMO, a key opens
// the doors of its color, and a treasure adds `amount` to the score.
#define PICKUP_NONE         0
#define PICKUP_HEALTH       1
#define PICKUP_AMMO         2
#define PICKUP_KEY_GOLD     3
#define PICKUP_KEY_SILVER   4
#define PICKUP_TREASURE     5
// The keys the player holds are a bit mask, and a locked door needs one
#define KEY_GOLD        1
#define KEY_SILVER      2
#define MAX_HEALTH      100
#define MAX_AMMO        99
#define START_AMMO      8
#define START_LIVES     3
// Cell types. A door is a floor cell with a sliding panel across its
// middle (see render.c and mechanism.c).
#define CELL_FLOOR      0
#define CELL_WALL       1
#define CELL_DOOR       2
// Time a door takes to slide fully open or closed
#define DOOR_ANIM_NS    600000000
// Mechanisms (see mechanism.c): a lever is a wall used from the front, a
// plate a floor that triggers when walked on, both toggling their targets
// (doors, secret walls); a secret wall opens for good into a floor; a
// teleporter is a floor that sends the player to its destination; stairs
// are a floor that leads to a cell of another level file.
#define MECH_LEVER      0
#define MECH_PLATE      1
#define MECH_SECRET     2
#define MECH_TELEPORT   3
#define MECH_STAIRS     4
// Most targets of a lever or a plate, and most links in a level file
#define MAX_LINKS       8
#define MAX_LEVEL_LINKS 256
// Wall faces, named after the direction they look towards. The map's x
// axis runs south (down the level file and the minimap), its y axis east.
#define FACE_N          0
#define FACE_E          1
#define FACE_S          2
#define FACE_W          3
#define NB_FACES        4

// The player moves freely, Wolfenstein 3D style (see player.c). Facings
// are only used for the start of a level and the stairs' destinations:
// facing f looks along angle f * pi / 2, 0 is south (+x), 1 east (+y),
// 2 north (-x), 3 west (-y). PLANE_LEN sets the field of view.
#define FACING_S        0
#define FACING_E        1
#define FACING_N        2
#define FACING_W        3
#define PLANE_LEN       0.66
// Walking speed (cells per second), multiplied by SPRINT_MULT while sprinting
// (Shift); the mouse turns MOUSE_SENS radians per pixel
#define MOVE_SPEED      3.0
#define SPRINT_MULT     1.6
#define MOUSE_SENS      0.0025
// The player is a square of half side PLAYER_RADIUS for the collisions:
// it fits in a corridor one cell wide, such as a door's
#define PLAYER_RADIUS   0.25
// A frame's time is walked in steps of at most MAX_STEP_NS, so that a step
// stays shorter than PLAYER_RADIUS and cannot go through a wall; only the
// first MAX_FRAME_NS of a frame count, so a stall does not teleport the
// player
#define MAX_STEP_NS     50000000
#define MAX_FRAME_NS    250000000
// The player uses (Space or E) the door or lever they look at, if it is
// within USE_REACH cells
#define USE_REACH       1.0

// Weapon (see weapon.c): the left click fires, if the player has
// ammunition, at most once every FIRE_NS. The weapon in hand is drawn at the
// bottom center of the view from assets/hud/pistol.png, WEAPON_FRAMES square
// frames of WEAPON_W x WEAPON_H side by side (rest, then the frames of the
// shot, each lasting WEAPON_FRAME_NS)
#define FIRE_NS         320000000
#define WEAPON_W        256
#define WEAPON_H        256
#define WEAPON_FRAMES   6
#define WEAPON_FRAME_NS 60000000

_Static_assert((WEAPON_FRAMES - 1) * WEAPON_FRAME_NS <= FIRE_NS, "a shot's animation must end before the next shot");
_Static_assert(WEAPON_W <= WIN_X && WEAPON_H <= VIEW_H, "the weapon does not fit in the view");
_Static_assert(MOVE_SPEED * SPRINT_MULT * MAX_STEP_NS / 1e9 < PLAYER_RADIUS, "a step of MAX_STEP_NS could go through a wall");

// The player carries the light: light_factor (color.c) falls off as
// 1 / (1 + (d / LIGHT_FALLOFF)^2) with the distance d in cells, down to
// LIGHT_AMBIENT far away. Raise LIGHT_FALLOFF to light further.
#define LIGHT_FALLOFF   2.5
#define LIGHT_AMBIENT   0.06
#define MIN_WALL_DIST   0.0001

// Textures, declared by the level (see texture.c)
#define TEX_W           256
#define TEX_H           256
#define PIXEL_FORMAT    SDL_PIXELFORMAT_XRGB8888
// Mipmap levels per texture: level N is (TEX_W >> N) x (TEX_H >> N)
#define MIP_LEVELS      9

_Static_assert(TEX_W > 0 && (TEX_W & (TEX_W - 1)) == 0, "TEX_W must be a power of 2");
_Static_assert(TEX_H > 0 && (TEX_H & (TEX_H - 1)) == 0, "TEX_H must be a power of 2");
_Static_assert((TEX_W >> (MIP_LEVELS - 1)) >= 1 && (TEX_H >> (MIP_LEVELS - 1)) >= 1, "MIP_LEVELS is too high for TEX_W x TEX_H");

// CRT effect (src/crt.c), applied to the whole image: the screen bulges
// like an old convex tube, the image sampled at u * (1 + CRT_CURVE * v²),
// v * (1 + CRT_CURVE * u²) for u, v from -1 to 1 across the screen, so its
// edges bow outwards and its corners fall off the screen; the screen's
// corners are rounded by CRT_CORNER pixels, and the edges darkened by up
// to CRT_VIGNETTE (0 for none); one row in every CRT_SCAN_PERIOD of the
// image is a scanline, darkened by CRT_SCANLINE (0 for none). The
// scanlines are not part of the image: they are drawn over the window's
// own pixels, with the same share of rows at any scale, so a scaled window
// does not make them uneven
#define CRT_CURVE       0.05
#define CRT_CORNER      36
#define CRT_VIGNETTE    0.35
#define CRT_SCAN_PERIOD 3
#define CRT_SCANLINE    0.3

_Static_assert(CRT_SCAN_PERIOD >= 2, "CRT_SCAN_PERIOD must leave rows between the scanlines");
_Static_assert(CRT_CORNER >= 0 && 2 * CRT_CORNER <= WIN_Y, "CRT_CORNER does not fit in the window");

// FPS counter: refreshed every FPS_REFRESH_NS, drawn FPS_SCALE times the
// size of SDL's 8x8 debug font, FPS_MARGIN pixels from the top left corner
#define FPS_REFRESH_NS  500000000
#define FPS_SCALE       2
#define FPS_MARGIN      8

// Minimap: MINIMAP_SIZE pixels square, MINIMAP_MARGIN pixels from the top
// right corner, centered on the player. assets/hud/automap_frame.png, of that
// size, is drawn over it; the map fills what is inside the MINIMAP_BORDER
// outermost pixels, which the frame covers entirely. Each map cell is drawn with a
// MINIMAP_ICON x MINIMAP_ICON icon from assets/minimap (see texture.c), at
// MINIMAP_CELL pixels per cell: equal sizes keep the icons crisp.
// Empty cells show the scene darkened to MINIMAP_DIM / SHADE_ONE under them.
#define MINIMAP_SIZE      256
#define MINIMAP_MARGIN    24
#define MINIMAP_ICON      16
#define MINIMAP_CELL      MINIMAP_ICON
#define MINIMAP_BORDER    13
#define MINIMAP_DIM       (SHADE_ONE / 3)
// Cells within MINIMAP_REVEAL of the player (a square) get explored; the
// others, and everything outside the map, show the unexplored icon
#define MINIMAP_REVEAL    3
#define MINIMAP_WALL      0
#define MINIMAP_FLOOR     1
#define MINIMAP_PLAYER    2
#define MINIMAP_UNEXPLORED 3
#define MINIMAP_DOOR      4
#define MINIMAP_DOOR_LOCKED 5
#define MINIMAP_DOOR_SECRET 6
#define MINIMAP_LEVER     7
#define MINIMAP_PLATE     8
#define NB_MINIMAP_ICONS  9
// Full screen map (M or Tab): the whole level, centered, at least
// FULLMAP_MARGIN pixels from the window edges
#define FULLMAP_MARGIN    32

_Static_assert(MINIMAP_SIZE + 2 * MINIMAP_MARGIN <= WIN_X && MINIMAP_SIZE + 2 * MINIMAP_MARGIN <= WIN_Y, "the minimap does not fit in the window");
_Static_assert(MINIMAP_ICON < MINIMAP_SIZE / 2 - MINIMAP_BORDER, "the player icon does not fit in the minimap");

// Status bar: Wolfenstein 3D's 320x40 bar enlarged HUD_SCALE times
// (assets/hud/status_bar.png, WIN_X x HUD_H, cut from hud.png by
// tools/make_hud.py), drawn at the bottom of the window with the stats over
// its boxes. digits.png holds the digits 0 to 9, HUD_DIGIT_W x HUD_DIGIT_H
// each, side by side, keys.png the gold then the silver key (the same size),
// faces.png HUD_FACES faces of HUD_FACE_W x HUD_FACE_H side by side and
// weapon_icon.png the weapon's silhouette. The numbers are right aligned on
// the HUD_*_X (their right edge, HUD_*_DIGITS digits at most), HUD_NUM_Y is
// the top of the digits, and the keys, the face and the weapon sit at their
// HUD_*_X/Y: all in window pixels, in the bar's own coordinates scaled: change
// them together with the image.
#define HUD_SCALE       4
#define HUD_DIGIT_W     (8 * HUD_SCALE)
#define HUD_DIGIT_H     (16 * HUD_SCALE)
#define HUD_NUM_Y       (16 * HUD_SCALE)
#define HUD_SCORE_X     (96 * HUD_SCALE)
#define HUD_SCORE_DIGITS 6
#define HUD_LIVES_X     (120 * HUD_SCALE)
#define HUD_LIVES_DIGITS 1
#define HUD_HEALTH_X    (192 * HUD_SCALE)
#define HUD_HEALTH_DIGITS 3
#define HUD_AMMO_X      (232 * HUD_SCALE)
#define HUD_AMMO_DIGITS 2
#define HUD_KEYS_X      (240 * HUD_SCALE)
#define HUD_KEYS_Y      (4 * HUD_SCALE)
#define HUD_KEYS_STEP   (16 * HUD_SCALE)
#define HUD_FACE_W      (24 * HUD_SCALE)
#define HUD_FACE_H      (32 * HUD_SCALE)
#define HUD_FACE_X      (136 * HUD_SCALE)
#define HUD_FACE_Y      (4 * HUD_SCALE)
#define HUD_WEAPON_W    (48 * HUD_SCALE)
#define HUD_WEAPON_H    (24 * HUD_SCALE)
#define HUD_WEAPON_X    (256 * HUD_SCALE)
#define HUD_WEAPON_Y    (8 * HUD_SCALE)
#define NB_KEYS         2

// A border around the 3D view (its top, left and right edges, the status bar
// being under it): HUD_BORDER pixels in the color of the bar's background
// (its top left pixel), then inside it a line of HUD_EDGE pixels all around
// the view, dark on its top and left and light on its bottom and right, like
// Wolfenstein 3D's. The minimap lies inside both (MINIMAP_MARGIN).
#define HUD_BORDER      (4 * HUD_SCALE)
#define HUD_EDGE        HUD_SCALE
#define HUD_EDGE_DARK   0xFF000000
#define HUD_EDGE_LIGHT  0xFF005858
_Static_assert(HUD_BORDER + HUD_EDGE <= MINIMAP_MARGIN, "the border covers the minimap");
// The face of the status bar looks at one of three ways (FACE_LOOKS), and
// changes every FACE_NS; it hurts one level more every FACE_HEALTH_STEP
// health points lost (FACE_LEVELS levels), and FACE_DEAD shows at no health.
// The faces of faces.png are the looks of each level in turn, then these.
#define FACE_LOOKS      3
#define FACE_LEVELS     7
#define FACE_HEALTH_STEP 16
#define FACE_DEAD       (FACE_LOOKS * FACE_LEVELS + 1)
#define HUD_FACES       (FACE_LOOKS * FACE_LEVELS + 3)
#define FACE_NS         700000000

_Static_assert(WIN_X == 320 * HUD_SCALE, "the status bar must span the window");
_Static_assert(HUD_H == 40 * HUD_SCALE, "the status bar's height is not the image's");
_Static_assert(HUD_FACES == 24, "faces.png does not hold these faces");

// Shade factors are fixed point: SHADE_ONE is full brightness
#define SHADE_SHIFT     8
#define SHADE_ONE       (1 << SHADE_SHIFT)

// shade_pixel multiplies 8-bit channels packed 16 bits apart by the factor
_Static_assert(SHADE_SHIFT <= 8, "SHADE_ONE must be at most 256 for shade_pixel");

// Structures

// A texture with its mip chain in both layouts: wall[l] is column-major
// (x * h + y), as walls are drawn as vertical strips, and flat[l] is
// row-major, for floors and ceilings. Level l is (TEX_W >> l) x (TEX_H >> l)
// and each chain is one allocation, owned by [0].
typedef struct      s_texture
{
  Uint32          *wall[MIP_LEVELS];
  Uint32          *flat[MIP_LEVELS];
} t_texture;

// A sprite image: its mip chain, column-major like t_texture.wall, in
// ARGB8888 with the alpha kept. Level l is (TEX_W >> l) x (TEX_H >> l) and
// the chain is one allocation, owned by mip[0]. icon is its MINIMAP_ICON
// square minimap icon, row-major ARGB8888, or NULL if it has none.
typedef struct      s_sprite_tex
{
  Uint32          *mip[MIP_LEVELS];
  Uint32          *icon;
} t_sprite_tex;

// A pixel of the screen seen through the CRT effect: the image's pixel src
// (y * WIN_X + x) at the top left of the 2x2 it samples bilinearly, the
// weights fx and fy (0..255, /256) of the pixels right of and below it,
// and its brightness, shade / SHADE_ONE (0: black).
typedef struct      s_crt_px
{
  Uint32          src;
  Uint8           fx;
  Uint8           fy;
  Uint16          shade;
} t_crt_px;

typedef struct      s_sdl
{
  SDL_Window      *window;
  SDL_Renderer    *renderer;
  SDL_Texture     *screen;
  Uint32          *buffer;
  t_crt_px        *crt_map;
  Uint16          *crt_span;
  Uint32          *crt_buffer;
  bool            crt_on;
  t_texture       *textures;
  int             nb_textures;
  t_sprite_tex    *sprite_tex;
  int             nb_sprite_tex;
  Uint64          fps_time;
  int             fps_frames;
  double          fps;
  Uint32          minimap_icons[NB_MINIMAP_ICONS][MINIMAP_ICON * MINIMAP_ICON];
  Uint32          *minimap_frame;
  Uint32          *hud_bar;
  Uint32          *hud_digits;
  Uint32          *hud_keys;
  Uint32          *hud_faces;
  Uint32          *hud_weapon;
  Uint32          *weapon_img;
  bool            map_open;
} t_sdl;

// One cell of the level. Textures are indices in the level's texture list:
// a wall has one per face, a floor or door cell its floor and ceiling (-1
// where unused). sprite is the index of the sprite standing at the center
// of a floor cell in the level's sprite list, or -1. door is the index of
// a door cell's door in the level's doors, mech the index of the cell's
// mechanism in the level's mechs, or -1. item (PICKUP_*) and amount are
// the pickup lying on the cell, which has a sprite then; while the level is
// parsed, a door cell keeps the key it needs (KEY_*, or 0) in amount.
typedef struct      s_cell
{
  int             type;
  int             wall_tex[NB_FACES];
  int             floor_tex;
  int             ceiling_tex;
  int             sprite;
  int             door;
  int             mech;
  int             item;
  int             amount;
  bool            explored;
} t_cell;

// A door in cell (x, y): a panel across the middle of the cell, textured
// with tex, between two walls. axis is the map axis the way through it
// follows (0: x, the panel lies on the line x + 0.5; 1: y). open goes from
// 0 (closed) to 1 (slid fully aside); it slides from `from` towards target
// (true: open) since anim_start (see mechanism.c). A linked door, the
// target of a lever or a plate, only moves through them. A door with a key
// (KEY_*, or 0) only opens for a player who holds it.
typedef struct      s_door
{
  int             x;
  int             y;
  int             axis;
  int             tex;
  int             key;
  bool            linked;
  bool            target;
  double          from;
  double          open;
  Uint64          anim_start;
} t_door;

// A mechanism in cell (x, y), of type MECH_*. on is the state of a lever
// (shown by tex_off or tex_on on every face of its wall) and whether a
// secret wall has opened into open_cell. The targets of a lever or a plate
// are cell indices (x * size_y + y) of doors and secret walls; a
// teleporter sends the player to (dest_x, dest_y), stairs to that cell of
// level_file, facing dest_facing.
typedef struct      s_mech
{
  int             type;
  int             x;
  int             y;
  bool            on;
  int             tex_off;
  int             tex_on;
  t_cell          open_cell;
  int             targets[MAX_LINKS];
  int             nb_targets;
  int             dest_x;
  int             dest_y;
  int             dest_facing;
  char            *level_file;
} t_mech;

// A sprite placed in the level, at (x, y) in map coordinates (the center of
// its cell), with the pickup it is, if any (PICKUP_*, see the cell). dist is
// scratch space: the squared distance to the player, set by draw_sprites to
// sort the sprites every frame.
typedef struct      s_prop
{
  double          x;
  double          y;
  int             sprite;
  int             item;
  int             amount;
  double          dist;
} t_prop;

// The level: its name (the file it was parsed from, which identifies it
// across loads), size_x rows (map x, lines of the level file) by size_y columns
// (map y), cell (x, y) at cells[x * size_y + y], the PNG of each texture and
// of each sprite image (whether it blocks the way, and the PNG of its
// minimap icon or NULL), the sprites placed in the grid (props, one per
// cell whose sprite is not -1), the doors (one per door cell) and the
// mechanisms (one per cell whose mech is not -1). exit is the stairs the
// player just arrived on (an index in mechs), or -1: the main loop then
// changes level (see take_stairs). taken lists the cells (x * size_y + y)
// whose pickup the player took since the level was loaded.
typedef struct      s_level
{
  char            *name;
  int             *taken;
  int             nb_taken;
  int             size_x;
  int             size_y;
  t_cell          *cells;
  int             start_x;
  int             start_y;
  int             start_facing;
  int             nb_textures;
  char            *texture_files[MAX_TEXTURES];
  int             nb_sprites;
  char            *sprite_files[MAX_SPRITES];
  bool            sprite_solid[MAX_SPRITES];
  char            *sprite_icons[MAX_SPRITES];
  t_prop          *props;
  int             nb_props;
  t_door          *doors;
  int             nb_doors;
  t_mech          *mechs;
  int             nb_mechs;
  int             exit;
} t_level;

// The weapon in hand: whether it fired, and when (see weapon.c)
typedef struct      s_weapon
{
  bool            shot;
  Uint64          shot_time;
} t_weapon;

// A walk through the grid from the player's cell along their direction,
// cell by cell (see dda.c, like perform_dda in render.c)
typedef struct      s_dda
{
  int             map_x;
  int             map_y;
  int             step_x;
  int             step_y;
  double          delta_x;
  double          delta_y;
  double          side_x;
  double          side_y;
} t_dda;

// What the player carries, shown by the status bar: health, ammunition,
// score, lives and the keys held (a mask of KEY_*)
typedef struct      s_stats
{
  int             health;
  int             ammo;
  int             score;
  int             lives;
  int             keys;
} t_stats;

// The player: the view drawn this frame (position, angle, direction,
// camera plane), the cell of the position, the plate the player stands on
// that could not trigger yet (an index in mechs, or -1) and what they carry
typedef struct      s_player
{
  double          pos_x;
  double          pos_y;
  double          angle;
  double          dir_x;
  double          dir_y;
  double          plane_x;
  double          plane_y;
  int             cell_x;
  int             cell_y;
  int             pending_plate;
  t_stats         stats;
  t_weapon        weapon;
} t_player;

// The movement asked this frame: forward (or back) and strafe to the right
// (or left), each -1, 0 or 1, and whether the player sprints
typedef struct      s_move
{
  int             forward;
  int             strafe;
  bool            sprint;
} t_move;

// One ray of the wall pass, cast for each screen column (see render.c).
// hit is false when the ray left the level without meeting a wall or a
// door panel; otherwise (map_x, map_y) is the cell hit and face the face
// it hit (for a door, the side of the panel). tex_shift is the part of a
// door slid aside, which shifts its texture.
typedef struct      s_ray
{
  double          dir_x;
  double          dir_y;
  int             map_x;
  int             map_y;
  double          side_dist_x;
  double          side_dist_y;
  double          delta_dist_x;
  double          delta_dist_y;
  int             step_x;
  int             step_y;
  int             side;
  bool            hit;
  int             face;
  int             tex;
  double          tex_shift;
  int             line_height;
  int             draw_start;
  int             draw_end;
  double          perp_wall_dist;
} t_ray;

// A pickup taken in a level the player left: levels are reloaded from their
// file when the player comes back, which then drops the pickups listed here
typedef struct      s_taken
{
  char            *level;
  int             cell;
} t_taken;

typedef struct      s_game
{
  t_sdl           sdl;
  t_level         level;
  t_player        player;
  t_taken         *taken;
  int             nb_taken;
} t_game;

// Proto
const char *get_base_path(void);
int       load_level(t_level *level, const char *file);
int       parse_level(t_level *level, const char *name, const char *text);
void      free_level(t_level *level);
Uint32    light_factor(double distance);
int       mip_level(double foot_u, double foot_v);
int       load_textures(t_sdl *sdl, const t_level *level);
int       load_sprite_textures(t_sdl *sdl, const t_level *level);
void      free_level_textures(t_sdl *sdl);
void      free_textures(t_sdl *sdl);
int       init_crt(t_sdl *sdl);
void      free_crt(t_sdl *sdl);
void      apply_crt(t_sdl *sdl);
int       scanline_pitch(int height, int *thickness);
void      draw_scanlines(SDL_Renderer *renderer);
void      update_fps(t_sdl *sdl);
void      draw_fps(t_sdl *sdl);
int       load_minimap_icons(t_sdl *sdl);
int       load_hud_images(t_sdl *sdl);
void      draw_border(t_sdl *sdl);
void      draw_hud(t_game *game, Uint64 now);
int       face_image(int health, Uint64 now);
void      draw_weapon(t_game *game, Uint64 now);
void      dda_start(t_dda *dda, const t_player *player);
double    dda_next(t_dda *dda);
bool      fire_weapon(t_player *player, Uint64 now);
int       weapon_frame(const t_player *player, Uint64 now);
double    shot_range(const t_player *player, const t_level *level);
void      init_stats(t_stats *stats);
bool      pick_up(t_stats *stats, int item, int amount);
void      cast_column(const t_level *level, const t_player *player, t_ray *ray, int x);
void      render_scene(t_game *game);
void      draw_sprites(t_game *game, const double *zbuffer);
void      draw_minimap(t_game *game);
void      draw_full_map(t_game *game);
void      init_player(t_player *player, t_level *level);
void      place_player(t_player *player, t_level *level, int x, int y, int facing);
void      turn_player(t_player *player, double delta);
bool      cell_walkable(const t_level *level, int x, int y);
bool      can_occupy(const t_level *level, double x, double y);
void      move_player(t_player *player, t_level *level, double dx, double dy, Uint64 now);
void      update_player(t_player *player, t_level *level, const t_move *move, Uint64 dt, Uint64 now);
void      player_use(t_player *player, t_level *level, Uint64 now);
bool      door_passable(const t_door *door);
void      update_doors(t_level *level, Uint64 now);
bool      toggle_door(t_level *level, t_door *door, const t_player *player, Uint64 now);
t_cell    *aimed_cell(const t_player *player, const t_level *level);
t_door    *front_door(const t_player *player, const t_level *level);
t_mech    *front_lever(const t_player *player, const t_level *level);
bool      can_use(const t_player *player, const t_level *level);
void      use_front(t_player *player, t_level *level, Uint64 now);
bool      trigger_mech(t_level *level, t_mech *mech, const t_player *player, Uint64 now);
int       take_stairs(t_game *game);
void      remove_pickup(t_level *level, int x, int y);
void      free_taken(t_game *game);

/*
** Cell (x, y) of the level, or NULL outside it.
*/
static inline t_cell *level_cell(const t_level *level, int x, int y)
{
  if (x < 0 || y < 0 || x >= level->size_x || y >= level->size_y)
    return (NULL);
  return (&level->cells[x * level->size_y + y]);
}

/*
** Scales a pixel's channels by factor / SHADE_ONE, so it can only darken:
** factors above SHADE_ONE are clamped. Red and blue are scaled with a single
** multiply, which needs factor <= 256 so red stays within 32 bits.
** Defined here so it is inlined in the per-pixel loops, where the clamp on
** the loop-invariant factor is hoisted out.
*/
static inline Uint32 shade_pixel(Uint32 pixel, Uint32 factor)
{
  Uint32      rb;
  Uint32      g;

  if (factor > SHADE_ONE)
    factor = SHADE_ONE;
  rb = (((pixel & 0xFF00FF) * factor) >> SHADE_SHIFT) & 0xFF00FF;
  g = (((pixel & 0x00FF00) * factor) >> SHADE_SHIFT) & 0x00FF00;
  return (rb | g);
}

/*
** Draws the ARGB8888 pixel src over the XRGB8888 pixel dst. The alpha is
** mapped from 0..255 to 0..256, so that 255 copies src exactly. Red and blue
** are blended with a single multiply, as in shade_pixel.
*/
static inline Uint32 blend_pixel(Uint32 dst, Uint32 src)
{
  Uint32      a;
  Uint32      rb;
  Uint32      g;

  a = src >> 24;
  a += a >> 7;
  rb = (((src & 0xFF00FF) * a + (dst & 0xFF00FF) * (256 - a)) >> 8) & 0xFF00FF;
  g = (((src & 0x00FF00) * a + (dst & 0x00FF00) * (256 - a)) >> 8) & 0x00FF00;
  return (rb | g);
}

#endif /* !RAYCASTER_H_ */