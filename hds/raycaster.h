/*
** raycaster.h
*/

#ifndef RAYCASTER_H_
#define RAYCASTER_H_

// System includes
#include <SDL3/SDL.h>
#include <stdio.h>
#include <math.h>

// Window
#define WIN_X           1280
#define WIN_Y           720

// Level loaded at start, relative to the executable (format in level.c)
#define LEVEL_FILE      "levels/level1.txt"
// Most textures a level can declare
#define MAX_TEXTURES    32
// Most sprite images a level can declare (see level.c and sprite.c)
#define MAX_SPRITES     32
// Sprites fade out as they come closer than SPRITE_FADE (in cells, along
// the view) and vanish at SPRITE_NEAR, so walking through a non solid one
// does not blow it up to fill the screen. Solid ones never come that close.
#define SPRITE_NEAR     0.2
#define SPRITE_FADE     0.7
// Cell types. A door is a floor cell with a sliding panel across its
// middle (see render.c and mechanism.c).
#define CELL_FLOOR      0
#define CELL_WALL       1
#define CELL_DOOR       2
// Time a door takes to slide fully open or closed
#define DOOR_ANIM_NS    600000000
// Mechanisms (see mechanism.c): a lever is a wall used from the front, a
// plate a floor that triggers when stepped on, both toggling their targets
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

// The player moves on the grid: it stands at the center of a cell and faces
// one of the 4 directions, facing f looking along angle f * pi / 2 (see
// player.c): 0 is south (+x), 1 east (+y), 2 north (-x), 3 west (-y).
// PLANE_LEN sets the field of view.
#define FACING_S        0
#define FACING_E        1
#define FACING_N        2
#define FACING_W        3
#define PLANE_LEN       0.66
// Duration of the animation of one step or one quarter turn
#define MOVE_ANIM_NS    200000000
// A step into a wall bumps: the view moves BUMP_DIST cells towards it and
// back over BUMP_ANIM_NS
#define BUMP_ANIM_NS    150000000
#define BUMP_DIST       0.12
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
_Static_assert((TEX_W >> (MIP_LEVELS - 1)) >= 1 && (TEX_H >> (MIP_LEVELS - 1)) >= 1,
               "MIP_LEVELS is too high for TEX_W x TEX_H");

// FPS counter: refreshed every FPS_REFRESH_NS, drawn FPS_SCALE times the
// size of SDL's 8x8 debug font, FPS_MARGIN pixels from the top left corner
#define FPS_REFRESH_NS  500000000
#define FPS_SCALE       2
#define FPS_MARGIN      8

// Minimap: MINIMAP_SIZE pixels square, MINIMAP_MARGIN pixels from the top
// right corner, centered on the player. pics/hud/automap_frame.png, of that
// size, is drawn over it; the map fills what is inside the MINIMAP_BORDER
// outermost pixels, which the frame covers entirely. Each map cell is drawn with a
// MINIMAP_ICON x MINIMAP_ICON icon from pics/minimap (see texture.c), at
// MINIMAP_CELL pixels per cell: equal sizes keep the icons crisp.
// Empty cells show the scene darkened to MINIMAP_DIM / SHADE_ONE under them.
#define MINIMAP_SIZE      256
#define MINIMAP_MARGIN    8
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

_Static_assert(MINIMAP_SIZE + 2 * MINIMAP_MARGIN <= WIN_X
               && MINIMAP_SIZE + 2 * MINIMAP_MARGIN <= WIN_Y,
               "the minimap does not fit in the window");
_Static_assert(MINIMAP_ICON < MINIMAP_SIZE / 2 - MINIMAP_BORDER,
               "the player icon does not fit in the minimap");

// Player actions, in the order of the HUD buttons (2 rows of 3)
#define ACT_TURN_LEFT     0
#define ACT_FORWARD       1
#define ACT_TURN_RIGHT    2
#define ACT_STRAFE_LEFT   3
#define ACT_BACK          4
#define ACT_STRAFE_RIGHT  5
#define NB_ACTIONS        6
// Uses what is in front of the player (a door): Space or a click in the 3D
// view, not a HUD button, so it comes after NB_ACTIONS
#define ACT_USE           6

// HUD: the action buttons, HUD_ICON pixels square with HUD_GAP pixels
// between them, centered at the bottom of the screen, HUD_MARGIN pixels
// from the bottom edge. Each button has an icon per state (see texture.c).
#define HUD_ICON          64
#define HUD_GAP           4
#define HUD_MARGIN        8
#define HUD_COLS          3
#define HUD_ROWS          2
#define HUD_W             (HUD_COLS * HUD_ICON + (HUD_COLS - 1) * HUD_GAP)
#define HUD_H             (HUD_ROWS * HUD_ICON + (HUD_ROWS - 1) * HUD_GAP)
#define HUD_LEFT          ((WIN_X - HUD_W) / 2)
#define HUD_TOP           (WIN_Y - HUD_MARGIN - HUD_H)
#define HUD_NORMAL        0
#define HUD_HOVER         1
#define HUD_PRESSED       2
#define HUD_DISABLED      3
#define NB_HUD_STATES     4

