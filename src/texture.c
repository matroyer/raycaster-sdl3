/*
** texture.c
*/

#include "raycaster.h"

/*
** Texture used for each map value: index N is drawn for walls equal to N.
** Index 0 is empty space and has no texture.
** FLOOR_TEX and CEILING_TEX hold the floor and the ceiling.
*/
static const char *g_texture_files[NB_TEX] =
{
  [0] = NULL,
  [1] = "pics/concrete_wall.png",
  [2] = "pics/bricks_orange.png",
  [3] = "pics/dirt.png",
  [4] = "pics/stones.png",
  [5] = "pics/grass.png",
  [FLOOR_TEX] = "pics/cobblestones.png",
  [CEILING_TEX] = "pics/wood.png"
};

/*
** Minimap icons, MINIMAP_ICON x MINIMAP_ICON, kept with their alpha channel.
*/
static const char *g_minimap_files[NB_MINIMAP_ICONS] =
{
  [MINIMAP_WALL] = "pics/minimap/wall.png",
  [MINIMAP_FLOOR] = "pics/minimap/floor.png",
  [MINIMAP_PLAYER] = "pics/minimap/party_marker.png",
  [MINIMAP_UNEXPLORED] = "pics/minimap/unexplored.png"
};

/*
** HUD button icons: pics/hud/<button><state>.png, one per ACT_* action and
** HUD_* state.
*/
static const char *g_hud_buttons[NB_ACTIONS] =
{
  [ACT_TURN_LEFT] = "turn_left",
  [ACT_FORWARD] = "move_forward",
  [ACT_TURN_RIGHT] = "turn_right",
  [ACT_STRAFE_LEFT] = "strafe_left",
  [ACT_BACK] = "move_back",
  [ACT_STRAFE_RIGHT] = "strafe_right"
};

static const char *g_hud_states[NB_HUD_STATES] =
{
  [HUD_NORMAL] = "",
  [HUD_HOVER] = "_hover",
  [HUD_PRESSED] = "_pressed",
  [HUD_DISABLED] = "_disabled"
};

/*
** Fills levels 1+ of a mip chain from level 0 by averaging 2x2 blocks.
** w and h are the level 0 dimensions in memory order (w is the contiguous one).
** Each channel sum of 4 pixels fits in 10 bits, so red and blue are summed
** together without overlapping.
*/
static void   build_mipmaps(Uint32 **mip, int w, int h)
{
  const Uint32 *src;
  Uint32      *dst;
  Uint32      p[4];
  Uint32      rb;
  Uint32      g;
  int         sw;

  for (int l = 1; l < MIP_LEVELS; l++)
  {
    src = mip[l - 1];
    dst = mip[l];
    sw = w >> (l - 1);
    for (int y = 0; y < (h >> l); y++)
      for (int x = 0; x < (w >> l); x++)
      {
        p[0] = src[(2 * y) * sw + 2 * x];
        p[1] = src[(2 * y) * sw + 2 * x + 1];
        p[2] = src[(2 * y + 1) * sw + 2 * x];
        p[3] = src[(2 * y + 1) * sw + 2 * x + 1];
        rb = (p[0] & 0xFF00FF) + (p[1] & 0xFF00FF) + (p[2] & 0xFF00FF)
          + (p[3] & 0xFF00FF) + 0x020002;
        g = (p[0] & 0x00FF00) + (p[1] & 0x00FF00) + (p[2] & 0x00FF00)
          + (p[3] & 0x00FF00) + 0x000200;
        dst[y * (w >> l) + x] = ((rb >> 2) & 0xFF00FF) | ((g >> 2) & 0x00FF00);
      }
  }
}

