/*
** raycaster.h
*/

#ifndef RAYCASTER_H_
#define RAYCASTER_H_

// System includes
#include <SDL3/SDL.h>
#include <stdio.h>
#include <math.h>

// Map
#define mapWidth 24
#define mapHeight 24

extern int worldMap[mapWidth][mapHeight];

// Initial values
#define WIN_X           1280
#define WIN_Y           720
// The player moves on the grid: it stands at the center of a cell and faces
// one of the 4 directions, facing f looking along angle f * pi / 2 (see
// player.c). Facing 2 looks towards -x. PLANE_LEN sets the field of view.
#define INIT_P_CELL_X   22
#define INIT_P_CELL_Y   12
#define INIT_P_FACING   2
#define PLANE_LEN       0.66
// Duration of the animation of one step or one quarter turn
#define MOVE_ANIM_NS    200000000
// The player carries the light: light_factor (color.c) falls off as
// 1 / (1 + (d / LIGHT_FALLOFF)^2) with the distance d in cells, down to
// LIGHT_AMBIENT far away. Raise LIGHT_FALLOFF to light further.
#define LIGHT_FALLOFF   2.5
#define LIGHT_AMBIENT   0.06
#define MIN_WALL_DIST   0.0001

// Textures (one per nonzero map value, plus floor and ceiling, see texture.c)
#define TEX_W           256
#define TEX_H           256
#define NB_WALL_TEX     5
#define FLOOR_TEX       (NB_WALL_TEX + 1)
#define CEILING_TEX     (NB_WALL_TEX + 2)
#define NB_TEX          (NB_WALL_TEX + 3)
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
#define NB_MINIMAP_ICONS  4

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
typedef struct      s_sdl
{
  SDL_Window      *window;
  SDL_Renderer    *renderer;
  SDL_Texture     *screen;
  Uint32          *buffer;
  Uint32          *textures[NB_TEX][MIP_LEVELS];
  Uint64          fps_time;
  int             fps_frames;
  double          fps;
  Uint32          minimap_icons[NB_MINIMAP_ICONS][MINIMAP_ICON * MINIMAP_ICON];
  Uint32          *minimap_frame;
  Uint32          *hud_icons;
  int             hud_hover;
  int             hud_pressed;
} t_sdl;

typedef struct      s_raycaster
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
  bool            explored[mapWidth][mapHeight];
  double          player_pos_x;
  double          player_pos_y;
  double          player_dir_x;
  double          player_dir_y;
  double          player_plane_x;
  double          player_plane_y;
  double          ray_dir_x;
  double          ray_dir_y;
  int             map_x;
  int             map_y;
  double          side_dist_x;
  double          side_dist_y;
  double          delta_dist_x;
  double          delta_dist_y;
  int             step_x;
  int             step_y;
  int             side;
  int             line_height;
  int             draw_start;
  int             draw_end;
  double          perp_wall_dist;
} t_raycaster;

// Proto
Uint32    light_factor(double distance);
int       mip_level(double foot_u, double foot_v);
int       load_textures(t_sdl *sdl);
void      free_textures(t_sdl *sdl);
void      update_fps(t_sdl *sdl);
void      draw_fps(t_sdl *sdl);
int       load_minimap_icons(t_sdl *sdl);
int       load_hud_icons(t_sdl *sdl);
void      draw_minimap(t_sdl *sdl, t_raycaster *rc);
void      init_player(t_raycaster *rc);
void      update_player(t_raycaster *rc);
int       player_can(t_raycaster *rc, int action);
void      player_action(t_raycaster *rc, int action);
int       hud_button_at(float x, float y);
void      draw_hud(t_sdl *sdl, t_raycaster *rc);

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