/*
** crt.c
*/

#include "raycaster.h"

/*
** Coverage of a source point (x, y), in source pixels, by the screen: a
** rectangle of WIN_X x WIN_Y with corners rounded by CRT_CORNER. It is the
** signed distance to that rounded rectangle turned into 0 (outside) .. 1
** (inside), over one pixel, so the edges are antialiased. Taken in the
** source image, the rounded rectangle follows the bulge of the screen.
*/
static double crt_cover(double x, double y)
{
  double      qx;
  double      qy;
  double      dist;

  qx = SDL_fabs(x - WIN_X / 2.0) - (WIN_X / 2.0 - CRT_CORNER);
  qy = SDL_fabs(y - WIN_Y / 2.0) - (WIN_Y / 2.0 - CRT_CORNER);
  dist = SDL_sqrt(SDL_pow(SDL_max(qx, 0.0), 2) + SDL_pow(SDL_max(qy, 0.0), 2)) + SDL_min(SDL_max(qx, qy), 0.0) - CRT_CORNER;
  return (SDL_clamp(0.5 - dist, 0.0, 1.0));
}

/*
** The texel left of (or above) pos, a source coordinate in pixels whose
** centers lie at i + 0.5, and the weight of the next one in 0..256, for
** bilinear sampling. Kept within the image: the edges repeat.
*/
static int    crt_texel(double pos, int size, Uint8 *frac)
{
  double      at;
  int         texel;

  at = SDL_clamp(pos - 0.5, 0.0, size - 1.0);
  texel = SDL_min((int)at, size - 2);
  *frac = (Uint8)SDL_min(SDL_lround((at - texel) * 256), 255);
  return (texel);
}

/*
** Builds the table of the CRT effect: for each pixel of the screen, the
** point of the image it shows and how bright it is. With u and v the
** pixel's position from -1 to 1 across the screen, the image is sampled at
** u * (1 + CRT_CURVE * v²), v * (1 + CRT_CURVE * u²): the middle is left
** as is and the edges bow outwards, as on a convex tube, so the image's
** corners fall off the screen. The brightness is the screen's coverage
** (crt_cover: black past the edges and in the rounded corners) times a
** vignette that darkens the edges by up to CRT_VIGNETTE, times the
** scanlines: the last row of every CRT_SCAN_PERIOD is darkened by
** CRT_SCANLINE. They follow the screen's rows, not the bulge, as the
** tube's beam does.
*/
int           init_crt(t_sdl *sdl)
{
  t_crt_px    *px;
  double      u;
  double      v;
  double      sx;
  double      sy;
  double      light;

  sdl->crt_map = SDL_malloc(WIN_X * WIN_Y * sizeof(t_crt_px));
  sdl->crt_buffer = SDL_calloc(WIN_X * WIN_Y, sizeof(Uint32));
  if (!sdl->crt_map || !sdl->crt_buffer)
  {
    fprintf(stderr,"CRT effect allocation failed\n");
    return (-1);
  }
  for (int y = 0; y < WIN_Y; y++)
    for (int x = 0; x < WIN_X; x++)
    {
      px = &sdl->crt_map[y * WIN_X + x];
      u = (x + 0.5) * 2.0 / WIN_X - 1.0;
      v = (y + 0.5) * 2.0 / WIN_Y - 1.0;
      sx = (u * (1.0 + CRT_CURVE * v * v) + 1.0) * WIN_X / 2.0;
      sy = (v * (1.0 + CRT_CURVE * u * u) + 1.0) * WIN_Y / 2.0;
      light = crt_cover(sx, sy) * (1.0 - CRT_VIGNETTE * (u * u + v * v) / 2.0);
      if (y % CRT_SCAN_PERIOD == CRT_SCAN_PERIOD - 1)
        light *= 1.0 - CRT_SCANLINE;
      px->shade = (Uint16)SDL_lround(light * SHADE_ONE);
      px->src = crt_texel(sy, WIN_Y, &px->fy) * WIN_X + crt_texel(sx, WIN_X, &px->fx);
    }
  return (0);
}

void          free_crt(t_sdl *sdl)
{
  SDL_free(sdl->crt_map);
  sdl->crt_map = NULL;
  SDL_free(sdl->crt_buffer);
  sdl->crt_buffer = NULL;
}

/*
** Mixes the XRGB8888 pixels a and b, f / 256 of b. Red and blue are mixed
** with a single multiply, as in blend_pixel.
*/
static inline Uint32 crt_mix(Uint32 a, Uint32 b, Uint32 f)
{
  Uint32      rb;
  Uint32      g;

  rb = (((a & 0xFF00FF) * (256 - f) + (b & 0xFF00FF) * f) >> 8) & 0xFF00FF;
  g = (((a & 0x00FF00) * (256 - f) + (b & 0x00FF00) * f) >> 8) & 0x00FF00;
  return (rb | g);
}

/*
** Draws the buffer through the CRT effect into crt_buffer, which is what
** goes to the screen: each pixel samples its point of the image
** bilinearly (the bulge stretches the image a little towards the edges)
** and is shaded by the table.
*/
void          apply_crt(t_sdl *sdl)
{
  const t_crt_px *px;
  const Uint32   *src;
  Uint32         top;
  Uint32         bottom;

  for (int i = 0; i < WIN_X * WIN_Y; i++)
  {
    px = &sdl->crt_map[i];
    if (px->shade == 0)
    {
      sdl->crt_buffer[i] = 0;
      continue;
    }
    src = &sdl->buffer[px->src];
    top = crt_mix(src[0], src[1], px->fx);
    bottom = crt_mix(src[WIN_X], src[WIN_X + 1], px->fx);
    sdl->crt_buffer[i] = shade_pixel(crt_mix(top, bottom, px->fy), px->shade);
  }
}
