#include "Game.h"

#ifndef GRID_H_INCLUDED
#define GRID_H_INCLUDED

#include "cell_type.h"
typedef struct BOMBERMAN BOMBERMAN;
typedef struct ASSETS ASSETS;
typedef struct BOMB BOMB;
typedef struct BONUS BONUS;

struct CELL{
	CELL_TYPE type;
	BOMB *bomb;
	BONUS *bonus;
	BOMBERMAN *bomberman[NB_BOMBERMAN];
};
typedef struct CELL CELL;

struct BOARD{
    int l_size, c_size;
    CELL grid[BOARD_SIZE][BOARD_SIZE];
    BOOLEAN scenery_dirty;
};
typedef struct BOARD BOARD;
typedef struct GRAPHIC_PARAM GRAPHIC_PARAM;

BOARD* alloc_board(void);
void reset_board(BOARD *board);
void free_board(BOARD *board);
BOOLEAN update_board(GRAPHIC_PARAM *g_param, BOARD *board, BOMBERMAN *bomberman);
void update_cell(BOARD *board, GRAPHIC_PARAM *g_param, int y, int x);
void display_board(GRAPHIC_PARAM *g_param, BOARD *board, BOMBERMAN *bomberman);
void display_scenery(GRAPHIC_PARAM *g_param, BOARD *board);
void display_player_hud(RENDERER *renderer, CONST BOMBERMAN *players);
void display_status(GRAPHIC_PARAM *g_param, BOOLEAN paused, BOOLEAN game_over);
#endif
