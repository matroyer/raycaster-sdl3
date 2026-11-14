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
** Mipmap level to sample when one screen pixel covers texels_per_pixel
** texels of the full size texture: floor(log2), clamped to the levels we have.
*/
int           mip_level(double texels_per_pixel)
{
  int         level;

  level = 0;
  while (texels_per_pixel >= 2.0 && level < MIP_LEVELS - 1)
  {
    texels_per_pixel /= 2.0;
    level++;
  }
  return (level);
}
