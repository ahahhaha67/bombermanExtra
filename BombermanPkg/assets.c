/*
 * Sprite coordinates from the original Bomberman by Jean-Hugo.
 */
#include "assets.h"

void init_assets(ASSETS *assets)
{
  assets->wall           = (RECT){  0, 114, 16, 16 };
  assets->wall_breakable = (RECT){ 17, 114, 16, 16 };
  assets->ground         = (RECT){119, 114, 16, 16 };
  assets->bonus_bomb     = (RECT){  0, 131, 16, 16 };
  assets->bonus_power    = (RECT){ 68, 131, 16, 16 };
  assets->bonus_max_power= (RECT){102, 131, 16, 16 };
  assets->bonus_speed    = (RECT){ 17, 131, 16, 16 };
  assets->malus          = (RECT){ 85, 131, 16, 16 };
  assets->explosion      = (RECT){175,  99, 16, 16 };
  assets->spritesheet    = &SpriteSheet;
}
