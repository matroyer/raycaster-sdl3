/*
** hud.c
*/

#include "raycaster.h"

/*
** The action buttons, HUD_COLS x HUD_ROWS, numbered row by row in the order
** of the ACT_* actions. Returns the button under the screen point (x, y),
** or -1 outside the buttons and in the gaps between them.
*/
int           hud_button_at(float x, float y)
{
  int         dx;
  int         dy;
  int         col;
  int         row;

  if (x < HUD_LEFT || y < HUD_TOP)
    return (-1);
  dx = (int)x - HUD_LEFT;
  dy = (int)y - HUD_TOP;
  col = dx / (HUD_ICON + HUD_GAP);
  row = dy / (HUD_ICON + HUD_GAP);
  if (col >= HUD_COLS || row >= HUD_ROWS
      || dx % (HUD_ICON + HUD_GAP) >= HUD_ICON
      || dy % (HUD_ICON + HUD_GAP) >= HUD_ICON)
    return (-1);
  return (row * HUD_COLS + col);
}

/*
** State shown by a button: disabled when its action is not possible from
** where the player is going, pressed while the mouse button is held on it
** and the cursor is still over it, hovered when the cursor is over it.
*/
static int    button_state(t_game *game, int button)
{
  t_sdl       *sdl;

  sdl = &game->sdl;
  if (!player_can(&game->player, &game->level, button))
    return (HUD_DISABLED);
  if (sdl->hud_hover == button && sdl->hud_pressed == button)
    return (HUD_PRESSED);
  if (sdl->hud_hover == button)
    return (HUD_HOVER);
  return (HUD_NORMAL);
}

/*
** Draws the buttons into the screen buffer, alpha-blended over the scene.
** Icons are stored as NB_ACTIONS x NB_HUD_STATES row-major ARGB8888 images.
*/
void          draw_hud(t_game *game)
{
  t_sdl       *sdl;
  const Uint32 *icon;
  Uint32      *row;
  int         left;
  int         top;

  sdl = &game->sdl;
  for (int b = 0; b < NB_ACTIONS; b++)
  {
    icon = sdl->hud_icons
      + (size_t)(b * NB_HUD_STATES + button_state(game, b)) * HUD_ICON * HUD_ICON;
    left = HUD_LEFT + (b % HUD_COLS) * (HUD_ICON + HUD_GAP);
    top = HUD_TOP + (b / HUD_COLS) * (HUD_ICON + HUD_GAP);
    for (int y = 0; y < HUD_ICON; y++)
    {
      row = sdl->buffer + (top + y) * WIN_X + left;
      for (int x = 0; x < HUD_ICON; x++)
        row[x] = blend_pixel(row[x], icon[y * HUD_ICON + x]);
    }
  }
}
