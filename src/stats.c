/*
** stats.c
*/

#include "raycaster.h"

/*
** What the player starts a game with.
*/
void          init_stats(t_stats *stats)
{
  stats->health = MAX_HEALTH;
  stats->ammo = START_AMMO;
  stats->score = 0;
  stats->lives = START_LIVES;
  stats->keys = 0;
}

/*
** Picks up a pickup (PICKUP_*) worth amount, and returns whether it was
** taken: a medkit or ammo is left where it lies when the player is full.
** Health and ammunition stop at MAX_HEALTH and MAX_AMMO.
*/
bool          pick_up(t_stats *stats, int item, int amount)
{
  if (item == PICKUP_HEALTH && stats->health < MAX_HEALTH)
    stats->health = SDL_min(MAX_HEALTH, stats->health + amount);
  else if (item == PICKUP_AMMO && stats->ammo < MAX_AMMO)
    stats->ammo = SDL_min(MAX_AMMO, stats->ammo + amount);
  else if (item == PICKUP_KEY_GOLD)
    stats->keys |= KEY_GOLD;
  else if (item == PICKUP_KEY_SILVER)
    stats->keys |= KEY_SILVER;
  else if (item == PICKUP_TREASURE)
    stats->score += amount;
  else
    return (false);
  return (true);
}
