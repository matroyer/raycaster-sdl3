/*
** sprite.c
*/

#include "raycaster.h"

// A sprite projected on the screen: its depth along the view direction,
// its left and top edges and its size in pixels (as doubles, so it moves
// smoothly), its opacity (0..256, below 256 when it fades out up close)
// and its mip chain
typedef struct      s_sprite_view
{
  double          depth;
  Uint32          fade;
  double          left;
  double          top;
  double          width;
  double          height;
  const t_sprite_tex *tex;
} t_sprite_view;

/*
** Sorts the props from the farthest to the closest, to draw them back to
** front. An insertion sort, as the order barely changes from one frame to
** the next: on an almost sorted list it is nearly linear.
*/
static void   sort_props(t_level *level, const t_player *player)
{
  t_prop      prop;
  double      dx;
  double      dy;
  int         j;

  for (int i = 0; i < level->nb_props; i++)
  {
    dx = level->props[i].x - player->pos_x;
    dy = level->props[i].y - player->pos_y;
    level->props[i].dist = dx * dx + dy * dy;
  }
  for (int i = 1; i < level->nb_props; i++)
  {
    prop = level->props[i];
    j = i - 1;
    while (j >= 0 && level->props[j].dist < prop.dist)
    {
      level->props[j + 1] = level->props[j];
      j--;
    }
    level->props[j + 1] = prop;
  }
}

/*
** Projects a prop: its offset from the player is written in the camera's
** basis, offset = depth * dir + cam * plane, by inverting the matrix
** [plane dir] (det is the same cross product as in wall_footprint_x). A
** point at camera_x = cam / depth lands where render.c casts that ray.
** The sprite is a cell tall, like a wall, and a cell wide: at depth d a
** cell spans WIN_X / (2 * |plane| * d) columns, |plane| being |det| as dir
** is a unit vector perpendicular to plane. Between SPRITE_FADE and
** SPRITE_NEAR the opacity of a sprite that is not solid falls linearly to
** 0. Returns false when the sprite is behind the player, or not solid and
** closer than SPRITE_NEAR. A solid sprite does not fade: the player cannot
** come closer than PLAYER_RADIUS to its cell.
*/
static bool   project_prop(const t_player *player, const t_prop *prop,
                           bool solid, t_sprite_view *view)
{
  double      sx;
  double      sy;
  double      det;
  double      cam;

  sx = prop->x - player->pos_x;
  sy = prop->y - player->pos_y;
  det = player->plane_x * player->dir_y - player->dir_x * player->plane_y;
  if (det == 0)
    return (false);
  view->depth = (player->plane_x * sy - player->plane_y * sx) / det;
  if (view->depth <= (solid ? MIN_WALL_DIST : SPRITE_NEAR))
    return (false);
  view->fade = 256;
  if (!solid && view->depth < SPRITE_FADE)
    view->fade = (Uint32)(256 * (view->depth - SPRITE_NEAR)
                          / (SPRITE_FADE - SPRITE_NEAR));
  cam = (player->dir_y * sx - player->dir_x * sy) / det;
  view->height = WIN_Y / view->depth;
  view->width = WIN_X / (2 * fabs(det) * view->depth);
  view->left = WIN_X / 2.0 * (1 + cam / view->depth) - view->width / 2;
  view->top = VIEW_H / 2.0 - view->height / 2;
  return (true);
}

/*
** Draws one column of a sprite, for the screen column x, pixels sampled at
** their center. Transparent texels are skipped, opaque ones written, and
** the others (antialiased edges, small mip levels) blended. A fading
** sprite has its alpha scaled by view->fade, so it is always blended.
*/
static void   draw_sprite_column(t_sdl *sdl, const t_sprite_view *view,
                                 int x, int level)
{
  const Uint32 *column;
  Uint32      texel;
  Uint32      shade;
  Uint32      alpha;
  int         tex_w;
  int         tex_h;
  int         tex_x;
  int         tex_y;
  int         y_start;
  int         y_end;
  double      step;
  double      tex_pos;

  tex_w = TEX_W >> level;
  tex_h = TEX_H >> level;
  tex_x = (int)((x + 0.5 - view->left) / view->width * tex_w);
  tex_x = SDL_clamp(tex_x, 0, tex_w - 1);
  column = view->tex->mip[level] + tex_x * tex_h;
  step = tex_h / view->height;
  y_start = SDL_max(0, (int)ceil(view->top - 0.5));
  y_end = SDL_min(VIEW_H - 1, (int)ceil(view->top + view->height - 0.5) - 1);
  tex_pos = (y_start + 0.5 - view->top) * step;
  shade = light_factor(view->depth);
  for (int y = y_start; y <= y_end; y++)
  {
    tex_y = SDL_min((int)tex_pos, tex_h - 1);
    tex_pos += step;
    texel = column[tex_y];
    alpha = (texel >> 24) * view->fade >> 8;
    if (alpha == 0)
      continue;
    if (alpha == 0xFF)
      sdl->buffer[y * WIN_X + x] = shade_pixel(texel, shade);
    else
      sdl->buffer[y * WIN_X + x] = blend_pixel(sdl->buffer[y * WIN_X + x],
        shade_pixel(texel, shade) | alpha << 24);
  }
}

/*
** Draws the props over the walls, back to front. A column of a sprite is
** drawn only where it is closer than the wall of that column (zbuffer, see
** render_scene); both distances are measured along the view direction.
** The mip level comes from the texels per pixel on both axes.
*/
void          draw_sprites(t_game *game, const double *zbuffer)
{
  t_sprite_view view;
  int         x_start;
  int         x_end;
  int         level;

  sort_props(&game->level, &game->player);
  for (int i = 0; i < game->level.nb_props; i++)
  {
    if (!project_prop(&game->player, &game->level.props[i],
                      game->level.sprite_solid[game->level.props[i].sprite],
                      &view))
      continue;
    view.tex = &game->sdl.sprite_tex[game->level.props[i].sprite];
    x_start = SDL_max(0, (int)ceil(view.left - 0.5));
    x_end = SDL_min(WIN_X - 1, (int)ceil(view.left + view.width - 0.5) - 1);
    level = mip_level(TEX_W / view.width, TEX_H / view.height);
    for (int x = x_start; x <= x_end; x++)
      if (view.depth < zbuffer[x])
        draw_sprite_column(&game->sdl, &view, x, level);
  }
}
