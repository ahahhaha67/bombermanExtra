#include "Game.h"

#include "bomb.h"
#include "bomberman.h"
#include "board.h"
#include "assets.h"
#include "graphic_param.h"
#include "bonus.h"

#define FRAME_PER_WALK_ANIMATION 3
#define NB_FRAME 5
#define ANIMATION_SPEED 350

#define TIMER 150
#define TIMER_EXPLOSION 20

BOMB *init_bomb(int x, int y, int power, int *bomberman_bomb_left)
{
	BOMB *bomb;
	bomb = AllocatePool(sizeof(*bomb));
	if (bomb == NULL) {
		return NULL;
	}
	bomb->x = x;
	bomb->y = y;
	bomb->bomberman_bomb_left = bomberman_bomb_left;
	bomb->has_explode = FALSE;
	bomb->timer = TIMER;
	bomb->power = power;
	bomb->sprite.x = 0;
	bomb->sprite.y = 96;
	bomb->sprite.w = 16;
	bomb->sprite.h = 17;
	bomb->up = bomb->down = bomb->right = bomb->left = 0;
	(*bomb->bomberman_bomb_left)--;
	return bomb;
}

void update_bomb_idle_animation(BOMB *bomb)
{
	UINT32 sprite = (GameTicks() / ANIMATION_SPEED) % FRAME_PER_WALK_ANIMATION;
	bomb->sprite.x = (sprite * bomb->sprite.w);
}


void update_bomb(BOARD *board, BOMB *bomb)
{
	if(!bomb->has_explode){
		update_bomb_idle_animation(bomb);
	} else {
		update_damages(board, bomb);
	}
	bomb->timer --;
}

BOOLEAN render_bomb(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
		DIRECTION direction, void *extra_parameters)
{
	GRAPHIC_PARAM *g_param = (GRAPHIC_PARAM *)(extra_parameters);

	// The center point where the texture will be rotated.
	POINT center = {g_param->assets->explosion.w/2, g_param->assets->explosion.h/2};
	SPRITE_FLIP flip = FlipNone; // the flip of the texture.

	int angle;
	int current_frame;
	BOOLEAN needRenderEx = FALSE;

	current_frame = (bomb->timer - 1) / (TIMER_EXPLOSION / NB_FRAME);

	angle = 0;
	g_param->draw_pos->y = current_y * (HEIGHT/board->l_size);
	g_param->draw_pos->x = current_x * (WIDTH/board->c_size);

	g_param->assets->explosion.x = 175 + ((NB_FRAME - current_frame - 1) * g_param->assets->explosion.w);
	g_param->assets->explosion.y = 115;

	// Top
	// Render here pour les bouts.
	switch(direction){
	case UP:
		if(counter_pos > bomb->up){
			return FALSE;
		}
		else if(counter_pos == bomb->up){
			needRenderEx = TRUE;
		}
		break;
	case LEFT:
		if(counter_pos > bomb->left){
			return FALSE;
		}
		else if(counter_pos == bomb->left){
			needRenderEx = TRUE;
		}
		angle = 90;
		center.x = g_param->assets->explosion.w;
		center.y = g_param->assets->explosion.h;
		flip = FlipVertical;
		break;
	case RIGHT:
		if(counter_pos > bomb->right){
			return FALSE;
		}
		else if(counter_pos == bomb->right){
			needRenderEx = TRUE;
		}
		angle = 90;
		center.x = g_param->assets->explosion.w/2;
		center.y = g_param->assets->explosion.h/2;
		break;
	case DOWN:
		if(counter_pos > bomb->down){
			return FALSE;
		}
		else if(counter_pos == bomb->down){
			needRenderEx = TRUE;
		}
		flip = FlipVertical;
		break;
	case CENTER:
		g_param->assets->explosion.y = 131;
		break;
	default: break;
	}

	// Max power or on a bomb.
	if(counter_pos == bomb->power || (direction != CENTER && board->grid[current_y][current_x].bomb != NULL)){
		needRenderEx = TRUE;
	}

	if(needRenderEx){
		g_param->assets->explosion.y = 99;
		DrawSpriteEx(g_param->renderer, g_param->assets->spritesheet, &g_param->assets->explosion , g_param->draw_pos,
				angle, &center, flip);
		return FALSE;
	} else {
		DrawSpriteEx(g_param->renderer, g_param->assets->spritesheet, &g_param->assets->explosion , g_param->draw_pos,
				angle, &center, flip);
	}

	return TRUE;
}


