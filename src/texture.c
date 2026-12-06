/*
** texture.c
*/

#include "raycaster.h"

/*
** Minimap icons, MINIMAP_ICON x MINIMAP_ICON, kept with their alpha channel.
*/
static const char *g_minimap_files[NB_MINIMAP_ICONS] =
{
  [MINIMAP_WALL] = "pics/minimap/wall.png",
  [MINIMAP_FLOOR] = "pics/minimap/floor.png",
  [MINIMAP_PLAYER] = "pics/minimap/party_marker.png",
  [MINIMAP_UNEXPLORED] = "pics/minimap/unexplored.png",
  [MINIMAP_DOOR] = "pics/minimap/door.png",
  [MINIMAP_DOOR_LOCKED] = "pics/minimap/door_locked.png",
  [MINIMAP_DOOR_SECRET] = "pics/minimap/door_secret.png",
  [MINIMAP_LEVER] = "pics/minimap/lever.png",
  [MINIMAP_PLATE] = "pics/minimap/pressure_plate.png"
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
** Loads a PNG into both layouts of a texture: tex->wall transposed
** (column-major, pixel (x, y) at x * TEX_H + y) for walls, drawn as vertical
** strips, and tex->flat row-major for floors and ceilings, each with its mip
** chain.
*/
static int    load_texture(const char *base_path, const char *file,
                           t_texture *tex)
{
  SDL_Surface *surface;
  const Uint32 *row;

  surface = open_png(base_path, file, PIXEL_FORMAT, TEX_W, TEX_H);
  if (!surface)
    return (-1);
  if (alloc_mipmaps(tex->wall) != 0 || alloc_mipmaps(tex->flat) != 0)
  {
    fprintf(stderr, "Texture allocation failed for %s\n", file);
    SDL_DestroySurface(surface);
    return (-1);
  }
  for (int y = 0; y < TEX_H; y++)
  {
    row = (const Uint32 *)((Uint8 *)surface->pixels + y * surface->pitch);
    for (int x = 0; x < TEX_W; x++)
    {
      tex->wall[0][x * TEX_H + y] = row[x];
      tex->flat[0][y * TEX_W + x] = row[x];
    }
  }
  build_mipmaps(tex->wall, TEX_H, TEX_W);
  build_mipmaps(tex->flat, TEX_W, TEX_H);
  SDL_DestroySurface(surface);
  return (0);
}

/*
** Fills levels 1+ of a sprite's mip chain, like build_mipmaps but keeping
** the alpha: it is the average of the 2x2 block, and the color is averaged
** weighted by alpha, so transparent texels (whatever their color) do not
** bleed a dark fringe around the silhouette in the small levels.
*/
static void   build_sprite_mipmaps(Uint32 **mip, int w, int h)
{
  const Uint32 *src;
  Uint32      p;
  Uint32      a;
  Uint32      sum[4];
  int         sw;

  for (int l = 1; l < MIP_LEVELS; l++)
  {
    src = mip[l - 1];
    sw = w >> (l - 1);
    for (int y = 0; y < (h >> l); y++)
      for (int x = 0; x < (w >> l); x++)
      {
        sum[0] = 0;
        sum[1] = 0;
        sum[2] = 0;
        sum[3] = 0;
        for (int i = 0; i < 4; i++)
        {
          p = src[(2 * y + i / 2) * sw + 2 * x + i % 2];
          a = p >> 24;
          sum[0] += a;
          sum[1] += ((p >> 16) & 0xFF) * a;
          sum[2] += ((p >> 8) & 0xFF) * a;
          sum[3] += (p & 0xFF) * a;
        }
        p = (sum[0] + 2) / 4 << 24;
        if (sum[0] > 0)
          p |= (sum[1] + sum[0] / 2) / sum[0] << 16
            | (sum[2] + sum[0] / 2) / sum[0] << 8
            | (sum[3] + sum[0] / 2) / sum[0];
        mip[l][y * (w >> l) + x] = p;
      }
  }
}

/*
** Loads a sprite PNG, with its alpha, transposed to column-major (pixel
** (x, y) at x * TEX_H + y) as sprites are drawn as vertical strips, with
** its mip chain.
*/
static int    load_sprite(const char *base_path, const char *file,
                          t_sprite_tex *tex)
{
  SDL_Surface *surface;
  const Uint32 *row;

  surface = open_png(base_path, file, SDL_PIXELFORMAT_ARGB8888, TEX_W, TEX_H);
  if (!surface)
    return (-1);
  if (alloc_mipmaps(tex->mip) != 0)
  {
    fprintf(stderr, "Sprite allocation failed for %s\n", file);
    SDL_DestroySurface(surface);
    return (-1);
  }
  for (int y = 0; y < TEX_H; y++)
  {
    row = (const Uint32 *)((Uint8 *)surface->pixels + y * surface->pitch);
    for (int x = 0; x < TEX_W; x++)
      tex->mip[0][x * TEX_H + y] = row[x];
  }
  build_sprite_mipmaps(tex->mip, TEX_H, TEX_W);
  SDL_DestroySurface(surface);
  return (0);
}

/*
** Directory of the executable, which the level and image paths are
** relative to.
*/
const char    *get_base_path(void)
{
  const char  *base_path;

  base_path = SDL_GetBasePath();
  return (base_path ? base_path : "");
}

/*
** Loads every texture the level declares into sdl->textures, in the same
** order, so the cells' texture indices point into it.
*/
int           load_textures(t_sdl *sdl, const t_level *level)
{
  const char  *base_path;

  base_path = get_base_path();
  sdl->textures = SDL_calloc(level->nb_textures, sizeof(t_texture));
  if (!sdl->textures)
  {
    fprintf(stderr, "Texture allocation failed\n");
    return (-1);
  }
  sdl->nb_textures = level->nb_textures;
  for (int i = 0; i < level->nb_textures; i++)
    if (load_texture(base_path, level->texture_files[i], &sdl->textures[i]) != 0)
      return (-1);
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
** Loads every sprite image the level declares into sdl->sprite_tex, in the
** same order, so the cells' sprite indices point into it, with its minimap
** icon if it has one.
*/
int           load_sprite_textures(t_sdl *sdl, const t_level *level)
{
  const char  *base_path;
  t_sprite_tex *tex;

  if (level->nb_sprites == 0)
    return (0);
  base_path = get_base_path();
  sdl->sprite_tex = SDL_calloc(level->nb_sprites, sizeof(t_sprite_tex));
  if (!sdl->sprite_tex)
  {
    fprintf(stderr, "Sprite allocation failed\n");
    return (-1);
  }
  sdl->nb_sprite_tex = level->nb_sprites;
  for (int i = 0; i < level->nb_sprites; i++)
  {
    tex = &sdl->sprite_tex[i];
    if (load_sprite(base_path, level->sprite_files[i], tex) != 0)
      return (-1);
    if (!level->sprite_icons[i])
      continue;
    tex->icon = SDL_malloc((size_t)MINIMAP_ICON * MINIMAP_ICON * sizeof(Uint32));
    if (!tex->icon)
    {
      fprintf(stderr, "Sprite icon allocation failed\n");
      return (-1);
    }
    if (load_icon(base_path, level->sprite_icons[i], MINIMAP_ICON, tex->icon) != 0)
      return (-1);
  }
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

/*
** Frees the images of the level (textures and sprites), which change with
** it.
*/
void          free_level_textures(t_sdl *sdl)
{
  for (int i = 0; i < sdl->nb_textures; i++)
  {
    SDL_free(sdl->textures[i].wall[0]);
    SDL_free(sdl->textures[i].flat[0]);
  }
  SDL_free(sdl->textures);
  sdl->textures = NULL;
  sdl->nb_textures = 0;
  for (int i = 0; i < sdl->nb_sprite_tex; i++)
  {
    SDL_free(sdl->sprite_tex[i].mip[0]);
    SDL_free(sdl->sprite_tex[i].icon);
  }
  SDL_free(sdl->sprite_tex);
  sdl->sprite_tex = NULL;
  sdl->nb_sprite_tex = 0;
}

/*
** Frees every image: the level's and the icons of the maps and the HUD.
*/
void          free_textures(t_sdl *sdl)
{
  SDL_free(sdl->minimap_frame);
  sdl->minimap_frame = NULL;
  SDL_free(sdl->hud_icons);
  sdl->hud_icons = NULL;
  free_level_textures(sdl);
}
