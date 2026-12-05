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
#define INIT_P_POS_X    22
#define INIT_P_POS_Y    12
#define INIT_P_DIR_X    -1
#define INIT_P_DIR_Y    0
#define INIT_P_PLANE_X  0
#define INIT_P_PLANE_Y  0.66
#define MV_SPEED        0.199
#define ROT_SPEED       0.1745
#define AMB_LIGHT       7
#define MIN_WALL_DIST   0.0001
#define PLAYER_MARGIN   0.2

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
// right corner, centered on the player. Each map cell is drawn with a
// MINIMAP_ICON x MINIMAP_ICON icon from pics/minimap (see texture.c), at
// MINIMAP_CELL pixels per cell: equal sizes keep the icons crisp.
// Empty cells show the scene darkened to MINIMAP_DIM / SHADE_ONE under them.
#define MINIMAP_SIZE      240
#define MINIMAP_MARGIN    8
#define MINIMAP_ICON      16
#define MINIMAP_CELL      MINIMAP_ICON
#define MINIMAP_BORDER    2
#define MINIMAP_DIM       (SHADE_ONE / 3)
#define MINIMAP_FRAME     0xC0C0C0
#define MINIMAP_OUTSIDE   0x000000
#define MINIMAP_WALL      0
#define MINIMAP_FLOOR     1
#define MINIMAP_PLAYER    2
#define NB_MINIMAP_ICONS  3

_Static_assert(MINIMAP_SIZE + 2 * MINIMAP_MARGIN <= WIN_X
               && MINIMAP_SIZE + 2 * MINIMAP_MARGIN <= WIN_Y,
               "the minimap does not fit in the window");
_Static_assert(MINIMAP_ICON < MINIMAP_SIZE / 2 - MINIMAP_BORDER,
               "the player icon does not fit in the minimap");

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
} t_sdl;

typedef struct      s_raycaster
{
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
Uint32    night_factor(double distance);
int       mip_level(double foot_u, double foot_v);
int       load_textures(t_sdl *sdl);
void      free_textures(t_sdl *sdl);
void      update_fps(t_sdl *sdl);
void      draw_fps(t_sdl *sdl);
int       load_minimap_icons(t_sdl *sdl);
void      draw_minimap(t_sdl *sdl, t_raycaster *rc);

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

#endif /* !RAYCASTER_H_ */