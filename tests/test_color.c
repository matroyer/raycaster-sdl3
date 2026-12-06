/*
** test_color.c
*/

#include "test.h"

static void   test_light(void)
{
  Uint32      previous;
  Uint32      factor;

  CHECK_INT(light_factor(0), SHADE_ONE);
  previous = light_factor(0);
  for (double d = 0.25; d < 100; d *= 1.5)
  {
    factor = light_factor(d);
    CHECK(factor <= previous);
    CHECK(factor >= (Uint32)(LIGHT_AMBIENT * SHADE_ONE));
    previous = factor;
  }
  CHECK(light_factor(LIGHT_FALLOFF) < SHADE_ONE);
  CHECK(light_factor(1e9) >= (Uint32)(LIGHT_AMBIENT * SHADE_ONE));
}

static void   test_mip(void)
{
  CHECK_INT(mip_level(0, 0), 0);
  CHECK_INT(mip_level(1, 1), 0);
  CHECK_INT(mip_level(1.99, 1.99), 0);
  CHECK_INT(mip_level(2, 2), 1);
  CHECK_INT(mip_level(4, 1), 1);                  // the area: sqrt(4 * 1)
  CHECK_INT(mip_level(16, 16), 4);
  CHECK_INT(mip_level(1e9, 1e9), MIP_LEVELS - 1);
}

static void   test_pixels(void)
{
  CHECK_INT(shade_pixel(0xFFFFFF, SHADE_ONE), 0xFFFFFF);
  CHECK_INT(shade_pixel(0xFFFFFF, SHADE_ONE * 4), 0xFFFFFF);    // clamped
  CHECK_INT(shade_pixel(0x808080, SHADE_ONE / 2), 0x404040);
  CHECK_INT(shade_pixel(0x123456, 0), 0);
  CHECK_INT(shade_pixel(0xFF123456, SHADE_ONE), 0x123456);      // no alpha
  CHECK_INT(blend_pixel(0x102030, 0xFFAABBCC), 0xAABBCC);
  CHECK_INT(blend_pixel(0x102030, 0x00AABBCC), 0x102030);
  CHECK_INT(blend_pixel(0x000000, 0x80FFFFFF), 0x808080);
}

void          test_color(void)
{
  test_light();
  test_mip();
  test_pixels();
}
