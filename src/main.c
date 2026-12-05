/*
** main.c
*/

#include "raycaster.h"

int           init(t_game *game)
{
  t_sdl       *sdl;

  SDL_zerop(game);
  sdl = &game->sdl;
  sdl->hud_hover = -1;
  sdl->hud_pressed = -1;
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
  if (!SDL_SetRenderVSync(sdl->renderer, 1))
    fprintf(stderr,"VSync unavailable (%s)\n",SDL_GetError());
  sdl->screen = SDL_CreateTexture(sdl->renderer, PIXEL_FORMAT, SDL_TEXTUREACCESS_STREAMING, WIN_X, WIN_Y);
  if (!sdl->screen)
  {
    fprintf(stderr,"Screen texture creation failed (%s)\n",SDL_GetError());
    return (-1);
  }
  sdl->buffer = SDL_calloc(WIN_X * WIN_Y, sizeof(Uint32));
  if (!sdl->buffer)
  {
    fprintf(stderr,"Screen buffer allocation failed\n");
    return (-1);
  }
  if (load_level(&game->level, LEVEL_FILE) != 0)
    return (-1);
  init_player(&game->player, &game->level);
  if (load_textures(sdl, &game->level) != 0 || load_minimap_icons(sdl) != 0
      || load_hud_icons(sdl) != 0)
    return (-1);
  return (0);
}

void          cleanup(t_game *game)
{
  t_sdl       *sdl;

  sdl = &game->sdl;
  free_level(&game->level);
  free_textures(sdl);
  SDL_free(sdl->buffer);
  if (sdl->screen)
    SDL_DestroyTexture(sdl->screen);
  if (sdl->renderer)
    SDL_DestroyRenderer(sdl->renderer);
  if (sdl->window)
    SDL_DestroyWindow(sdl->window);
  SDL_Quit();
}

void          render_frame(t_sdl *sdl)
{
  SDL_UpdateTexture(sdl->screen, NULL, sdl->buffer, WIN_X * sizeof(Uint32));
  SDL_RenderTexture(sdl->renderer, sdl->screen, NULL, NULL);
  update_fps(sdl);
  draw_fps(sdl);
  SDL_RenderPresent(sdl->renderer);
}

/*
** Keys for the player actions: the arrows move forward and back and turn,
** and the keys on each side of the W position strafe (Q and E on QWERTY,
** A and E on AZERTY: they are read by position). -1 for other keys.
*/
static int    key_action(SDL_KeyboardEvent *key)
{
  if (key->key == SDLK_UP)
    return (ACT_FORWARD);
  if (key->key == SDLK_DOWN)
    return (ACT_BACK);
  if (key->key == SDLK_LEFT)
    return (ACT_TURN_LEFT);
  if (key->key == SDLK_RIGHT)
    return (ACT_TURN_RIGHT);
  if (key->scancode == SDL_SCANCODE_Q)
    return (ACT_STRAFE_LEFT);
  if (key->scancode == SDL_SCANCODE_E)
    return (ACT_STRAFE_RIGHT);
  return (-1);
}

/*
** HUD button under the mouse position (x, y), in window coordinates. The
** buffer is stretched over the whole window, so the position is scaled to
** buffer pixels in case the window is not WIN_X x WIN_Y (a window manager
** may resize it).
*/
static int    mouse_button_at(t_sdl *sdl, float x, float y)
{
  int         w;
  int         h;

  if (SDL_GetWindowSize(sdl->window, &w, &h) && w > 0 && h > 0)
  {
    x = x * WIN_X / w;
    y = y * WIN_Y / h;
  }
  return (hud_button_at(x, y));
}

/*
** HUD buttons act like usual buttons: the action runs when the left mouse
** button is released over the button it was pressed on.
*/
static void   handle_mouse(t_game *game, SDL_Event *event)
{
  t_sdl       *sdl;
  int         button;

  sdl = &game->sdl;
  if (event->type == SDL_EVENT_MOUSE_MOTION)
    sdl->hud_hover = mouse_button_at(sdl, event->motion.x, event->motion.y);
  else if (event->type == SDL_EVENT_WINDOW_MOUSE_LEAVE)
    sdl->hud_hover = -1;
  else if (event->button.button != SDL_BUTTON_LEFT)
    return;
  else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN)
  {
    sdl->hud_pressed = mouse_button_at(sdl, event->button.x, event->button.y);
    sdl->hud_hover = sdl->hud_pressed;
  }
  else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP)
  {
    button = mouse_button_at(sdl, event->button.x, event->button.y);
    sdl->hud_hover = button;
    if (button >= 0 && button == sdl->hud_pressed)
      player_action(&game->player, &game->level, button);
    sdl->hud_pressed = -1;
  }
}

/*
** Actions are ignored while the player is moving, so holding a key moves
** again each time the animation is over and the key repeats.
*/
int           handle_events(t_game *game)
{
  SDL_Event   event;
  int         action;

  while (SDL_PollEvent(&event))
  {
    if (event.type == SDL_EVENT_QUIT)
      return (-1);
    if (event.type == SDL_EVENT_KEY_DOWN)
    {
      if (event.key.key == SDLK_ESCAPE)
        return (-1);
      action = key_action(&event.key);
      if (action >= 0)
        player_action(&game->player, &game->level, action);
    }
    else if (event.type == SDL_EVENT_MOUSE_MOTION
             || event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE
             || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
             || event.type == SDL_EVENT_MOUSE_BUTTON_UP)
      handle_mouse(game, &event);
  }
  return (0);
}

void          raycaster(t_game *game)
{
  bool        done;

  done = false;
  while (!done)
  {
    update_player(&game->player);
    render_scene(game);
    draw_minimap(game);
    draw_hud(game);
    render_frame(&game->sdl);
    if (handle_events(game) != 0)
      done = true;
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
