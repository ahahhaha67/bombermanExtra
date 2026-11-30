#include "Game.h"


#include "board.h"
#include "bomb.h"
#include "bonus.h"
#include "bomberman.h"
#include "assets.h"

void apply_bonus_on_bomberman(BOARD *board, int y, int x, BOMBERMAN *bomberman)
{

	if(bomberman->speed == 1.0f){
		bomberman->speed = 1.5f;
	}

	switch(board->grid[y][x].bonus->type){
	case MOREBOMB:
		bomberman->bomb_left++;
		break;
	case MOREPOWER:
		if(bomberman->bomb_power < BOMB_MAX_POWER(board->c_size)){
			bomberman->bomb_power++;
		}
		break;
	case MORESPEED:
		if(bomberman->speed + 0.3f <= 3.0f){
			bomberman->speed += 0.3f;
		}
		break;
	case MALUS:
		bomberman->speed = 1.0f;
		break;
	case SHIELD:
		bomberman->shield = TRUE;
		break;
	case KICK:
		bomberman->kick = TRUE;
		break;
	case REMOTE:
		bomberman->remote_control = TRUE;
		break;
	case MAXPOWER:
		bomberman->bomb_power = BOMB_MAX_POWER(board->c_size);
		break;
	}

	FreePool(board->grid[y][x].bonus);
	board->scenery_dirty = TRUE;
	board->grid[y][x].bonus = NULL;
}

void init_bonus(BONUS *bonus, CONST ASSETS *assets, BONUS_TYPE type)
{
	CONST RECT *sprites[] = {
		[MOREPOWER] = &assets->bonus_power,
		[MORESPEED] = &assets->bonus_speed,
		[MOREBOMB] = &assets->bonus_bomb,
		[MAXPOWER] = &assets->bonus_max_power,
		[MALUS] = &assets->malus,
	};
	bonus->type = type;
	bonus->sprite = type < SHIELD ? *sprites[type] : (RECT){0};
}

void spawn_bonus(BOARD *board, ASSETS *assets, int y, int x){

	int alea;
	BONUS_TYPE type;
	BONUS *bonus = AllocatePool(sizeof(*bonus));
	if (bonus == NULL) {
		return;
	}

	alea = GameRandom()%100;
	if(alea < 30){
		type = SHIELD + alea / 10;
	} else if(alea < 37){
		type = MALUS;
	} else if(alea < 53){
		type = MORESPEED;
	} else if(alea < 75){
		type = MOREBOMB;
	} else if(alea < 95){
		type = MOREPOWER;
	} else {
		type = MAXPOWER;
	}

	init_bonus(bonus, assets, type);
	board->grid[y][x].bonus = bonus;
}
