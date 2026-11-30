#include "Game.h"

#include "board.h"
#include "bomberman.h"
#include "assets.h"
#include "bomb.h"
#include "ai.h"
#include "bonus.h"
#include "graphic_param.h"
#include "Audio.h"

static int iteration_rows[BOARD_SIZE][BOARD_SIZE];
static DIRECTION direction_rows[BOARD_SIZE][BOARD_SIZE];
static int *grid_iteration[BOARD_SIZE];
static DIRECTION *grid_direction[BOARD_SIZE];

static void clear_board(BOARD *board)
{
	for (int y = 0; y < board->l_size; y++) {
		for (int x = 0; x < board->c_size; x++) {
			CELL *cell = &board->grid[y][x];
			if (cell->bomb != NULL) {
				free_bomb(board, cell->bomb);
			}
			if (cell->bonus != NULL) {
				FreePool(cell->bonus);
			}
		}
	}
	ZeroMem(board->grid, sizeof(board->grid));
	board->scenery_dirty = TRUE;
}

void free_board(BOARD *board)
{
	clear_board(board);
	FreePool(board);
}

BOARD *alloc_board(void)
{
	BOARD *board = AllocateZeroPool(sizeof(*board));
	if (board == NULL) {
		return NULL;
	}
	board->l_size = board->c_size = BOARD_SIZE;
	for (int i = 0; i < BOARD_SIZE; i++) {
		grid_iteration[i] = iteration_rows[i];
		grid_direction[i] = direction_rows[i];
	}
	return board;
}

void reset_board(BOARD *board)
{
	int i, j, spawn_x, spawn_y, offset;

	clear_board(board);

	for (i = 0; i < board->l_size; i++){
		for (j = 0; j < board->c_size; j++){
			if(i == 0 || j == 0 || i == (board->l_size - 1) || j == (board->c_size - 1) ){
				board->grid[i][j].type = WALL;
			}
		}
	}
	board->grid[board->l_size/2][0].type = GROUND;
	board->grid[board->l_size/2][board->c_size - 1].type = GROUND;
	board->grid[0][board->c_size/2].type = GROUND;
	board->grid[board->l_size - 1][board->c_size/2].type = GROUND;

	offset = 3;

	for (i = 0; i < 150; i++){
		do{
			spawn_x =   1 + GameRandom()%(board->c_size - 2);
			spawn_y = 1 + GameRandom()%(board->l_size - 2);
		}
		while((spawn_x <= 3 && spawn_y <= 3) || (spawn_x <= 3 && board->l_size - spawn_y <= offset) ||
				(spawn_y <= 3 && board->c_size - spawn_x <= offset) || (board->c_size - spawn_x <= offset &&
						board->l_size - spawn_y <= offset));
		board->grid[spawn_y][spawn_x].type = WALL_BREAKABLE;
	}

}

void update_cell(BOARD *board, GRAPHIC_PARAM *g_param, int y, int x)
{
	CELL *cell;
	cell = &board->grid[y][x];

	if(cell->bomb != NULL){
		update_bomb(board, cell->bomb);
		if(cell->bomb->timer <= 0){
			if(!cell->bomb->has_explode){
				AudioPlayEffect(ExplosionSound);
				explode_around(board, cell->bomb, g_param->assets);
			} else {
				free_bomb(board, cell->bomb);
			}
		}
	}
}

BOOLEAN update_board(GRAPHIC_PARAM *g_param, BOARD *board, BOMBERMAN *bomberman)
{
	int i, j, status;
	status = 0;

	for(i = 0; i < NB_BOMBERMAN; i++){
		if(bomberman[i].shield_frames != 0){
			--bomberman[i].shield_frames;
		}
	}
	update_bomberman(board, bomberman);

	for(i = 1; i < NB_BOMBERMAN; i++){
		if(!(bomberman + i)->is_dead){
			update_ai_bomberman(board, (bomberman + i), grid_iteration, grid_direction);
			status ++;
		}
		update_bomberman(board, (bomberman + i));
	}

	status += !bomberman->is_dead;

	for (i = 0; i < board->l_size; i++){
		for (j = 0; j < board->c_size; j++){
			update_cell(board, g_param, i, j);
		}
	}

	if(status <= 1){
		return TRUE;
	} else {
		return FALSE;
	}
}

void display_board(GRAPHIC_PARAM *g_param, BOARD *board, BOMBERMAN *bomberman)
{
	int i;
	g_param->draw_pos->w = WIDTH/board->c_size;
	g_param->draw_pos->h = HEIGHT/board->l_size;

	RENDERER *renderer = g_param->renderer;
	if (board->scenery_dirty) {
		renderer->target = renderer->scenery;
		ZeroMem(renderer->scenery, WIDTH * HEIGHT * sizeof(*renderer->scenery));
		display_scenery(g_param, board);
		board->scenery_dirty = FALSE;
	}
	renderer->target = renderer->frame;
	CopyMem(renderer->frame, renderer->scenery, WIDTH * HEIGHT * sizeof(*renderer->frame));
	for(i = 0; i < NB_BOMBERMAN; i++){
		render_bomberman(g_param->renderer, &bomberman[i], g_param->assets->spritesheet, g_param->draw_pos);
	}
	render_bombs(g_param, board);
}

