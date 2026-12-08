/*
** hud.c
*/

#include "raycaster.h"

/*
** The status bar, under the 3D view: assets/hud/status_bar.png, with the
** player's score, lives, health, ammunition, keys, face and weapon drawn over
** its boxes (see the HUD_* defines). Numbers use the digits of
** assets/hud/digits.png.
*/

/*
** Blends the w x h ARGB image src, whose rows are src_pitch pixels apart,
** into the buffer at (x0, y0).
*/
static void   blit(t_sdl *sdl, const Uint32 *src, int src_pitch, int w, int h, int x0, int y0)
{
  Uint32      *dst;

  for (int y = 0; y < h; y++)
  {
    dst = sdl->buffer + (y0 + y) * WIN_X + x0;
    for (int x = 0; x < w; x++)
      dst[x] = blend_pixel(dst[x], src[y * src_pitch + x]);
  }
}

/*
** Draws the weapon in hand at the time now, at the bottom center of the 3D
** view, over everything else in it.
*/
void          draw_weapon(t_game *game, Uint64 now)
{
  blit(&game->sdl, game->sdl.weapon_img + weapon_frame(&game->player, now) * WEAPON_W, WEAPON_FRAMES * WEAPON_W, WEAPON_W, WEAPON_H, (WIN_X - WEAPON_W) / 2, VIEW_H - WEAPON_H);
}

/*
** Draws value (at least 0, shown as the largest number that fits when it has
** more than width digits) in decimal, right aligned on the column right, its
** digits starting at the row y.
*/
static void   draw_number(t_sdl *sdl, int value, int width, int right, int y)
{
  int         limit;
  int         x;

  limit = 1;
  for (int i = 0; i < width; i++)
    limit *= 10;
  value = SDL_clamp(value, 0, limit - 1);
  x = right;
  do
  {
    x -= HUD_DIGIT_W;
    blit(sdl, sdl->hud_digits + value % 10 * HUD_DIGIT_W, 10 * HUD_DIGIT_W, HUD_DIGIT_W, HUD_DIGIT_H, x, y);
    value /= 10;
  } while (value > 0);
}

/*
** The face of faces.png at the time now for a player with this health: the
** dead face with none left, else the level of injury (one more every
** FACE_HEALTH_STEP points lost) and the way it looks, which changes every
** FACE_NS in a fixed pseudo random order, half of the time to the front.
*/
int           face_image(int health, Uint64 now)
{
  Uint32      hash;
  int         look;
  int         level;

  if (health <= 0)
    return (FACE_DEAD);
  hash = (Uint32)(now / FACE_NS) * 2654435761u;
  look = (hash >> 20) & 3;
  if (look == FACE_LOOKS)
    look = 1;
  level = SDL_clamp((MAX_HEALTH - health) / FACE_HEALTH_STEP, 0, FACE_LEVELS - 1);
  return (level * FACE_LOOKS + look);
}

/*
** Draws the border around the 3D view, in the color of the bar's background,
** and the line along the inside of it: dark on the top and the left, light
** on the bottom and the right. Drawn before the weapon, which comes out over
** the bottom of it.
*/
void          draw_border(t_sdl *sdl)
{
  Uint32      color;
  Uint32      *pixel;
  int         in;

  color = sdl->hud_bar[0];
  in = HUD_BORDER + HUD_EDGE;
  for (int y = 0; y < VIEW_H; y++)
    for (int x = 0; x < WIN_X; x++)
    {
      if (y >= in && y < VIEW_H - HUD_EDGE && x == in)
        x = WIN_X - in;
      pixel = sdl->buffer + y * WIN_X + x;
      if (x < HUD_BORDER || x >= WIN_X - HUD_BORDER || y < HUD_BORDER)
        *pixel = color;
      else if (y < in || x < in)
        *pixel = HUD_EDGE_DARK;
      else if (y >= VIEW_H - HUD_EDGE || x >= WIN_X - in)
        *pixel = HUD_EDGE_LIGHT;
    }
}

/*
** Draws the status bar over the bottom of the buffer, which the 3D view
** does not touch, then the stats over its boxes at the time now.
*/
void          draw_hud(t_game *game, Uint64 now)
{
  t_sdl       *sdl;
  const t_stats *stats;
  int         top;

  sdl = &game->sdl;
  stats = &game->player.stats;
  top = VIEW_H;
  SDL_memcpy(sdl->buffer + top * WIN_X, sdl->hud_bar, (size_t)HUD_H * WIN_X * sizeof(Uint32));
  draw_number(sdl, stats->score, HUD_SCORE_DIGITS, HUD_SCORE_X, top + HUD_NUM_Y);
  draw_number(sdl, stats->lives, HUD_LIVES_DIGITS, HUD_LIVES_X, top + HUD_NUM_Y);
  draw_number(sdl, stats->health, HUD_HEALTH_DIGITS, HUD_HEALTH_X, top + HUD_NUM_Y);
  draw_number(sdl, stats->ammo, HUD_AMMO_DIGITS, HUD_AMMO_X, top + HUD_NUM_Y);
  blit(sdl, sdl->hud_faces + face_image(stats->health, now) * HUD_FACE_W, HUD_FACES * HUD_FACE_W, HUD_FACE_W, HUD_FACE_H, HUD_FACE_X, top + HUD_FACE_Y);
  blit(sdl, sdl->hud_weapon, HUD_WEAPON_W, HUD_WEAPON_W, HUD_WEAPON_H, HUD_WEAPON_X, top + HUD_WEAPON_Y);
  for (int k = 0; k < NB_KEYS; k++)
    if (stats->keys & (1 << k))
      blit(sdl, sdl->hud_keys + k * HUD_DIGIT_W, NB_KEYS * HUD_DIGIT_W, HUD_DIGIT_W, HUD_DIGIT_H, HUD_KEYS_X, top + HUD_KEYS_Y + k * HUD_KEYS_STEP);
}