/*
** Allocates all mip levels of a texture in one block (mip[0] owns it).
*/
static int    alloc_mipmaps(Uint32 **mip)
{
  size_t      offsets[MIP_LEVELS + 1];

  offsets[0] = 0;
  for (int l = 0; l < MIP_LEVELS; l++)
    offsets[l + 1] = offsets[l] + (size_t)(TEX_W >> l) * (TEX_H >> l);
  mip[0] = SDL_malloc(offsets[MIP_LEVELS] * sizeof(Uint32));
  if (!mip[0])
    return (-1);
  for (int l = 1; l < MIP_LEVELS; l++)
    mip[l] = mip[0] + offsets[l];
  return (0);
}

/*
** Loads a PNG relative to base_path and converts it to format. Returns NULL
** after printing why if it cannot be loaded or is not w x h.
*/
static SDL_Surface *open_png(const char *base_path, const char *file,
                             SDL_PixelFormat format, int w, int h)
{
  char        *path;
  SDL_Surface *png;
  SDL_Surface *surface;

  if (SDL_asprintf(&path, "%s%s", base_path, file) < 0)
  {
    fprintf(stderr, "Cannot build the path of %s\n", file);
    return (NULL);
  }
  png = SDL_LoadPNG(path);
  if (!png)
  {
    fprintf(stderr, "Cannot load %s (%s)\n", path, SDL_GetError());
    SDL_free(path);
    return (NULL);
  }
  surface = SDL_ConvertSurface(png, format);
  SDL_DestroySurface(png);
  if (!surface)
    fprintf(stderr, "Cannot convert %s (%s)\n", path, SDL_GetError());
  else if (surface->w != w || surface->h != h)
  {
    fprintf(stderr, "%s must be %dx%d\n", path, w, h);
    SDL_DestroySurface(surface);
    surface = NULL;
  }
  SDL_free(path);
  return (surface);
}

/*
** Loads a PNG into a mip chain. Wall textures are stored transposed
** (column-major, pixel (x, y) at x * TEX_H + y) because they are drawn as
** vertical strips; floor and ceiling textures stay row-major.
*/
static int    load_texture(const char *base_path, const char *file,
                           bool transpose, Uint32 **mip)
{
  SDL_Surface *surface;
  const Uint32 *row;

  surface = open_png(base_path, file, PIXEL_FORMAT, TEX_W, TEX_H);
  if (!surface)
    return (-1);
  if (alloc_mipmaps(mip) != 0)
  {
    SDL_DestroySurface(surface);
    return (-1);
  }
  for (int y = 0; y < TEX_H; y++)
  {
    row = (const Uint32 *)((Uint8 *)surface->pixels + y * surface->pitch);
    for (int x = 0; x < TEX_W; x++)
      mip[0][transpose ? x * TEX_H + y : y * TEX_W + x] = row[x];
  }
  if (transpose)
    build_mipmaps(mip, TEX_H, TEX_W);
  else
    build_mipmaps(mip, TEX_W, TEX_H);
  SDL_DestroySurface(surface);
  return (0);
}

/*
** Directory of the executable, which the image paths are relative to.
*/
static const char *get_base_path(void)
{
  const char  *base_path;

  base_path = SDL_GetBasePath();
  return (base_path ? base_path : "");
}

static int    check_map(void)
{
  for (int x = 0; x < mapWidth; x++)
    for (int y = 0; y < mapHeight; y++)
      if (worldMap[x][y] < 0 || worldMap[x][y] > NB_WALL_TEX)
      {
        fprintf(stderr, "Map value %d at [%d][%d] has no texture\n",
                worldMap[x][y], x, y);
        return (-1);
      }
  return (0);
}

int           load_textures(t_sdl *sdl)
{
  const char  *base_path;

  if (check_map() != 0)
    return (-1);
  base_path = get_base_path();
  for (int i = 1; i < NB_TEX; i++)
  {
    if (!g_texture_files[i])
    {
      fprintf(stderr, "Texture %d has no file\n", i);
      return (-1);
    }
    if (load_texture(base_path, g_texture_files[i], i <= NB_WALL_TEX,
                     sdl->textures[i]) != 0)
      return (-1);
  }
  return (0);
}

