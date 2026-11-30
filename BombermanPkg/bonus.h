#include "Game.h"

#ifndef BONUS_H_INCLUDED
#define BONUS_H_INCLUDED

typedef struct BOMBERMAN BOMBERMAN;
typedef struct BOARD BOARD;
typedef struct ASSETS ASSETS;

enum BONUS_TYPE{
	MOREPOWER, MORESPEED, MOREBOMB, MAXPOWER, MALUS, SHIELD, KICK, REMOTE
};
typedef enum BONUS_TYPE BONUS_TYPE;



struct BONUS{
	BONUS_TYPE type;
	RECT sprite;
};
typedef struct BONUS BONUS;


void init_bonus(BONUS *bonus, CONST ASSETS *assets, BONUS_TYPE type);
void apply_bonus_on_bomberman(BOARD *board, int y, int x, BOMBERMAN *bomberman);
void spawn_bonus(BOARD *board, ASSETS *assets, int y, int x);

#endif
