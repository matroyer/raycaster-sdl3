/*
** render.c
*/

#include "raycaster.h"

// Floor positions are walked in 32.32 fixed point: the integer part is the
// cell, the fraction the position inside it
#define FIX_SHIFT       32
#define FIX_ONE         4294967296.0

static void   init_ray(const t_player *player, t_ray *ray, int x)
{
  double      camera_x;

  camera_x = 2 * x / (double)(WIN_X) - 1;
  ray->dir_x = player->dir_x + player->plane_x * camera_x;
  ray->dir_y = player->dir_y + player->plane_y * camera_x;
  ray->map_x = (int)(player->pos_x);
  ray->map_y = (int)(player->pos_y);
  ray->delta_dist_x = (ray->dir_x == 0) ? 1e30 : fabs(1 / ray->dir_x);
  ray->delta_dist_y = (ray->dir_y == 0) ? 1e30 : fabs(1 / ray->dir_y);
  if (ray->dir_x < 0)
  {
    ray->step_x = -1;
    ray->side_dist_x = (player->pos_x - ray->map_x) * ray->delta_dist_x;
  }
  else
  {
    ray->step_x = 1;
    ray->side_dist_x = (ray->map_x + 1.0 - player->pos_x) * ray->delta_dist_x;
  }
  if (ray->dir_y < 0)
  {
    ray->step_y = -1;
    ray->side_dist_y = (player->pos_y - ray->map_y) * ray->delta_dist_y;
  }
  else
  {
    ray->step_y = 1;
    ray->side_dist_y = (ray->map_y + 1.0 - player->pos_y) * ray->delta_dist_y;
  }
}

/*
** Face of the wall cell the ray entered: a ray going south (+x) enters
** through the north face, one going east (+y) through the west face.
*/
static int    hit_face(const t_ray *ray)
{
  if (ray->side == 0)
    return (ray->step_x > 0 ? FACE_N : FACE_S);
  return (ray->step_y > 0 ? FACE_W : FACE_E);
}

/*
** The ray just entered the door cell of door. The panel lies across the
** middle of the cell, along the line map + 0.5 of the door's axis, so a ray
** that came in through a side of that axis meets it half a cell further,
** at mid, unless it leaves through another side first. The part of the
** panel from 0 to open along it has slid aside: the ray goes through it.
** Rays can only come in through the other axis from the walls around the
** door, which stopped them already. On a hit, tex_shift moves the
** texture with the panel.
*/
static bool   hit_door(const t_player *player, const t_door *door, t_ray *ray)
{
  double      mid;
  double      along;

  if (ray->side != door->axis)
    return (false);
  if (door->axis == 0)
  {
    mid = ray->side_dist_x - ray->delta_dist_x / 2;
    if (mid > ray->side_dist_y)
      return (false);
    along = player->pos_y + mid * ray->dir_y;
  }
  else
  {
    mid = ray->side_dist_y - ray->delta_dist_y / 2;
    if (mid > ray->side_dist_x)
      return (false);
    along = player->pos_x + mid * ray->dir_x;
  }
  if (along - floor(along) < door->open)
    return (false);
  ray->perp_wall_dist = mid;
  ray->tex = door->tex;
  ray->tex_shift = door->open;
  return (true);
}

/*
** Walks the grid until the ray enters a wall cell, or meets the panel of a
** door, and picks the texture of the face it hits and its distance along
** the view direction. Stops with hit = false when it leaves the level,
** which need not have a solid border.
*/
static void   perform_dda(const t_level *level, const t_player *player,
                          t_ray *ray)
{
  const t_cell *cell;

  ray->tex_shift = 0;
  while (true)
  {
    if (ray->side_dist_x < ray->side_dist_y)
    {
      ray->side_dist_x += ray->delta_dist_x;
      ray->map_x += ray->step_x;
      ray->side = 0;
    }
    else
    {
      ray->side_dist_y += ray->delta_dist_y;
      ray->map_y += ray->step_y;
      ray->side = 1;
    }
    cell = level_cell(level, ray->map_x, ray->map_y);
    if (!cell)
    {
      ray->hit = false;
      return;
    }
    ray->face = hit_face(ray);
    if (cell->type == CELL_DOOR
        && hit_door(player, &level->doors[cell->door], ray))
    {
      ray->hit = true;
      return;
    }
    if (cell->type == CELL_WALL)
    {
      ray->hit = true;
      ray->tex = cell->wall_tex[ray->face];
      if (ray->side == 0)
        ray->perp_wall_dist = ray->side_dist_x - ray->delta_dist_x;
      else
        ray->perp_wall_dist = ray->side_dist_y - ray->delta_dist_y;
      return;
    }
  }
}

