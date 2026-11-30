#include "Game.h"

#ifndef BOMB_H_
#define BOMB_H_
#include "direction.h"
typedef struct BOMBERMAN BOMBERMAN;
typedef struct BOARD BOARD;
typedef struct ASSETS ASSETS;

#define BOMB_FUSE_FRAMES 150
#define BOMB_EXPLOSION_FRAMES 20
#define BOMB_MAX_POWER(columns) ((columns) / 2 - 1)

struct BOMB{
	int x, y, power, timer, up, down, left, right;
	int *bomberman_bomb_left;
	BOOLEAN has_explode, remote;
	RECT sprite;
};

typedef struct BOMB BOMB;
typedef struct GRAPHIC_PARAM GRAPHIC_PARAM;

BOMB *init_bomb(int x, int y, int power, int *bomberman_bomb_left);
int can_drop_bomb(BOARD *board, BOMBERMAN *bomberman);
void drop_bomb(BOARD *board, BOMBERMAN *bomberman);
void drop_super_bomb(BOARD *board, BOMBERMAN *bomberman);
void drop_remote_bomb(BOARD *board, BOMBERMAN *bomberman);
void detonate_remote_bombs(BOARD *board, BOMBERMAN *bomberman);
BOOLEAN kick_bomb(BOARD *board, BOMB *bomb, DIRECTION direction);
void update_bomb(BOARD *board, BOMB *bomb);
void explode_around(BOARD *board, BOMB *bomb, ASSETS *assets);
void update_damages(BOARD *board, BOMB *bomb);
void render_bombs(GRAPHIC_PARAM *g_param, BOARD *board);
void free_bomb(BOARD *board, BOMB *bomb);

void function_around_bomb(BOARD *board, BOMB *bomb, void *parameters,
		BOOLEAN (*function)(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
				DIRECTION direction, void *extra_parameters));
BOOLEAN explode_cell(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
		DIRECTION direction, void *extra_parameters);
BOOLEAN handle_damages(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
		DIRECTION direction, void *extra_parameters);
BOOLEAN render_bomb(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
		DIRECTION direction, void *extra_parameters);
#endif