/*
** Loads a size x size PNG as row-major ARGB8888 (alpha kept) into dst.
*/
static int    load_icon(const char *base_path, const char *file, int size,
                        Uint32 *dst)
{
  SDL_Surface *surface;
  const Uint32 *row;

  surface = open_png(base_path, file, SDL_PIXELFORMAT_ARGB8888, size, size);
  if (!surface)
    return (-1);
  for (int y = 0; y < size; y++)
  {
    row = (const Uint32 *)((Uint8 *)surface->pixels + y * surface->pitch);
    for (int x = 0; x < size; x++)
      dst[y * size + x] = row[x];
  }
  SDL_DestroySurface(surface);
  return (0);
}

/*
** Loads the minimap icons into sdl->minimap_icons and its frame, a
** MINIMAP_SIZE x MINIMAP_SIZE image, into sdl->minimap_frame.
*/
int           load_minimap_icons(t_sdl *sdl)
{
  const char  *base_path;

  base_path = get_base_path();
  for (int i = 0; i < NB_MINIMAP_ICONS; i++)
  {
    if (!g_minimap_files[i])
    {
      fprintf(stderr, "Minimap icon %d has no file\n", i);
      return (-1);
    }
    if (load_icon(base_path, g_minimap_files[i], MINIMAP_ICON,
                  sdl->minimap_icons[i]) != 0)
      return (-1);
  }
  sdl->minimap_frame = SDL_malloc((size_t)MINIMAP_SIZE * MINIMAP_SIZE
                                  * sizeof(Uint32));
  if (!sdl->minimap_frame)
  {
    fprintf(stderr, "Minimap frame allocation failed\n");
    return (-1);
  }
  return (load_icon(base_path, "pics/hud/automap_frame.png", MINIMAP_SIZE,
                    sdl->minimap_frame));
}

/*
** Loads every state of every HUD button, pics/hud/<button><state>.png, into
** one allocation: icon (button, state) starts at
** (button * NB_HUD_STATES + state) * HUD_ICON * HUD_ICON.
*/
int           load_hud_icons(t_sdl *sdl)
{
  const char  *base_path;
  char        *file;
  int         ret;
  size_t      index;

  base_path = get_base_path();
  sdl->hud_icons = SDL_malloc((size_t)NB_ACTIONS * NB_HUD_STATES
                              * HUD_ICON * HUD_ICON * sizeof(Uint32));
  if (!sdl->hud_icons)
  {
    fprintf(stderr, "HUD icons allocation failed\n");
    return (-1);
  }
  for (int b = 0; b < NB_ACTIONS; b++)
    for (int st = 0; st < NB_HUD_STATES; st++)
    {
      if (!g_hud_buttons[b] || !g_hud_states[st])
      {
        fprintf(stderr, "HUD icon %d/%d has no file\n", b, st);
        return (-1);
      }
      if (SDL_asprintf(&file, "pics/hud/%s%s.png", g_hud_buttons[b],
                       g_hud_states[st]) < 0)
      {
        fprintf(stderr, "HUD icon path allocation failed\n");
        return (-1);
      }
      index = (size_t)(b * NB_HUD_STATES + st) * HUD_ICON * HUD_ICON;
      ret = load_icon(base_path, file, HUD_ICON, sdl->hud_icons + index);
      SDL_free(file);
      if (ret != 0)
        return (-1);
    }
  return (0);
}

void          free_textures(t_sdl *sdl)
{
  SDL_free(sdl->minimap_frame);
  sdl->minimap_frame = NULL;
  SDL_free(sdl->hud_icons);
  sdl->hud_icons = NULL;
  for (int i = 0; i < NB_TEX; i++)
  {
    SDL_free(sdl->textures[i][0]);
    for (int l = 0; l < MIP_LEVELS; l++)
      sdl->textures[i][l] = NULL;
  }
}