static void   calc_wall_height(t_ray *ray)
{
  if (ray->perp_wall_dist < MIN_WALL_DIST)
    ray->perp_wall_dist = MIN_WALL_DIST;
  ray->line_height = (int)(WIN_Y / ray->perp_wall_dist);
  ray->draw_start = -ray->line_height / 2 + VIEW_H / 2;
  if (ray->draw_start < 0)
    ray->draw_start = 0;
  ray->draw_end = ray->line_height / 2 + VIEW_H / 2;
  if (ray->draw_end >= VIEW_H)
    ray->draw_end = VIEW_H - 1;
}

static int    calc_tex_x(const t_player *player, const t_ray *ray)
{
  double      wall_x;
  int         tex_x;

  if (ray->side == 0)
    wall_x = player->pos_y + ray->perp_wall_dist * ray->dir_y;
  else
    wall_x = player->pos_x + ray->perp_wall_dist * ray->dir_x;
  wall_x -= floor(wall_x) + ray->tex_shift;
  tex_x = (int)(wall_x * TEX_W);
  if (tex_x >= TEX_W)
    tex_x = TEX_W - 1;
  if ((ray->side == 0 && ray->dir_x > 0) || (ray->side == 1 && ray->dir_y < 0))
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
static double wall_footprint_x(const t_player *player, const t_ray *ray)
{
  double      cross;
  double      ray_dir;

  cross = player->plane_x * player->dir_y - player->plane_y * player->dir_x;
  ray_dir = (ray->side == 0) ? ray->dir_x : ray->dir_y;
  if (ray_dir == 0)
    return (TEX_W);
  return (fabs(ray->perp_wall_dist * cross / ray_dir) * 2.0 / WIN_X * TEX_W);
}

/*
** Wall textures are stored column-major (see texture.c), so a vertical strip
** reads contiguous memory. The mip level is picked from both the vertical
** texel step and the horizontal one between columns, which grows on walls
** seen at a grazing angle.
*/
static void   draw_vert_line(t_sdl *sdl, const t_player *player,
                             const t_ray *ray, int x)
{
  const Uint32 *column;
  int         level;
  int         tex_h;
  int         tex_y;
  double      step;
  double      tex_pos;
  Uint32      shade;

  step = (double)TEX_H / ray->line_height;
  level = mip_level(wall_footprint_x(player, ray), step);
  tex_h = TEX_H >> level;
  step /= (1 << level);
  column = sdl->textures[ray->tex].wall[level]
    + (calc_tex_x(player, ray) >> level) * tex_h;
  tex_pos = (ray->draw_start - VIEW_H / 2 + ray->line_height / 2) * step;
  shade = light_factor(ray->perp_wall_dist);
  for (int y = ray->draw_start; y <= ray->draw_end; y++)
  {
    tex_y = (int)tex_pos & (tex_h - 1);
    tex_pos += step;
    sdl->buffer[y * WIN_X + x] = shade_pixel(column[tex_y], shade);
  }
}

/*
** Floor casting, one horizontal scanline at a time. Each floor row y is
** mirrored by the ceiling row VIEW_H - y - 1, which is at the same distance
** and over the same cells. Rows are sampled at the pixel center (+ 0.5) so
** the horizon never divides by zero and every row of the screen gets filled.
** The mip level is picked per row from the texel step along the row and the
** one between rows (see mip_level). The position on the map is walked in
** 32.32 fixed point; each pixel takes the floor and ceiling textures of the
** cell it falls in (a floor or a door cell), and is black outside the
** level. Over a wall cell it
** keeps the textures of the last floor cell of the row (at first, the
** player's): such pixels are hidden by the walls, except where rounding
** leaves one at the foot or the top of a wall.
*/
static void   draw_floor_ceiling(t_sdl *sdl, const t_level *level,
                                 const t_player *player)
{
  const t_cell *cell;
  const t_cell *last_floor;
  Uint32      *floor_row;
  Uint32      *ceiling_row;
  double      ray_x0;
  double      ray_y0;
  double      row_pos;
  double      row_dist;
  double      step_x;
  double      step_y;
  int         mip;
  Uint64      tex_w;
  Uint64      tex_h;
  Sint64      wx;
  Sint64      wy;
  Sint64      step_wx;
  Sint64      step_wy;
  Uint32      shade;
  Uint32      tex_off;

  ray_x0 = player->dir_x - player->plane_x;
  ray_y0 = player->dir_y - player->plane_y;
  for (int y = VIEW_H / 2; y < VIEW_H; y++)
  {
    row_pos = y - VIEW_H / 2 + 0.5;
    row_dist = (0.5 * WIN_Y) / row_pos;
    step_x = row_dist * 2 * player->plane_x / WIN_X;
    step_y = row_dist * 2 * player->plane_y / WIN_X;
    mip = mip_level(hypot(step_x, step_y) * TEX_W, row_dist / row_pos * TEX_H);
    tex_w = TEX_W >> mip;
    tex_h = TEX_H >> mip;
    wx = (Sint64)((player->pos_x + row_dist * ray_x0) * FIX_ONE);
    wy = (Sint64)((player->pos_y + row_dist * ray_y0) * FIX_ONE);
    step_wx = (Sint64)(step_x * FIX_ONE);
    step_wy = (Sint64)(step_y * FIX_ONE);
    floor_row = sdl->buffer + y * WIN_X;
    ceiling_row = sdl->buffer + (VIEW_H - y - 1) * WIN_X;
    shade = light_factor(row_dist);
    last_floor = level_cell(level, player->cell_x, player->cell_y);
    for (int x = 0; x < WIN_X; x++)
    {
      cell = (wx < 0 || wy < 0) ? NULL
        : level_cell(level, (int)(wx >> FIX_SHIFT), (int)(wy >> FIX_SHIFT));
      if (cell && cell->floor_tex >= 0)
        last_floor = cell;
      if (cell)
      {
        tex_off = (Uint32)(((Uint64)(Uint32)wy * tex_h) >> FIX_SHIFT) * tex_w
          + (Uint32)(((Uint64)(Uint32)wx * tex_w) >> FIX_SHIFT);
        floor_row[x] = shade_pixel(sdl->textures[last_floor->floor_tex].flat[mip][tex_off], shade);
        ceiling_row[x] = shade_pixel(sdl->textures[last_floor->ceiling_tex].flat[mip][tex_off], shade);
      }
      else
      {
        floor_row[x] = 0;
        ceiling_row[x] = 0;
      }
      wx += step_wx;
      wy += step_wy;
    }
  }
}

/*
** Casts the ray of screen column x: where it hits and, if it does, the
** span of the column its wall or door covers.
*/
void          cast_column(const t_level *level, const t_player *player,
                          t_ray *ray, int x)
{
  init_ray(player, ray, x);
  perform_dda(level, player, ray);
  if (ray->hit)
    calc_wall_height(ray);
}

/*
** Draws the 3D view into the top VIEW_H rows of the buffer (the status bar
** takes the rest): the floor and ceiling fill every pixel of them, then one ray per column draws the walls over them. Columns whose
** ray leaves the level keep the floor and ceiling, black past the edge.
** The z-buffer keeps each column's wall distance (infinite without a wall),
** so the sprites, drawn last, are hidden behind the walls.
*/
void          render_scene(t_game *game)
{
  t_ray       ray;
  double      zbuffer[WIN_X];

  draw_floor_ceiling(&game->sdl, &game->level, &game->player);
  for (int x = 0; x < WIN_X; x++)
  {
    cast_column(&game->level, &game->player, &ray, x);
    zbuffer[x] = INFINITY;
    if (!ray.hit)
      continue;
    zbuffer[x] = ray.perp_wall_dist;
    draw_vert_line(&game->sdl, &game->player, &ray, x);
  }
  draw_sprites(game, zbuffer);
}
