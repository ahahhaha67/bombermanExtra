/*
 * bomberman.h
 *
 *  Created on: 17 nov. 2016
 *      Author: Jean-Hugo
 */
#include "Game.h"

#ifndef BOMBERMAN_H_
#define BOMBERMAN_H_
#include "direction.h"
typedef struct BOARD BOARD;

struct BOMBERMAN{
	int id;
    float x, y, speed;
    int bomb_left, bomb_power;
    int x_goal, y_goal;
    DIRECTION direction;
    BOOLEAN move_down, move_left, move_right, move_up, is_dead;
    /* Cheat: an immortal bomberman ignores explosions. See CHEATS.md. */
    BOOLEAN immortal;
    RECT sprite;
    RECT hitbox;
};
typedef struct BOMBERMAN BOMBERMAN;

BOMBERMAN* alloc_bomberman(void);
void reset_bomberman(BOMBERMAN *bomberman, BOARD *board);
void update_bomberman(BOARD *board, BOMBERMAN *bomberman);
void update_position(BOARD *board, BOMBERMAN *bomberman);
void update_bomberman_animation(BOMBERMAN *bomberman);
void render_bomberman(RENDERER *renderer, BOMBERMAN *bomberman, CONST TEXTURE *spritesheet, RECT *draw_pos);
void free_bomberman(BOMBERMAN * bomberman);
int can_go_over(BOARD *board, BOMBERMAN *bomberman, float next_y, float next_x,
		int next_y_in_tab, int next_x_in_tab);
BOOLEAN is_moving(BOMBERMAN *bomberman);
float get_next_val(float val, float size);
int from_pixel_to_grid_coord(BOARD *board, float pos, int fwidth);
int hitbox_collide(BOARD *board, BOMBERMAN *bomberman, float next_y, float next_x,
		int next_y_in_tab, int next_x_in_tab);

#endif /* BOMBERMAN_H_ */