void render_bombs(GRAPHIC_PARAM *g_param, BOARD *board)
{
	int i, j;

	BOMB *bomb;
	for (i = 0; i < board->l_size; i++){
		g_param->draw_pos->y = i * (HEIGHT/board->l_size);
		for (j = 0; j < board->c_size; j++){
			g_param->draw_pos->x = j * (WIDTH/board->c_size);
			bomb = board->grid[i][j].bomb;
			// If there is a bomb on the cell.
			if(bomb != NULL){
				if(bomb->has_explode){
					function_around_bomb(board, bomb, (void*)g_param, (*render_bomb));
				}
				else {
					DrawSprite(g_param->renderer, g_param->assets->spritesheet, &bomb->sprite, g_param->draw_pos);
				}
			}
		}
	}
}



int can_drop_bomb(BOARD *board, BOMBERMAN *bomberman)
{
	int x, y;
	x = from_pixel_to_grid_coord(board, bomberman->x, 1);
	y = from_pixel_to_grid_coord(board, bomberman->y, 0);

	return (bomberman->bomb_left > 0 && board->grid[y][x].bomb == NULL);
}

static void drop_bomb_with_power(BOARD *board, BOMBERMAN *bomberman, int power)
{
	int x, y;

	x = from_pixel_to_grid_coord(board, bomberman->x, 1);
	y = from_pixel_to_grid_coord(board, bomberman->y, 0);

	board->grid[y][x].bomb = init_bomb(x, y, power, &bomberman->bomb_left);
}

void drop_bomb(BOARD *board, BOMBERMAN *bomberman)
{
	drop_bomb_with_power(board, bomberman, bomberman->bomb_power);
}

void drop_super_bomb(BOARD *board, BOMBERMAN *bomberman)
{
	// Use the same maximum radius as the fire power-ups.
	drop_bomb_with_power(board, bomberman, (board->c_size / 2) - 1);
}

void free_bomb(BOARD *board, BOMB *bomb)
{
	board->grid[bomb->y][bomb->x].bomb = NULL;
	FreePool(bomb);
}

/**
 * Return false if the calling function (function_around_bomb) should stop in the current direction.
 */
BOOLEAN explode_cell(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
		DIRECTION direction, void *extra_parameters)
{
	BOMB *possible_bomb = board->grid[current_y][current_x].bomb;
	ASSETS *assets = (ASSETS *)(extra_parameters);

	// Increase the size of the explosion for all directions.
	switch(direction){
	case UP: if(counter_pos > bomb->up) bomb->up = counter_pos; break;
	case DOWN: if(counter_pos > bomb->down) bomb->down = counter_pos; break;
	case RIGHT: if(counter_pos > bomb->right) bomb->right = counter_pos; break;
	case LEFT: if(counter_pos > bomb->left) bomb->left = counter_pos; break;
	default: break;
	}

	// Remove the bonus if it has one on this cell.
	if(board->grid[current_y][current_x].bonus != NULL){
		FreePool(board->grid[current_y][current_x].bonus);
		board->scenery_dirty = TRUE;
		board->grid[current_y][current_x].bonus = NULL;
	}

	// If the explosion is not on the center (first iteration the bomb blow on the center).
	// And we are on a bomb we stop.
	if(direction != CENTER && possible_bomb != NULL ){
		// Explode if it hadn't.
		if(!possible_bomb->has_explode){
			explode_around(board, possible_bomb, assets);
		}
		// And stop in that direction.
		return FALSE;
	}

	// Hit non ground type.
	if(board->grid[current_y][current_x].type != GROUND){
		if(board->grid[current_y][current_x].type == WALL_BREAKABLE){
			board->grid[current_y][current_x].type = GROUND;
			board->scenery_dirty = TRUE;

			// Randomly pop a bonus (1/8).
			if(GameRandom()%8 == 0){
				spawn_bonus(board, assets, current_y, current_x);
			}
		} else{ // Reduce the explosion size if it stop on a non breakable wall.
			switch(direction){
			case UP: bomb->up--;break;
			case DOWN:bomb->down--;	break;
			case RIGHT: bomb->right--; break;
			case LEFT: bomb->left--; break;
			default: break;
			}
		}
		return FALSE;
	}

	return TRUE;
}


