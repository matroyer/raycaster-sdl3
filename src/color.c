/*
** color.c
*/

#include "raycaster.h"

/*
** Light carried by the player, at distance cells: full brightness at the
** player, LIGHT_AMBIENT + (1 - LIGHT_AMBIENT) / (1 + (distance /
** LIGHT_FALLOFF)^2), so it fades smoothly and never quite reaches black.
** Returned as a fixed point factor for shade_pixel (SHADE_ONE is full).
*/
Uint32        light_factor(double distance)
{
  double      ratio;
  double      factor;

  ratio = distance / LIGHT_FALLOFF;
  factor = LIGHT_AMBIENT + (1.0 - LIGHT_AMBIENT) / (1.0 + ratio * ratio);
  return ((Uint32)(factor * SHADE_ONE));
}

/*
** Mipmap level to sample when one screen pixel covers foot_u by foot_v texels
** of the full size texture. The level comes from the pixel's area,
** sqrt(foot_u * foot_v): the larger axis alone would over-blur surfaces seen
** at a grazing angle, and the smaller axis alone would let them alias.
** Returns floor(log2), clamped to the levels we have.
*/
int           mip_level(double foot_u, double foot_v)
{
  double      texels_per_pixel;
  int         level;

  texels_per_pixel = sqrt(foot_u * foot_v);
  if (!(texels_per_pixel >= 2.0))
    return (0);
  level = ilogb(texels_per_pixel);
  if (level > MIP_LEVELS - 1)
    level = MIP_LEVELS - 1;
  return (level);
}