_Static_assert(HUD_COLS * HUD_ROWS == NB_ACTIONS, "one HUD button per action");
_Static_assert(HUD_W <= WIN_X && HUD_H + HUD_MARGIN <= WIN_Y,
               "the HUD does not fit in the window");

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

typedef struct      s_sdl
{
  SDL_Window      *window;
  SDL_Renderer    *renderer;
  SDL_Texture     *screen;
  Uint32          *buffer;
  t_texture       *textures;
  int             nb_textures;
  t_sprite_tex    *sprite_tex;
  int             nb_sprite_tex;
  Uint64          fps_time;
  int             fps_frames;
  double          fps;
  Uint32          minimap_icons[NB_MINIMAP_ICONS][MINIMAP_ICON * MINIMAP_ICON];
  Uint32          *minimap_frame;
  Uint32          *hud_icons;
  int             hud_hover;
  int             hud_pressed;
  bool            view_pressed;
  bool            map_open;
} t_sdl;

// One cell of the level. Textures are indices in the level's texture list:
// a wall has one per face, a floor or door cell its floor and ceiling (-1
// where unused). sprite is the index of the sprite standing at the center
// of a floor cell in the level's sprite list, or -1. door is the index of
// a door cell's door in the level's doors, mech the index of the cell's
// mechanism in the level's mechs, or -1.
typedef struct      s_cell
{
  int             type;
  int             wall_tex[NB_FACES];
  int             floor_tex;
  int             ceiling_tex;
  int             sprite;
  int             door;
  int             mech;
  bool            explored;
} t_cell;

// A door in cell (x, y): a panel across the middle of the cell, textured
// with tex, between two walls. axis is the map axis the way through it
// follows (0: x, the panel lies on the line x + 0.5; 1: y). open goes from
// 0 (closed) to 1 (slid fully aside); it slides from `from` towards target
// (true: open) since anim_start (see mechanism.c). A linked door, the
// target of a lever or a plate, only moves through them.
typedef struct      s_door
{
  int             x;
  int             y;
  int             axis;
  int             tex;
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
// its cell). dist is scratch space: the squared distance to the player, set
// by draw_sprites to sort the sprites every frame.
typedef struct      s_prop
{
  double          x;
  double          y;
  int             sprite;
  double          dist;
} t_prop;

// The level: size_x rows (map x, lines of the level file) by size_y columns
// (map y), cell (x, y) at cells[x * size_y + y], the PNG of each texture and
// of each sprite image (whether it blocks the way, and the PNG of its
// minimap icon or NULL), the sprites placed in the grid (props, one per
// cell whose sprite is not -1), the doors (one per door cell) and the
// mechanisms (one per cell whose mech is not -1). exit is the stairs the
// player just arrived on (an index in mechs), or -1: the main loop then
// changes level (see take_stairs).
typedef struct      s_level
{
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

// The player: its grid state (cell and facing), the animation towards it
// (or the bump against a wall, towards bump_facing), the action queued
// during the animation (-1 if none), and the view drawn this frame
// (position, direction, camera plane)
typedef struct      s_player
{
  int             cell_x;
  int             cell_y;
  int             facing;
  bool            moving;
  Uint64          anim_start;
  double          from_x;
  double          from_y;
  double          from_angle;
  double          to_angle;
  bool            bumping;
  int             bump_facing;
  int             queued;
  double          pos_x;
  double          pos_y;
  double          dir_x;
  double          dir_y;
  double          plane_x;
  double          plane_y;
} t_player;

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

typedef struct      s_game
{
  t_sdl           sdl;
  t_level         level;
  t_player        player;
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
void      update_fps(t_sdl *sdl);
void      draw_fps(t_sdl *sdl);
int       load_minimap_icons(t_sdl *sdl);
int       load_hud_icons(t_sdl *sdl);
void      cast_column(const t_level *level, const t_player *player,
                      t_ray *ray, int x);
void      render_scene(t_game *game);
void      draw_sprites(t_game *game, const double *zbuffer);
void      draw_minimap(t_game *game);
void      draw_full_map(t_game *game);
void      init_player(t_player *player, t_level *level);
void      place_player(t_player *player, t_level *level, int x, int y,
                       int facing);
void      update_player(t_player *player, t_level *level);
int       player_can(const t_player *player, const t_level *level, int action);
void      player_action(t_player *player, t_level *level, int action);
bool      door_passable(const t_door *door);
void      update_doors(t_level *level, Uint64 now);
bool      toggle_door(t_level *level, t_door *door, const t_player *player,
                      Uint64 now);
t_door    *front_door(const t_player *player, const t_level *level);
t_mech    *front_lever(const t_player *player, const t_level *level);
bool      can_use(const t_player *player, const t_level *level);
void      use_front(t_player *player, t_level *level, Uint64 now);
void      trigger_mech(t_level *level, t_mech *mech, const t_player *player,
                       Uint64 now);
int       take_stairs(t_game *game);
bool      view_use_at(const t_level *level, const t_player *player,
                      float x, float y);
int       hud_button_at(float x, float y);
void      draw_hud(t_game *game);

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