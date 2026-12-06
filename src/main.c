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
  if (load_textures(sdl, &game->level) != 0
      || load_sprite_textures(sdl, &game->level) != 0
      || load_minimap_icons(sdl) != 0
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
** Keys for the player actions, the usual dungeon crawler layout: W / S
** step forward and back, A / D strafe, Q / E turn. They are read by
** position, so on AZERTY they are Z / S, Q / D and A / E. The arrows also
** step forward and back and turn. Space uses what is in front. -1 for
** other keys.
*/
static int    key_action(SDL_KeyboardEvent *key)
{
  if (key->scancode == SDL_SCANCODE_W || key->key == SDLK_UP)
    return (ACT_FORWARD);
  if (key->scancode == SDL_SCANCODE_S || key->key == SDLK_DOWN)
    return (ACT_BACK);
  if (key->scancode == SDL_SCANCODE_Q || key->key == SDLK_LEFT)
    return (ACT_TURN_LEFT);
  if (key->scancode == SDL_SCANCODE_E || key->key == SDLK_RIGHT)
    return (ACT_TURN_RIGHT);
  if (key->scancode == SDL_SCANCODE_A)
    return (ACT_STRAFE_LEFT);
  if (key->scancode == SDL_SCANCODE_D)
    return (ACT_STRAFE_RIGHT);
  if (key->key == SDLK_SPACE)
    return (ACT_USE);
  return (-1);
}

/*
** Scales the mouse position (x, y), in window coordinates, to buffer
** pixels: the buffer is stretched over the whole window, which may not be
** WIN_X x WIN_Y (a window manager may resize it).
*/
static void   mouse_to_buffer(t_sdl *sdl, float *x, float *y)
{
  int         w;
  int         h;

  if (SDL_GetWindowSize(sdl->window, &w, &h) && w > 0 && h > 0)
  {
    *x = *x * WIN_X / w;
    *y = *y * WIN_Y / h;
  }
}

static int    mouse_button_at(t_sdl *sdl, float x, float y)
{
  mouse_to_buffer(sdl, &x, &y);
  return (hud_button_at(x, y));
}

/*
** Whether the buffer point (x, y) is on the minimap, which covers the 3D
** view under it (the full screen map covers it all).
*/
static bool   on_minimap(t_sdl *sdl, float x, float y)
{
  if (sdl->map_open)
    return (true);
  return (x >= WIN_X - MINIMAP_MARGIN - MINIMAP_SIZE && x < WIN_X - MINIMAP_MARGIN
          && y >= MINIMAP_MARGIN && y < MINIMAP_MARGIN + MINIMAP_SIZE);
}

/*
** Whether the window point (x, y) is in the 3D view: not on the HUD
** buttons nor on the maps.
*/
static bool   in_view(t_sdl *sdl, float x, float y)
{
  mouse_to_buffer(sdl, &x, &y);
  return (hud_button_at(x, y) < 0 && !on_minimap(sdl, x, y));
}

/*
** A click in the 3D view, at the window point (x, y), on what is in front
** of the player (a door, a lever) uses it. Clicks on the HUD and the maps are not
** in the view.
*/
static void   click_view(t_game *game, float x, float y)
{
  if (!in_view(&game->sdl, x, y))
    return;
  mouse_to_buffer(&game->sdl, &x, &y);
  if (view_use_at(&game->level, &game->player, x, y))
    player_action(&game->player, &game->level, ACT_USE);
}

/*
** HUD buttons act like usual buttons: the action runs when the left mouse
** button is released over the button it was pressed on, unless the button
** is disabled (no bump against a wall from a click). A click released
** where it was pressed outside the buttons is a click in the 3D view.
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
    sdl->view_pressed = in_view(sdl, event->button.x, event->button.y);
  }
  else if (event->type == SDL_EVENT_MOUSE_BUTTON_UP)
  {
    button = mouse_button_at(sdl, event->button.x, event->button.y);
    sdl->hud_hover = button;
    if (button >= 0 && button == sdl->hud_pressed
        && player_can(&game->player, &game->level, button))
      player_action(&game->player, &game->level, button);
    else if (button < 0 && sdl->hud_pressed < 0 && sdl->view_pressed)
      click_view(game, event->button.x, event->button.y);
    sdl->hud_pressed = -1;
    sdl->view_pressed = false;
  }
}

/*
** Keys and mouse. During an animation, actions are queued (see player.c),
** so a held key keeps walking through its repeats. M or Tab opens and
** closes the full screen map; Escape closes it, or quits when it is closed.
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
      if (event.key.key == SDLK_ESCAPE && !event.key.repeat
          && !game->sdl.map_open)
        return (-1);
      if (event.key.key == SDLK_ESCAPE
          || event.key.key == SDLK_M || event.key.key == SDLK_TAB)
      {
        if (!event.key.repeat)
          game->sdl.map_open = !game->sdl.map_open && event.key.key != SDLK_ESCAPE;
        continue;
      }
      action = key_action(&event.key);
      if (action >= 0 && !(action == ACT_USE && event.key.repeat))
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
    update_player(&game->player, &game->level);
    if (game->level.exit >= 0)
      take_stairs(game);
    update_doors(&game->level, SDL_GetTicksNS());
    render_scene(game);
    if (game->sdl.map_open)
      draw_full_map(game);
    else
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