static void draw_centered(RENDERER *renderer, CONST TEXTURE *text, int y)
{
	RECT pos = { (WIDTH - text->w) / 2, y, text->w, text->h };
	DrawSprite(renderer, text, NULL, &pos);
}

void display_status(GRAPHIC_PARAM *g_param, BOOLEAN paused, BOOLEAN game_over)
{
	if (game_over) {
		draw_centered(g_param->renderer, &GameOver, HEIGHT / 2 - GameOver.h / 2);
		draw_centered(g_param->renderer, &PressEscape, HEIGHT / 2 + GameOver.h);
	} else if (paused) {
		draw_centered(g_param->renderer, &GamePaused, HEIGHT / 2 - GamePaused.h / 2);
	}
}

void display_scenery(GRAPHIC_PARAM *g_param, BOARD *board)
{
	int i, j;

	for (i = 0; i < board->l_size; i++){
		g_param->draw_pos->y = i * (HEIGHT/board->l_size);
		for (j = 0; j < board->c_size; j++){
			g_param->draw_pos->x = j * (WIDTH/board->c_size);

			BONUS *bonus = board->grid[i][j].bonus;
			if(bonus != NULL && bonus->type < SHIELD){
				DrawSprite(g_param->renderer, g_param->assets->spritesheet, &bonus->sprite,
						g_param->draw_pos);
			}
			else if(board->grid[i][j].type == GROUND){
				DrawSprite(g_param->renderer, g_param->assets->spritesheet,
						&g_param->assets->ground, g_param->draw_pos);
			} else if(board->grid[i][j].type == WALL){
				DrawSprite(g_param->renderer, g_param->assets->spritesheet,
						&g_param->assets->wall, g_param->draw_pos);
			}
			else if(board->grid[i][j].type == WALL_BREAKABLE){
				DrawSprite(g_param->renderer, g_param->assets->spritesheet
						, &g_param->assets->wall_breakable, g_param->draw_pos);
			}

			if(bonus != NULL && bonus->type >= SHIELD){
				static CONST CHAR8 labels[] = {'S', 'K', 'R'};
				static CONST UINT32 colors[] = {0xFFC050, 0x79E3AD, 0xDB9DFF};
				int badge = bonus->type - SHIELD;
				DrawBonusBadge(g_param->renderer, g_param->draw_pos->x + 6,
						g_param->draw_pos->y + 6, labels[badge], colors[badge]);
			}

		}
	}
}


static void draw_counter(RENDERER *renderer, int x, CONST CHAR8 *label, unsigned value)
{
	CHAR8 digits[4];
	int start = sizeof(digits) - 1;
	digits[start] = '\0';
	do {
		digits[--start] = (CHAR8)('0' + value % 10);
		value /= 10;
	} while(value != 0 && start > 0);
	DrawHudText(renderer, x, HEIGHT + 2, label, 0xBBC9DA);
	while(*label != '\0'){
		x += 12;
		++label;
	}
	DrawHudText(renderer, x, HEIGHT + 2, digits + start, 0xFFFFFF);
}

void display_player_hud(RENDERER *renderer, CONST BOMBERMAN *players)
{
	CONST BOMBERMAN *player = &players[0];
	CONST RECT panel = {0, HEIGHT, WIDTH, HUD_HEIGHT};
	unsigned bots_alive = 0;
	for(int i = 1; i < NB_BOMBERMAN; ++i){
		bots_alive += !players[i].is_dead;
	}

	unsigned speed = (unsigned)(player->speed * 10.0f + 0.5f);
	CONST CHAR8 speed_text[] = {(CHAR8)('0' + speed / 10), '.', (CHAR8)('0' + speed % 10), '\0'};
	DrawPanel(renderer, &panel, 0x191C29);
	draw_counter(renderer, 6, "BOMBS ", player->bomb_left);
	draw_counter(renderer, 122, "RANGE ", player->bomb_power);
	DrawHudText(renderer, 226, HEIGHT + 2, "SPEED ", 0xBBC9DA);
	DrawHudText(renderer, 298, HEIGHT + 2, speed_text, 0xFFFFFF);
	draw_counter(renderer, 356, "BOTS ", bots_alive);

	DrawHudText(renderer, 6, HEIGHT + 17, "GOD", player->immortal ? 0x69D9FF : 0x8495A8);
	DrawHudText(renderer, 90, HEIGHT + 17, "SHIELD", player->shield ? 0xFFC050 : 0x8495A8);
	DrawHudText(renderer, 198, HEIGHT + 17, "KICK", player->kick ? 0x79E3AD : 0x8495A8);
	DrawHudText(renderer, 282, HEIGHT + 17, "REMOTE", player->remote_control ? 0xDB9DFF : 0x8495A8);
	if(player->remote_control){
		DrawHudText(renderer, 390, HEIGHT + 17, "X R", 0xDB9DFF);
	}
}
