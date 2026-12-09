/*
** main.c
*/

#include "raycaster.h"

int           init(t_game *game)
{
  t_sdl       *sdl;

  SDL_zerop(game);
  sdl = &game->sdl;
  if (!SDL_Init(SDL_INIT_VIDEO))
  {
    fprintf(stderr,"SDL initialization failed (%s)\n",SDL_GetError());
    return (-1);
  }
  if (!SDL_CreateWindowAndRenderer("Raycaster", WIN_X, WIN_Y, 0, &sdl->window, &sdl->renderer))
  {
    fprintf(stderr,"Window creation failed (%s)\n",SDL_GetError());
    return (-1);
  }
  if (!SDL_SetRenderLogicalPresentation(sdl->renderer, WIN_X, WIN_Y, SDL_LOGICAL_PRESENTATION_LETTERBOX))
    fprintf(stderr,"Letterboxing unavailable (%s)\n",SDL_GetError());
  if (!SDL_SetRenderVSync(sdl->renderer, 1))
    fprintf(stderr,"VSync unavailable (%s)\n",SDL_GetError());
  sdl->screen = SDL_CreateTexture(sdl->renderer, PIXEL_FORMAT, SDL_TEXTUREACCESS_STREAMING, WIN_X, WIN_Y);
  if (!sdl->screen)
  {
    fprintf(stderr,"Screen texture creation failed (%s)\n",SDL_GetError());
    return (-1);
  }
  // Crisp pixels when the window is scaled (full screen), without the uneven
  // widths of plain nearest sampling at non integer scales
  if (!SDL_SetTextureScaleMode(sdl->screen, SDL_SCALEMODE_PIXELART))
    fprintf(stderr,"Pixel art scaling unavailable (%s)\n",SDL_GetError());
  sdl->buffer = SDL_calloc(WIN_X * WIN_Y, sizeof(Uint32));
  if (!sdl->buffer)
  {
    fprintf(stderr,"Screen buffer allocation failed\n");
    return (-1);
  }
  if (init_crt(sdl) != 0)
    return (-1);
  sdl->crt_on = true;
  if (load_level(&game->level, LEVEL_FILE) != 0)
    return (-1);
  init_player(&game->player, &game->level);
  if (load_textures(sdl, &game->level) != 0 || load_sprite_textures(sdl, &game->level) != 0 || load_minimap_icons(sdl) != 0 || load_hud_images(sdl) != 0)
    return (-1);
  if (!SDL_SetWindowRelativeMouseMode(sdl->window, true))
    fprintf(stderr,"Mouse capture unavailable (%s)\n",SDL_GetError());
  return (0);
}

void          cleanup(t_game *game)
{
  t_sdl       *sdl;

  sdl = &game->sdl;
  free_level(&game->level);
  free_taken(game);
  free_textures(sdl);
  SDL_free(sdl->buffer);
  free_crt(sdl);
  if (sdl->screen)
    SDL_DestroyTexture(sdl->screen);
  if (sdl->renderer)
    SDL_DestroyRenderer(sdl->renderer);
  if (sdl->window)
    SDL_DestroyWindow(sdl->window);
  SDL_Quit();
}

/*
** Shows the buffer, through the CRT effect (see crt.c) while it is on,
** with its scanlines, then the FPS counter over it.
*/
void          render_frame(t_sdl *sdl)
{
  if (sdl->crt_on)
    apply_crt(sdl);
  SDL_UpdateTexture(sdl->screen, NULL, sdl->crt_on ? sdl->crt_buffer : sdl->buffer, WIN_X * sizeof(Uint32));
  SDL_RenderTexture(sdl->renderer, sdl->screen, NULL, NULL);
  if (sdl->crt_on)
    draw_scanlines(sdl->renderer);
  update_fps(sdl);
  draw_fps(sdl);
  SDL_RenderPresent(sdl->renderer);
}

