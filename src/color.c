/*
** color.c
*/

#include "raycaster.h"

/*
** Distance-based darkening, min(1, AMB_LIGHT / distance), as a fixed point
** factor for shade_pixel (SHADE_ONE is full brightness).
*/
Uint32        night_factor(double distance)
{
  double      factor;

  factor = AMB_LIGHT / distance;
  if (factor > 1.0)
    factor = 1.0;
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
