/*
** fps.c
*/

#include "raycaster.h"

/*
** Counts frames and recomputes the average FPS every FPS_REFRESH_NS, so the
** number stays readable. With VSync on, it is capped at the refresh rate.
*/
void          update_fps(t_sdl *sdl)
{
  Uint64      now;

  now = SDL_GetTicksNS();
  if (sdl->fps_time == 0)
  {
    sdl->fps_time = now;
    return;
  }
  sdl->fps_frames++;
  if (now - sdl->fps_time >= FPS_REFRESH_NS)
  {
    sdl->fps = sdl->fps_frames * 1e9 / (now - sdl->fps_time);
    sdl->fps_frames = 0;
    sdl->fps_time = now;
  }
}

/*
** Draws the FPS in the top left corner with SDL's built-in debug font,
** scaled up and with a dark shadow so it stays readable on any texture.
*/
void          draw_fps(t_sdl *sdl)
{
  char        text[32];
  float       x;
  float       y;

  if (sdl->fps > 0)
    SDL_snprintf(text, sizeof(text), "FPS: %.0f", sdl->fps);
  else
    SDL_strlcpy(text, "FPS: --", sizeof(text));
  x = (float)FPS_MARGIN / FPS_SCALE;
  y = (float)FPS_MARGIN / FPS_SCALE;
  SDL_SetRenderScale(sdl->renderer, FPS_SCALE, FPS_SCALE);
  SDL_SetRenderDrawColor(sdl->renderer, 0, 0, 0, 255);
  SDL_RenderDebugText(sdl->renderer, x + 1, y + 1, text);
  SDL_SetRenderDrawColor(sdl->renderer, 255, 255, 255, 255);
  SDL_RenderDebugText(sdl->renderer, x, y, text);
  SDL_SetRenderScale(sdl->renderer, 1, 1);
}
