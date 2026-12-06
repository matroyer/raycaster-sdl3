/*
** test_hud.c
*/

#include "test.h"

#define STEP  (HUD_ICON + HUD_GAP)

void          test_hud(void)
{
  int         x;
  int         y;

  // The corners of every button, numbered row by row
  for (int b = 0; b < NB_ACTIONS; b++)
  {
    x = HUD_LEFT + (b % HUD_COLS) * STEP;
    y = HUD_TOP + (b / HUD_COLS) * STEP;
    CHECK_INT(hud_button_at(x, y), b);
    CHECK_INT(hud_button_at(x + HUD_ICON - 1, y + HUD_ICON - 1), b);
    CHECK_INT(hud_button_at(x + HUD_ICON - 0.5f, y + 1), b);
  }
  // The gaps between the buttons
  CHECK_INT(hud_button_at(HUD_LEFT + HUD_ICON, HUD_TOP), -1);
  CHECK_INT(hud_button_at(HUD_LEFT + STEP - 1, HUD_TOP), -1);
  CHECK_INT(hud_button_at(HUD_LEFT, HUD_TOP + HUD_ICON), -1);
  // Around the HUD
  CHECK_INT(hud_button_at(HUD_LEFT - 1, HUD_TOP), -1);
  CHECK_INT(hud_button_at(HUD_LEFT - 0.5f, HUD_TOP), -1);
  CHECK_INT(hud_button_at(HUD_LEFT, HUD_TOP - 1), -1);
  CHECK_INT(hud_button_at(HUD_LEFT + HUD_W, HUD_TOP), -1);
  CHECK_INT(hud_button_at(HUD_LEFT, HUD_TOP + HUD_H), -1);
  CHECK_INT(hud_button_at(0, 0), -1);
  CHECK_INT(hud_button_at(WIN_X - 1, WIN_Y - 1), -1);
}
