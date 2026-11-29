#include "Game.h"

/*
 * bomberman.c
 *
 *  Created on: 17 nov. 2016
 *      Author: Jean-Hugo
 */
#include "board.h"
#include "bomberman.h"
#include "bomb.h"
#include "bonus.h"
#include "Audio.h"



#define SPRITE_SHIFT 5
#define FRAME_PER_WALK_ANIMATION 3
#define FRAME_PER_DEAD_ANIMATION 4
#define DEATH_ANIMATION_SPEED 500
#define ANIMATION_SPEED 250
#define SPEED 1.5f

#define AURA_THICKNESS 2
#define AURA_RGB 0x00D2FF


static RECT coll;

void update_bomberman(BOARD *board, BOMBERMAN *bomberman)
{
	int x, y;

	update_position(board, bomberman);
	update_bomberman_animation(bomberman);

	if(!bomberman->is_dead){
		x = from_pixel_to_grid_coord(board, bomberman->x, 1);
		y = from_pixel_to_grid_coord(board, bomberman->y, 0);

		// Walking on a bonus.
		if(board->grid[y][x].bonus != NULL){
			AudioPlayEffect(BonusSound);
			apply_bonus_on_bomberman(board, y, x, bomberman);
		}
	}
}

void render_bomberman(RENDERER *renderer, BOMBERMAN *bomberman, CONST TEXTURE *spritesheet, RECT *draw_pos)
{
	//Render sprite
	draw_pos->w = 24;
	draw_pos->h = 24;
	draw_pos->x = ((int)bomberman->x) - (draw_pos->w/2);
	draw_pos->y = ((int)bomberman->y) - (draw_pos->h/2 + SPRITE_SHIFT);

	// Cheat: a pulsing shield marks an immortal bomberman.
	if(bomberman->immortal){
		RECT aura = {draw_pos->x - AURA_THICKNESS, draw_pos->y - AURA_THICKNESS,
				draw_pos->w + 2*AURA_THICKNESS, draw_pos->h + 2*AURA_THICKNESS};
		UINT8 alpha = (UINT8)(100 + 130 * ((GameTicks() / ANIMATION_SPEED) & 1));
		DrawAura(renderer, &aura, AURA_RGB, alpha, AURA_THICKNESS);
	}

	DrawSprite(renderer, spritesheet, &bomberman->sprite, draw_pos);

	// Render the bomberman on the other side of the screen if he is outboud.
	if(draw_pos->x + (bomberman->sprite.w) > WIDTH){
		draw_pos->x =  - bomberman->sprite.w + (draw_pos->x + bomberman->sprite.w)% WIDTH;
		DrawSprite(renderer, spritesheet, &bomberman->sprite, draw_pos);
	}
	else if(draw_pos->x < 0){
		draw_pos->x =  WIDTH + draw_pos->x;
		DrawSprite(renderer, spritesheet, &bomberman->sprite, draw_pos);
	}
	if(draw_pos->y + (bomberman->sprite.h) > HEIGHT){
		draw_pos->y =  - bomberman->sprite.h + (draw_pos->y + bomberman->sprite.h)% HEIGHT;
		DrawSprite(renderer, spritesheet, &bomberman->sprite, draw_pos);
	}
	else if(draw_pos->y < 0){
		draw_pos->y =  HEIGHT + draw_pos->y;
		DrawSprite(renderer, spritesheet, &bomberman->sprite, draw_pos);
	}


}


