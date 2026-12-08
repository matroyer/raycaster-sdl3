/*
** hud.c
*/

#include "raycaster.h"

/*
** The status bar, under the 3D view: pics/hud/status_bar.png, with the
** player's score, lives, health, ammunition and keys drawn over its boxes
** (see the HUD_* defines). Numbers use the digits of pics/hud/digits.png.
*/

/*
** Blends the w x h ARGB image src, whose rows are src_pitch pixels apart,
** into the buffer at (x0, y0).
*/
static void   blit(t_sdl *sdl, const Uint32 *src, int src_pitch, int w, int h,
                   int x0, int y0)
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
  blit(&game->sdl, game->sdl.weapon_img
       + weapon_frame(&game->player, now) * WEAPON_W,
       WEAPON_FRAMES * WEAPON_W, WEAPON_W, WEAPON_H,
       (WIN_X - WEAPON_W) / 2, VIEW_H - WEAPON_H);
}

/*
** Draws value (at least 0) in decimal, centered on the column cx, its
** digits starting at the row y.
*/
static void   draw_number(t_sdl *sdl, int value, int cx, int y)
{
  int         digits[16];
  int         n;

  n = 0;
  value = SDL_max(0, value);
  do
  {
    digits[n++] = value % 10;
    value /= 10;
  } while (value > 0 && n < (int)SDL_arraysize(digits));
  for (int i = 0; i < n; i++)
    blit(sdl, sdl->hud_digits + digits[n - 1 - i] * HUD_DIGIT_W,
         10 * HUD_DIGIT_W, HUD_DIGIT_W, HUD_DIGIT_H,
         cx - n * HUD_DIGIT_W / 2 + i * HUD_DIGIT_W, y);
}

/*
** Draws the status bar over the bottom of the buffer, which the 3D view
** does not touch.
*/
void          draw_hud(t_game *game)
{
  t_sdl       *sdl;
  const t_stats *stats;
  int         top;

  sdl = &game->sdl;
  stats = &game->player.stats;
  top = VIEW_H;
  SDL_memcpy(sdl->buffer + top * WIN_X, sdl->hud_bar,
             (size_t)HUD_H * WIN_X * sizeof(Uint32));
  top += HUD_NUM_Y;
  draw_number(sdl, stats->score, HUD_SCORE_X, top);
  draw_number(sdl, stats->lives, HUD_LIVES_X, top);
  draw_number(sdl, stats->health, HUD_HEALTH_X, top);
  draw_number(sdl, stats->ammo, HUD_AMMO_X, top);
  for (int k = 0; k < NB_KEYS; k++)
    if (stats->keys & (1 << k))
      blit(sdl, sdl->hud_keys + k * HUD_KEY_SIZE, NB_KEYS * HUD_KEY_SIZE,
           HUD_KEY_SIZE, HUD_KEY_SIZE,
           HUD_KEYS_X + k * HUD_KEY_STEP - HUD_KEY_SIZE / 2, top);
}
