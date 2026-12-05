/*
** main.c
*/

#include "raycaster.h"

int           init(t_sdl *sdl, t_raycaster *rc)
{
  sdl->window = NULL;
  sdl->renderer = NULL;
  sdl->screen = NULL;
  sdl->buffer = NULL;
  sdl->fps_time = 0;
  sdl->fps_frames = 0;
  sdl->fps = 0;
  sdl->minimap_frame = NULL;
  sdl->hud_icons = NULL;
  sdl->hud_hover = -1;
  sdl->hud_pressed = -1;
  for (int i = 0; i < NB_TEX; i++)
    for (int l = 0; l < MIP_LEVELS; l++)
      sdl->textures[i][l] = NULL;
  init_player(rc);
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
  if (load_textures(sdl) != 0 || load_minimap_icons(sdl) != 0
      || load_hud_icons(sdl) != 0)
    return (-1);
  return (0);
}

void          cleanup(t_sdl *sdl)
{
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

void          initial_calc(t_raycaster *rc, int x)
{
  double      camera_x;

  camera_x = 2 * x / (double)(WIN_X) - 1;
  rc->ray_dir_x = rc->player_dir_x + rc->player_plane_x * camera_x;
  rc->ray_dir_y = rc->player_dir_y + rc->player_plane_y * camera_x;
  rc->map_x = (int)(rc->player_pos_x);
  rc->map_y = (int)(rc->player_pos_y);
  rc->delta_dist_x = (rc->ray_dir_x == 0) ? 1e30 : fabs(1 / rc->ray_dir_x);
  rc->delta_dist_y = (rc->ray_dir_y == 0) ? 1e30 : fabs(1 / rc->ray_dir_y);
  if (rc->ray_dir_x < 0)
  {
    rc->step_x = -1;
    rc->side_dist_x = (rc->player_pos_x - rc->map_x) * rc->delta_dist_x;
  }
  else
  {
    rc->step_x = 1;
    rc->side_dist_x = (rc->map_x + 1.0 - rc->player_pos_x) * rc->delta_dist_x;
  }
  if (rc->ray_dir_y < 0)
  {
    rc->step_y = -1;
    rc->side_dist_y = (rc->player_pos_y - rc->map_y) * rc->delta_dist_y;
  }
  else
  {
    rc->step_y = 1;
    rc->side_dist_y = (rc->map_y + 1.0 - rc->player_pos_y) * rc->delta_dist_y;
  }
}

void          perform_dda(t_raycaster *rc)
{
  int         hit;

  hit = 0;
  while (hit == 0)
  {
    if (rc->side_dist_x < rc->side_dist_y)
    {
      rc->side_dist_x += rc->delta_dist_x;
      rc->map_x += rc->step_x;
      rc->side = 0;
    }
    else
    {
      rc->side_dist_y += rc->delta_dist_y;
      rc->map_y += rc->step_y;
      rc->side = 1;
    }
    if (worldMap[rc->map_x][rc->map_y] > 0)
      hit = 1;
  }
}

void          calc_wall_height(t_raycaster *rc)
{
  if (rc->side == 0)
    rc->perp_wall_dist = rc->side_dist_x - rc->delta_dist_x;
  else
    rc->perp_wall_dist = rc->side_dist_y - rc->delta_dist_y;
  if (rc->perp_wall_dist < MIN_WALL_DIST)
    rc->perp_wall_dist = MIN_WALL_DIST;
  rc->line_height = (int)(WIN_Y / rc->perp_wall_dist);
  rc->draw_start = -rc->line_height / 2 + WIN_Y / 2;
  if (rc->draw_start < 0)
    rc->draw_start = 0;
  rc->draw_end = rc->line_height / 2 + WIN_Y / 2;
  if (rc->draw_end >= WIN_Y)
    rc->draw_end = WIN_Y - 1;
}

int           calc_tex_x(t_raycaster *rc)
{
  double      wall_x;
  int         tex_x;

  if (rc->side == 0)
    wall_x = rc->player_pos_y + rc->perp_wall_dist * rc->ray_dir_y;
  else
    wall_x = rc->player_pos_x + rc->perp_wall_dist * rc->ray_dir_x;
  wall_x -= floor(wall_x);
  tex_x = (int)(wall_x * TEX_W);
  if (tex_x >= TEX_W)
    tex_x = TEX_W - 1;
  if ((rc->side == 0 && rc->ray_dir_x > 0) || (rc->side == 1 && rc->ray_dir_y < 0))
    tex_x = TEX_W - tex_x - 1;
  return (tex_x);
}

/*
** Texels of the full size texture that tex_x moves across from one screen
** column to the next. The hit point on an x-side wall is
** pos_y + (wall - pos_x) * ray_dir_y / ray_dir_x; differentiating along the
** camera plane gives perp_wall_dist * cross / ray_dir_x per unit of camera_x,
** where cross = plane_x * dir_y - plane_y * dir_x is the same for every ray.
** y-side walls are symmetric, with ray_dir_y as the divisor.
*/
double        wall_footprint_x(t_raycaster *rc)
{
  double      cross;
  double      ray_dir;

  cross = rc->player_plane_x * rc->player_dir_y - rc->player_plane_y * rc->player_dir_x;
  ray_dir = (rc->side == 0) ? rc->ray_dir_x : rc->ray_dir_y;
  if (ray_dir == 0)
    return (TEX_W);
  return (fabs(rc->perp_wall_dist * cross / ray_dir) * 2.0 / WIN_X * TEX_W);
}

/*
** Wall textures are stored column-major (see texture.c), so a vertical strip
** reads contiguous memory. The mip level is picked from both the vertical
** texel step and the horizontal one between columns, which grows on walls
** seen at a grazing angle.
*/
void          draw_vert_line(t_sdl *sdl, t_raycaster *rc, int x)
{
  const Uint32 *column;
  int         level;
  int         tex_h;
  int         tex_y;
  double      step;
  double      tex_pos;
  Uint32      shade;

  step = (double)TEX_H / rc->line_height;
  level = mip_level(wall_footprint_x(rc), step);
  tex_h = TEX_H >> level;
  step /= (1 << level);
  column = sdl->textures[worldMap[rc->map_x][rc->map_y]][level]
    + (calc_tex_x(rc) >> level) * tex_h;
  tex_pos = (rc->draw_start - WIN_Y / 2 + rc->line_height / 2) * step;
  shade = night_factor(rc->perp_wall_dist);
  if (rc->side == 1)
    shade /= 2;
  for (int y = rc->draw_start; y <= rc->draw_end; y++)
  {
    tex_y = (int)tex_pos & (tex_h - 1);
    tex_pos += step;
    sdl->buffer[y * WIN_X + x] = shade_pixel(column[tex_y], shade);
  }
}

/*
** Floor casting, one horizontal scanline at a time. Each floor row y is
** mirrored by the ceiling row WIN_Y - y - 1, which is at the same distance.
** Rows are sampled at the pixel center (+ 0.5) so the horizon never divides
** by zero and every row of the screen gets filled.
** The mip level is picked per row from the texel step along the row and the
** one between rows (see mip_level). Texture coordinates are walked in 16.16
** fixed point; unsigned wraparound is harmless since only the low bits are
** used. Steps go through Sint64 so that converting a large step is still
** defined behavior, whatever the window size, FOV or MIP_LEVELS.
*/
void          draw_floor_ceiling(t_sdl *sdl, t_raycaster *rc)
{
  const Uint32 *floor_tex;
  const Uint32 *ceiling_tex;
  Uint32      *floor_row;
  Uint32      *ceiling_row;
  double      ray_x0;
  double      ray_y0;
  double      row_pos;
  double      row_dist;
  double      floor_x;
  double      floor_y;
  double      step_x;
  double      step_y;
  int         level;
  int         tex_w;
  int         tex_h;
  Uint32      fx;
  Uint32      fy;
  Uint32      step_fx;
  Uint32      step_fy;
  Uint32      shade;
  Uint32      tex_off;

  ray_x0 = rc->player_dir_x - rc->player_plane_x;
  ray_y0 = rc->player_dir_y - rc->player_plane_y;
  for (int y = WIN_Y / 2; y < WIN_Y; y++)
  {
    row_pos = y - WIN_Y / 2 + 0.5;
    row_dist = (0.5 * WIN_Y) / row_pos;
    step_x = row_dist * 2 * rc->player_plane_x / WIN_X;
    step_y = row_dist * 2 * rc->player_plane_y / WIN_X;
    floor_x = rc->player_pos_x + row_dist * ray_x0;
    floor_y = rc->player_pos_y + row_dist * ray_y0;
    level = mip_level(hypot(step_x, step_y) * TEX_W, row_dist / row_pos * TEX_H);
    tex_w = TEX_W >> level;
    tex_h = TEX_H >> level;
    fx = (Uint32)((floor_x - floor(floor_x)) * tex_w * 65536.0);
    fy = (Uint32)((floor_y - floor(floor_y)) * tex_h * 65536.0);
    step_fx = (Uint32)(Sint64)(step_x * tex_w * 65536.0);
    step_fy = (Uint32)(Sint64)(step_y * tex_h * 65536.0);
    floor_tex = sdl->textures[FLOOR_TEX][level];
    ceiling_tex = sdl->textures[CEILING_TEX][level];
    floor_row = sdl->buffer + y * WIN_X;
    ceiling_row = sdl->buffer + (WIN_Y - y - 1) * WIN_X;
    shade = night_factor(row_dist);
    for (int x = 0; x < WIN_X; x++)
    {
      tex_off = ((fy >> 16) & (tex_h - 1)) * tex_w + ((fx >> 16) & (tex_w - 1));
      fx += step_fx;
      fy += step_fy;
      floor_row[x] = shade_pixel(floor_tex[tex_off], shade);
      ceiling_row[x] = shade_pixel(ceiling_tex[tex_off], shade);
    }
  }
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
static void   handle_mouse(t_sdl *sdl, t_raycaster *rc, SDL_Event *event)
{
  int         button;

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
      player_action(rc, button);
    sdl->hud_pressed = -1;
  }
}

/*
** Actions are ignored while the player is moving, so holding a key moves
** again each time the animation is over and the key repeats.
*/
int           handle_events(t_sdl *sdl, t_raycaster *rc)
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
        player_action(rc, action);
    }
    else if (event.type == SDL_EVENT_MOUSE_MOTION
             || event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE
             || event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
             || event.type == SDL_EVENT_MOUSE_BUTTON_UP)
      handle_mouse(sdl, rc, &event);
  }
  return (0);
}

void          raycaster(t_sdl *sdl, t_raycaster *rc)
{
  bool        done;

  done = false;
  while(!done)
  {
    update_player(rc);
    draw_floor_ceiling(sdl, rc);
    for(int x = 0; x < WIN_X; x++)
    {
      initial_calc(rc, x);
      perform_dda(rc);
      calc_wall_height(rc);
      draw_vert_line(sdl, rc, x);
    }
    draw_minimap(sdl, rc);
    draw_hud(sdl, rc);
    render_frame(sdl);
    if (handle_events(sdl, rc) != 0)
      done = true;
  }
}

int           main(void)
{
  t_sdl       sdl;
  t_raycaster rc;

  if (init(&sdl, &rc) != 0)
  {
    cleanup(&sdl);
    return (1);
  }
  raycaster(&sdl, &rc);
  cleanup(&sdl);
  return (0);
}
