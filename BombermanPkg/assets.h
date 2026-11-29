/*
 * scenery.h
 *
 *  Created on: 18 nov. 2016
 *      Author: Jean-Hugo
 */

#include "Game.h"

#ifndef ASSETS_H_
#define ASSETS_H_

typedef struct ASSETS ASSETS;

struct ASSETS{
	RECT wall, wall_breakable, ground, explosion, bonus_bomb, bonus_power, bonus_max_power, bonus_speed, malus;
	CONST TEXTURE *spritesheet; // The spritesheet with all the texture.
};

void init_assets(ASSETS *assets);

#endif