int hitbox_collide(BOARD *board, BOMBERMAN *bomberman, float next_y, float next_x,
		int next_y_in_tab, int next_x_in_tab)
{
	int next_row, next_col;

	// We check the 3 closest cells in the direction of the bomberman.

	// Update the hithox to the next position.
	bomberman->hitbox.y = (int) (((int)next_y) - bomberman->hitbox.h/2);
	bomberman->hitbox.x = (int) (((int)next_x) - bomberman->hitbox.w/2);



	switch(bomberman->direction){
	case DOWN:
		next_row = get_next_val(next_y_in_tab + 1, board->l_size);
		coll.y = next_row * (HEIGHT/board->l_size);
		coll.x = next_x_in_tab * (WIDTH/board->c_size);

		// Check map wrapping
		if(bomberman->hitbox.y + bomberman->hitbox.h >= HEIGHT){
			bomberman->hitbox.y = 0;
		}

		if(board->grid[next_row][next_x_in_tab].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_col = get_next_val(next_x_in_tab - 1, board->c_size);
		coll.x = next_col * (WIDTH/board->c_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_col = get_next_val(next_x_in_tab + 1, board->c_size);
		coll.x = next_col * (WIDTH/board->c_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		break;
	case LEFT:
		next_col = get_next_val(next_x_in_tab - 1, board->c_size);
		coll.x = next_col * (WIDTH/board->c_size);
		coll.y = next_y_in_tab * (HEIGHT/board->l_size);

		// Check map wrapping
		if(bomberman->hitbox.x <= 0){
			bomberman->hitbox.x = WIDTH - bomberman->hitbox.w;
		}

		if(board->grid[next_y_in_tab][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_row = get_next_val(next_y_in_tab + 1, board->l_size);
		coll.y =  next_row * (HEIGHT/board->l_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_row = get_next_val(next_y_in_tab - 1, board->l_size);
		coll.y =  next_row * (HEIGHT/board->l_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		break;
	case RIGHT:
		next_col = get_next_val(next_x_in_tab + 1, board->c_size);
		coll.x = next_col * (WIDTH/board->c_size);
		coll.y = next_y_in_tab * (HEIGHT/board->l_size);

		// Check map wrapping
		if(bomberman->hitbox.x + bomberman->hitbox.w >= WIDTH){
			bomberman->hitbox.x = 0;
		}

		if(board->grid[next_y_in_tab][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_row = get_next_val(next_y_in_tab + 1, board->l_size);
		coll.y = next_row * (HEIGHT/board->l_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_row = get_next_val(next_y_in_tab - 1, board->l_size);
		coll.y = next_row * (HEIGHT/board->l_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		break;
	case UP:
		next_row = get_next_val(next_y_in_tab - 1, board->l_size);
		coll.y = next_row * (HEIGHT/board->l_size);
		coll.x = next_x_in_tab * (WIDTH/board->c_size);

		// Check map wrapping
		if(bomberman->hitbox.y <= 0){
			bomberman->hitbox.y = HEIGHT - bomberman->hitbox.h;
		}

		if(board->grid[next_row][next_x_in_tab].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_col = get_next_val(next_x_in_tab - 1, board->c_size);
		coll.x = next_col * (WIDTH/board->c_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		next_col = get_next_val(next_x_in_tab + 1, board->c_size);
		coll.x = next_col * (WIDTH/board->c_size);
		if(board->grid[next_row][next_col].type != GROUND &&
				RectsIntersect(&bomberman->hitbox, &coll)){
			return 1;
		}
		break;
	default: break;
	}
	return 0;
}




int can_go_over(BOARD *board, BOMBERMAN *bomberman, float next_y, float next_x,
		int next_y_in_tab, int next_x_in_tab)
{
	int x, y;
	x = from_pixel_to_grid_coord(board, bomberman->x, 1);
	y = from_pixel_to_grid_coord(board, bomberman->y, 0);

	coll.w = (WIDTH/board->c_size);
	coll.h = (HEIGHT/board->c_size);

	if(hitbox_collide(board, bomberman, next_y, next_x, next_y_in_tab, next_x_in_tab)){
		return 0;
	}

	// If the player is already on a bomb
	if(board->grid[y][x].bomb != NULL){
		// He can only move on this bomb or to a free cell.
		return (board->grid[next_y_in_tab][next_x_in_tab].bomb == board->grid[y][x].bomb) ||
				board->grid[next_y_in_tab][next_x_in_tab].bomb == NULL;
	} else {
		return board->grid[next_y_in_tab][next_x_in_tab].bomb == NULL;
	}
}

void update_position(BOARD *board, BOMBERMAN *bomberman)
{
	float next_y, next_x;
	int next_y_in_tab, next_x_in_tab;
	next_x = bomberman->x;
	next_y = bomberman->y;

	if(is_moving(bomberman)){
		switch(bomberman->direction){
		case DOWN:
			next_y = get_next_val(bomberman->y + bomberman->speed, HEIGHT);
			next_y_in_tab = from_pixel_to_grid_coord(board, next_y, 0);
			next_x_in_tab = from_pixel_to_grid_coord(board, bomberman->x, 1);

			if(can_go_over(board, bomberman, next_y, next_x, next_y_in_tab, next_x_in_tab)){
				board->grid[from_pixel_to_grid_coord(board, bomberman->y, 0)][next_x_in_tab].bomberman[bomberman->id] = NULL;
				bomberman->y = next_y;
				board->grid[next_y_in_tab][next_x_in_tab].bomberman[bomberman->id] = bomberman;
			}
			break;
		case LEFT:
			next_x = get_next_val(bomberman->x - bomberman->speed, WIDTH);
			next_x_in_tab = from_pixel_to_grid_coord(board, next_x, 1);
			next_y_in_tab = from_pixel_to_grid_coord(board, bomberman->y, 0);

			if(can_go_over(board, bomberman, next_y, next_x, next_y_in_tab, next_x_in_tab)){
				board->grid[next_y_in_tab][from_pixel_to_grid_coord(board, bomberman->x, 1)].bomberman[bomberman->id] = NULL;
				bomberman->x = next_x;
				board->grid[next_y_in_tab][next_x_in_tab].bomberman[bomberman->id] = bomberman;
			}
			break;
		case RIGHT:
			next_x = get_next_val(bomberman->x + bomberman->speed, WIDTH);
			next_x_in_tab = from_pixel_to_grid_coord(board, next_x, 1);
			next_y_in_tab = from_pixel_to_grid_coord(board, bomberman->y, 0);

			if(can_go_over(board, bomberman, next_y, next_x, next_y_in_tab, next_x_in_tab)){
				board->grid[next_y_in_tab][from_pixel_to_grid_coord(board, bomberman->x, 1)].bomberman[bomberman->id] = NULL;
				bomberman->x = next_x;
				board->grid[next_y_in_tab][next_x_in_tab].bomberman[bomberman->id] = bomberman;
			}
			break;
		case UP:
			next_y = get_next_val(bomberman->y - bomberman->speed, HEIGHT);
			next_y_in_tab = from_pixel_to_grid_coord(board, next_y, 0);
			next_x_in_tab = from_pixel_to_grid_coord(board, bomberman->x, 1);

			if(can_go_over(board, bomberman, next_y, next_x, next_y_in_tab, next_x_in_tab)){
				board->grid[from_pixel_to_grid_coord(board, bomberman->y, 0)][next_x_in_tab].bomberman[bomberman->id] = NULL;
				bomberman->y = next_y;
				board->grid[next_y_in_tab][next_x_in_tab].bomberman[bomberman->id] = bomberman;
			}
			break;
		default: break;
		}
		bomberman->hitbox.x = bomberman->x - bomberman->hitbox.w/2;
		bomberman->hitbox.y = bomberman->y - bomberman->hitbox.h/2;
	}
}

int from_pixel_to_grid_coord(BOARD *board, float pos, int fwidth)
{
	int ret;
	if(fwidth){
		ret = (int)(pos /(WIDTH/board->c_size));
		return ret;// < board->c_size ? ret :  board->c_size - 1;
	}
	else {
		ret = (int)(pos /(HEIGHT/board->l_size));
		return ret;// <  board->l_size ? ret :  board->l_size - 1;
	}
}

float get_next_val(float val, float size)
{
	if(val >= size){
		return 0;
	}
	else if(val < 0) {
		return size - 1;
	}
	return val;
}

BOOLEAN is_moving(BOMBERMAN *bomberman)
{
	return (bomberman->move_down || bomberman->move_left || bomberman->move_right || bomberman->move_up);
}

void update_bomberman_animation(BOMBERMAN *bomberman)
{
	UINT32 sprite_index;

	if(bomberman->is_dead){

		// Do not loop stop at the last frame.
		if(bomberman->sprite.x < 192 + (FRAME_PER_DEAD_ANIMATION - 1 )* bomberman->sprite.w ){
			sprite_index = (GameTicks() / DEATH_ANIMATION_SPEED) % FRAME_PER_DEAD_ANIMATION;
			bomberman->sprite.x = 192 + (sprite_index * bomberman->sprite.w);
		}
	}
	else if(is_moving(bomberman)){
		sprite_index = (GameTicks() / ANIMATION_SPEED) % FRAME_PER_WALK_ANIMATION;
		bomberman->sprite.x = (sprite_index * bomberman->sprite.w) + (bomberman->direction * (FRAME_PER_WALK_ANIMATION * bomberman->sprite.w));
	} else {
		bomberman->sprite.x = bomberman->direction * (FRAME_PER_WALK_ANIMATION * bomberman->sprite.w);
	}
}

BOMBERMAN* alloc_bomberman(void)
{
	BOMBERMAN *bomberman;
	bomberman = AllocatePool(NB_BOMBERMAN * sizeof(BOMBERMAN));
	return bomberman;
}

void reset_bomberman(BOMBERMAN *bomberman, BOARD *board)
{
	int i, cell_w, cell_h, x, y;

	cell_w = (WIDTH/board->c_size);
	cell_h = (HEIGHT/board->l_size);

	for(i = 0; i < NB_BOMBERMAN; i++){

		bomberman[i].id = i;
		if(i == 0){
			bomberman[i].x = cell_w + cell_w/2;
			bomberman[i].y = cell_h + cell_h/2;
		} else if(i == 1){
			bomberman[i].x = (board->c_size - 1) * cell_w - cell_w/2;
			bomberman[i].y = cell_h + cell_h/2;
		}
		else if(i == 2){
			bomberman[i].x = cell_w + cell_w/2;
			bomberman[i].y = (board->l_size - 1) * cell_h - cell_h/2;
		}
		else{
			bomberman[i].x = (board->c_size - 1) * cell_w - cell_w/2;
			bomberman[i].y = (board->l_size - 1) * cell_h - cell_h/2;
		}

		bomberman[i].is_dead = FALSE;
		bomberman[i].immortal = FALSE;
		bomberman[i].sprite.w = 16;
		bomberman[i].sprite.h = 24;
		bomberman[i].sprite.x = 0;
		bomberman[i].sprite.y = i*bomberman[i].sprite.h;
		bomberman[i].hitbox.w = 14;
		bomberman[i].hitbox.h = 10;
		bomberman[i].hitbox.x = bomberman[i].x - bomberman[i].hitbox.w/2;
		bomberman[i].hitbox.y = bomberman[i].y - bomberman[i].hitbox.h/2;

		bomberman[i].direction = 0;
		bomberman[i].bomb_left = 3;
		bomberman[i].bomb_power = 3;
		bomberman[i].move_down = bomberman[i].move_left = bomberman[i].move_right = bomberman[i].move_up = FALSE;
		bomberman[i].speed = SPEED;
		bomberman[i].x_goal = -1;
		bomberman[i].y_goal = -1;

		y = from_pixel_to_grid_coord(board, bomberman[i].y, 0);
		x = from_pixel_to_grid_coord(board, bomberman[i].x, 1);

		board->grid[y][x].bomberman[i] = &bomberman[i];
	}
}

void free_bomberman(BOMBERMAN *bomberman)
{
	FreePool(bomberman);
	bomberman = NULL;
}