/*
** The movement asked by the keys held: W / S walk forward and back, A / D
** strafe, either Shift sprints. The letters are read by position, so on
** AZERTY they are Z / S and Q / D. Turning is left to the mouse.
*/
static void   read_move(t_move *move)
{
  const bool  *keys;

  keys = SDL_GetKeyboardState(NULL);
  move->forward = keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
  move->strafe = keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
  move->sprint = keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT];
}

/*
** Opens or closes the full screen map. The mouse is captured (relative
** mode, the cursor hidden) to turn the view, and released while the map is
** open.
*/
static void   set_map_open(t_sdl *sdl, bool open)
{
  sdl->map_open = open;
  SDL_SetWindowRelativeMouseMode(sdl->window, !open);
}

/*
** Keys and mouse. Moving is read from the keys held each frame (see
** read_move); here, the mouse turns the view, Space or E uses what the
** player looks at, M or Tab opens and closes the full screen map, Escape
** closes it, or quits when it is closed, F toggles the full screen (the
** image keeps its aspect ratio, with black bars), C (by position, without Ctrl, Alt or the logo key) the CRT effect. The left click fires (and holding
** it keeps firing, see raycaster).
*/
int           handle_events(t_game *game)
{
  SDL_Event   event;

  while (SDL_PollEvent(&event))
  {
    if (event.type == SDL_EVENT_QUIT)
      return (-1);
    if (event.type == SDL_EVENT_MOUSE_MOTION && !game->sdl.map_open)
      turn_player(&game->player, -event.motion.xrel * MOUSE_SENS);
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT && !game->sdl.map_open)
      fire_weapon(&game->player, SDL_GetTicksNS());
    if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat)
      continue;
    if (event.key.key == SDLK_F)
    {
      SDL_SetWindowFullscreen(game->sdl.window, !(SDL_GetWindowFlags(game->sdl.window) & SDL_WINDOW_FULLSCREEN));
      continue;
    }
    if (event.key.scancode == SDL_SCANCODE_C && !(event.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)))
    {
      game->sdl.crt_on = !game->sdl.crt_on;
      continue;
    }
    if (event.key.key == SDLK_ESCAPE && !game->sdl.map_open)
      return (-1);
    if (event.key.key == SDLK_ESCAPE || event.key.key == SDLK_M || event.key.key == SDLK_TAB)
      set_map_open(&game->sdl, !game->sdl.map_open && event.key.key != SDLK_ESCAPE);
    else if ((event.key.key == SDLK_SPACE || event.key.scancode == SDL_SCANCODE_E) && !game->sdl.map_open)
      player_use(&game->player, &game->level, SDL_GetTicksNS());
  }
  return (0);
}

void          raycaster(t_game *game)
{
  t_move      move;
  Uint64      last;
  Uint64      now;

  last = SDL_GetTicksNS();
  // The events first in each frame, so it shows what they did
  while (handle_events(game) == 0)
  {
    now = SDL_GetTicksNS();
    SDL_zero(move);
    if (!game->sdl.map_open)
      read_move(&move);
    update_player(&game->player, &game->level, &move, now - last, now);
    if (!game->sdl.map_open && (SDL_GetMouseState(NULL, NULL) & SDL_BUTTON_LMASK))
      fire_weapon(&game->player, now);
    last = now;
    if (game->level.exit >= 0)
      take_stairs(game);
    update_doors(&game->level, now);
    render_scene(game);
    if (game->sdl.map_open)
      draw_full_map(game);
    else
    {
      draw_minimap(game);
      draw_border(&game->sdl);
      draw_weapon(game, now);
      draw_hud(game, now);
    }
    render_frame(&game->sdl);
  }
}

int           main(void)
{
  t_game      game;

  if (init(&game) != 0)
  {
    cleanup(&game);
    return (1);
  }
  raycaster(&game);
  cleanup(&game);
  return (0);
}