void explode_around(BOARD *board, BOMB *bomb, ASSETS *assets)
{
	bomb->has_explode = TRUE;
	bomb->timer = TIMER_EXPLOSION;
	(*bomb->bomberman_bomb_left)++;

	function_around_bomb(board, bomb, (void*)assets, (*explode_cell));
}

BOOLEAN handle_damages(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
		DIRECTION direction, void *extra_parameters)
{
	int i;

	// Stop if it is too far.
	switch(direction){
	case UP: if(counter_pos > bomb->up) return FALSE; break;
	case DOWN: if(counter_pos > bomb->down) return FALSE; break;
	case RIGHT: if(counter_pos > bomb->right) return FALSE; break;
	case LEFT: if(counter_pos > bomb->left) return FALSE;	break;
	default: break;
	}

	// Kill any bomberman on the cell.
	for(i = 0; i < NB_BOMBERMAN; i++){
		if(board->grid[current_y][current_x].bomberman[i] != NULL){
			if(!board->grid[current_y][current_x].bomberman[i]->is_dead){
				board->grid[current_y][current_x].bomberman[i]->is_dead = TRUE;
				board->grid[current_y][current_x].bomberman[i]->direction = DOWN;
				board->grid[current_y][current_x].bomberman[i]->move_down =
						board->grid[current_y][current_x].bomberman[i]->move_left =
								board->grid[current_y][current_x].bomberman[i]->move_right =
										board->grid[current_y][current_x].bomberman[i]->move_up = FALSE;
			}
		}
	}

	return TRUE;
}

void update_damages(BOARD *board, BOMB *bomb)
{
	function_around_bomb(board, bomb, NULL, (*handle_damages));
}


void function_around_bomb(BOARD *board, BOMB *bomb, void *parameters,
		BOOLEAN (*function)(BOARD *board, BOMB *bomb, int current_y, int current_x, int counter_pos,
				DIRECTION direction, void *extra_parameters))
{
	int x, y, counter_pos;

	counter_pos = 0;
	// Center
	(*function)(board, bomb, bomb->y, bomb->x, counter_pos, CENTER, parameters);

	// Top
	counter_pos = 1;
	for(y = bomb->y - 1; counter_pos <= bomb->power; y--){
		y = (y < 0) ? (board->l_size - 1) : y;
		// Call the special function here that require to go in the 4 directions of the bomb such as:
		// render bomb, explode_around and handle_damages.
		// If the function should stop in that direction.
		if(! (*function)(board, bomb, y, bomb->x, counter_pos, UP, parameters)){
			break;
		}
		counter_pos++;
	}

	// Bottom
	counter_pos = 1;
	for(y = bomb->y + 1; counter_pos <= bomb->power; y++){
		y = (y == board->l_size) ? 0 : y;
		if(! (*function)(board, bomb, y, bomb->x, counter_pos, DOWN, parameters)){
			break;
		}
		counter_pos++;
	}

	// Left
	counter_pos = 1;
	for(x = bomb->x - 1; counter_pos <= bomb->power; x--){
		x = (x < 0) ? (board->c_size - 1): x;
		if(! (*function)(board, bomb, bomb->y, x, counter_pos, LEFT, parameters)){
			break;
		}
		counter_pos++;
	}

	// Right
	counter_pos = 1;
	for(x = bomb->x + 1; counter_pos <= bomb->power; x++){
		x = (x == board->c_size) ? 0 : x;
		if(! (*function)(board, bomb, bomb->y, x, counter_pos, RIGHT, parameters)){
			break;
		}
		counter_pos++;
	}
}
