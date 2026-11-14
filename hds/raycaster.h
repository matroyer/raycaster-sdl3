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

// Shade factors are fixed point: SHADE_ONE is full brightness
#define SHADE_ONE       256

// Structures
typedef struct      s_sdl
{
  SDL_Window      *window;
  SDL_Renderer    *renderer;
  SDL_Texture     *screen;
  Uint32          *buffer;
  Uint32          *textures[NB_TEX][MIP_LEVELS];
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
int       mip_level(double texels_per_pixel);
int       load_textures(t_sdl *sdl);
void      free_textures(t_sdl *sdl);

/*
** Scales a pixel's channels by factor / SHADE_ONE. Red and blue are scaled
** with a single multiply: each 8-bit channel times 256 still fits below the
** next one. Defined here so it is inlined in the per-pixel loops.
*/
static inline Uint32 shade_pixel(Uint32 pixel, Uint32 factor)
{
  Uint32      rb;
  Uint32      g;

  rb = (((pixel & 0xFF00FF) * factor) >> 8) & 0xFF00FF;
  g = (((pixel & 0x00FF00) * factor) >> 8) & 0x00FF00;
  return (rb | g);
}

#endif /* !RAYCASTER_H_ */