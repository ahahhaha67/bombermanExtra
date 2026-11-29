/*
 * ai.h
 *
 *  Created on: 19 déc. 2016
 *	  Author: Jean-Hugo
 */
#include "Game.h"

#ifndef AI_H_
#define AI_H_

typedef struct BOARD BOARD;
typedef struct BOMBERMAN BOMBERMAN;
typedef enum DIRECTION DIRECTION;


void update_ai_bomberman(BOARD *board, BOMBERMAN *bomberman, int **grid_iteration, DIRECTION **grid_direction);
BOOLEAN try_to_drop_bomb(BOARD *board, BOMBERMAN *bomberman);
void get_to_goal(BOMBERMAN *bomberman);
BOOLEAN has_goal(BOMBERMAN * bomberman);
BOOLEAN goal_no_more_available(BOARD *board, BOMBERMAN *bomberman);
void set_new_goal(BOARD *board, BOMBERMAN *bomberman, int **grid_iteration, DIRECTION **grid_direction, int y, int x);
void set_new_defense_goal(BOARD *board, BOMBERMAN *bomberman, int **grid_iteration, DIRECTION **grid_direction,
		int y, int x);
void set_new_offense_goal(BOARD *board, BOMBERMAN *bomberman, int **grid_iteration, DIRECTION **grid_direction, int y, int x);
DIRECTION get_direction_to_closest_safe_cell(BOARD *board, int **grid_iteration, DIRECTION **grid_direction, int y, int x);
void mark_around_position(BOARD *board, int **grid_iteration, DIRECTION **grid_direction, int y, int x, int iteration);
BOOLEAN safe_cell_around_exist_after_dropping_bomb(BOARD *board, int y, int x);
BOOLEAN is_dangerous_area(BOARD *board, int y, int x);
BOOLEAN is_safe_area_around(BOARD *board, int y, int x, int axis_to_include);
BOOLEAN need_wrapping(BOARD *board, BOMBERMAN * bomberman);
BOOLEAN reached_his_goal(BOMBERMAN *bomberman);

#endif /* AI_H_ */
