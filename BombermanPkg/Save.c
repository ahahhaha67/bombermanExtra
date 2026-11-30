#include "Save.h"

#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#include "bomb.h"
#include "bonus.h"

#define SAVE_SIGNATURE SIGNATURE_32('B', 'M', 'S', 'V')
#define SAVE_VERSION 2
#define MIN_SAVE_VERSION 1
#define EXPLODED_FLAG BIT0
#define REMOTE_BOMB_FLAG BIT1
#define SAVE_ATTRIBUTES (EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS)

#define MOVE_DOWN_FLAG BIT0
#define MOVE_LEFT_FLAG BIT1
#define MOVE_RIGHT_FLAG BIT2
#define MOVE_UP_FLAG BIT3
#define DEAD_FLAG BIT4
#define IMMORTAL_FLAG BIT5
#define SHIELD_FLAG BIT6
#define KICK_FLAG BIT7
#define REMOTE_CONTROL_FLAG BIT0

static EFI_GUID save_guid = { 0xd7f00e87, 0xb454, 0x40b4, { 0xab, 0x0f, 0x55, 0xcf, 0xec, 0x06, 0x12, 0x57 } };
static CHAR16 save_name[] = L"BombermanRound";

typedef struct {
  UINT8 owner, power, timer, flags, up, down, left, right, sprite_x;
} SAVED_BOMB;

typedef struct {
  UINT8 type, bonus;
  SAVED_BOMB bomb;
} SAVED_CELL;

typedef struct {
  float x, y, speed;
  INT32 bomb_left;
  INT16 x_goal, y_goal;
  UINT16 sprite_x;
  UINT8 bomb_power, direction, flags, abilities, shield_frames;
} SAVED_PLAYER;

typedef struct {
  UINT32 signature, checksum;
  UINT16 version, board_size;
  UINT32 elapsed_frames, random_state, move_until;
  INT8 move_direction;
  UINT8 music_track, paused, game_over, ground_x, wall_x;
  SAVED_PLAYER players[NB_BOMBERMAN];
  SAVED_CELL cells[BOARD_SIZE][BOARD_SIZE];
} SAVED_ROUND;

STATIC_ASSERT(sizeof(float) == sizeof(UINT32), "Save format needs 32-bit floats");
STATIC_ASSERT(sizeof(SAVED_PLAYER) == 28, "Save layout must support version 1");
STATIC_ASSERT(sizeof(SAVED_ROUND) < 8192, "Save must fit in one OVMF variable");

static BOOLEAN ValidRound(CONST SAVED_ROUND *save)
{
  if (save->signature != SAVE_SIGNATURE || (save->version < MIN_SAVE_VERSION || save->version > SAVE_VERSION) ||
      save->board_size != BOARD_SIZE || save->random_state == 0 ||
      save->move_direction < NONE || save->move_direction > UP ||
      save->music_track > 1 || save->paused > 1 || save->game_over > 1 ||
      save->ground_x < 68 || save->ground_x > 119 || (save->ground_x - 68) % 17 != 0 ||
      save->wall_x < 17 || save->wall_x > 51 || (save->wall_x - 17) % 17 != 0) {
    return FALSE;
  }

  for (UINTN i = 0; i < NB_BOMBERMAN; ++i) {
    CONST SAVED_PLAYER *p = &save->players[i];
    if (!(p->x >= 0 && p->x < WIDTH && p->y >= 0 && p->y < HEIGHT &&
          p->speed >= 1.0f && p->speed <= 3.0f) ||
        p->x_goal < -1 || p->x_goal >= WIDTH || p->y_goal < -1 || p->y_goal >= HEIGHT ||
        p->direction > UP ||
        (save->version == 1 && (p->flags & (SHIELD_FLAG | KICK_FLAG)) != 0) ||
        (save->version >= 2 && ((p->abilities & ~REMOTE_CONTROL_FLAG) != 0 ||
                               p->shield_frames > BOMB_EXPLOSION_FRAMES)) ||
        p->bomb_left < 0 || p->bomb_left > BOARD_SIZE * BOARD_SIZE + 3 ||
        p->bomb_power == 0 || p->bomb_power > BOMB_MAX_POWER(BOARD_SIZE) ||
        p->sprite_x > 240 || p->sprite_x % 16 != 0) {
      return FALSE;
    }
  }

  for (int y = 0; y < BOARD_SIZE; ++y) {
    for (int x = 0; x < BOARD_SIZE; ++x) {
      CONST SAVED_CELL *cell = &save->cells[y][x];
      CONST SAVED_BOMB *bomb = &cell->bomb;
      if (cell->type > WALL_BREAKABLE || cell->bonus > (save->version >= 2 ? REMOTE : MALUS) + 1 || bomb->owner > NB_BOMBERMAN) {
        return FALSE;
      }
      if (bomb->owner != 0 &&
          (bomb->flags > (save->version >= 2 ? REMOTE_BOMB_FLAG : EXPLODED_FLAG) || bomb->timer == 0 ||
           bomb->timer > ((bomb->flags & EXPLODED_FLAG) ? BOMB_EXPLOSION_FRAMES : BOMB_FUSE_FRAMES) ||
           bomb->power == 0 || bomb->power > BOMB_MAX_POWER(BOARD_SIZE) ||
           bomb->up > bomb->power || bomb->down > bomb->power ||
           bomb->left > bomb->power || bomb->right > bomb->power ||
           bomb->sprite_x > 32 || bomb->sprite_x % 16 != 0)) {
        return FALSE;
      }
    }
  }
  return TRUE;
}

static VOID CapturePlayer(SAVED_PLAYER *save, CONST BOMBERMAN *player)
{
  save->x = player->x;
  save->y = player->y;
  save->speed = player->speed;
  save->bomb_left = player->bomb_left;
  save->x_goal = (INT16)player->x_goal;
  save->y_goal = (INT16)player->y_goal;
  save->sprite_x = (UINT16)player->sprite.x;
  save->bomb_power = (UINT8)player->bomb_power;
  save->direction = (UINT8)player->direction;
  save->flags = (UINT8)((player->move_down ? MOVE_DOWN_FLAG : 0) |
                        (player->move_left ? MOVE_LEFT_FLAG : 0) |
                        (player->move_right ? MOVE_RIGHT_FLAG : 0) |
                        (player->move_up ? MOVE_UP_FLAG : 0) |
                        (player->is_dead ? DEAD_FLAG : 0) |
                        (player->immortal ? IMMORTAL_FLAG : 0) |
                        (player->shield ? SHIELD_FLAG : 0) |
                        (player->kick ? KICK_FLAG : 0));
  save->abilities = player->remote_control ? REMOTE_CONTROL_FLAG : 0;
  save->shield_frames = player->shield_frames;
}

static BOOLEAN CaptureCells(SAVED_ROUND *save, CONST BOARD *board, CONST BOMBERMAN *players)
{
  for (int y = 0; y < BOARD_SIZE; ++y) {
    for (int x = 0; x < BOARD_SIZE; ++x) {
      CONST CELL *cell = &board->grid[y][x];
      SAVED_CELL *saved = &save->cells[y][x];
      saved->type = (UINT8)cell->type;
      if (cell->bonus != NULL) {
        saved->bonus = (UINT8)(cell->bonus->type + 1);
      }
      CONST BOMB *bomb = cell->bomb;
      if (bomb == NULL) {
        continue;
      }

      UINTN owner = 0;
      while (owner < NB_BOMBERMAN && bomb->bomberman_bomb_left != &players[owner].bomb_left) {
        ++owner;
      }
      if (owner == NB_BOMBERMAN) {
        return FALSE;
      }
      saved->bomb = (SAVED_BOMB){
        .owner = (UINT8)(owner + 1),
        .power = (UINT8)bomb->power,
        .timer = (UINT8)bomb->timer,
        .flags = (bomb->has_explode ? EXPLODED_FLAG : 0) | (bomb->remote ? REMOTE_BOMB_FLAG : 0),
        .up = (UINT8)bomb->up,
        .down = (UINT8)bomb->down,
        .left = (UINT8)bomb->left,
        .right = (UINT8)bomb->right,
        .sprite_x = (UINT8)bomb->sprite.x,
      };
    }
  }
  return TRUE;
}

EFI_STATUS SaveRound(CONST BOARD *board, CONST BOMBERMAN *players, CONST ASSETS *assets,
                     CONST ROUND_STATE *round)
{
  if (board->l_size != BOARD_SIZE || board->c_size != BOARD_SIZE) {
    return EFI_UNSUPPORTED;
  }
  SAVED_ROUND *save = AllocateZeroPool(sizeof(*save));
  if (save == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  save->signature = SAVE_SIGNATURE;
  save->version = SAVE_VERSION;
  save->board_size = BOARD_SIZE;
  save->elapsed_frames = round->elapsed_frames;
  save->random_state = round->random_state;
  save->move_until = round->move_until;
  save->move_direction = (INT8)round->move_direction;
  save->music_track = round->music_track;
  save->paused = round->paused;
  save->game_over = round->game_over;
  save->ground_x = (UINT8)assets->ground.x;
  save->wall_x = (UINT8)assets->wall_breakable.x;
  for (UINTN i = 0; i < NB_BOMBERMAN; ++i) {
    CapturePlayer(&save->players[i], &players[i]);
  }

  EFI_STATUS status = EFI_COMPROMISED_DATA;
  if (CaptureCells(save, board, players) && ValidRound(save)) {
    UINT32 checksum;
    status = gBS->CalculateCrc32(save, sizeof(*save), &checksum);
    if (!EFI_ERROR(status)) {
      save->checksum = checksum;
      status = gRT->SetVariable(save_name, &save_guid, SAVE_ATTRIBUTES, sizeof(*save), save);
    }
  }
  FreePool(save);
  return status;
}

static EFI_STATUS ReadRound(SAVED_ROUND *save)
{
  UINTN size = sizeof(*save);
  EFI_STATUS status = gRT->GetVariable(save_name, &save_guid, NULL, &size, save);
  if (EFI_ERROR(status)) {
    return status;
  }
  if (size != sizeof(*save)) {
    return EFI_COMPROMISED_DATA;
  }

  UINT32 expected = save->checksum;
  UINT32 checksum;
  save->checksum = 0;
  status = gBS->CalculateCrc32(save, sizeof(*save), &checksum);
  if (EFI_ERROR(status)) {
    return status;
  }
  if (checksum != expected || !ValidRound(save)) {
    return EFI_COMPROMISED_DATA;
  }
  return EFI_SUCCESS;
}

static VOID RestorePlayers(CONST SAVED_ROUND *save, BOARD *board, BOMBERMAN *players)
{
  reset_bomberman(players, board);
  for (UINTN i = 0; i < NB_BOMBERMAN; ++i) {
    CONST SAVED_PLAYER *saved = &save->players[i];
    BOMBERMAN *player = &players[i];
    int x = from_pixel_to_grid_coord(board, player->x, 1);
    int y = from_pixel_to_grid_coord(board, player->y, 0);
    board->grid[y][x].bomberman[i] = NULL;

    player->x = saved->x;
    player->y = saved->y;
    player->speed = saved->speed;
    player->bomb_left = saved->bomb_left;
    player->bomb_power = saved->bomb_power;
    player->x_goal = saved->x_goal;
    player->y_goal = saved->y_goal;
    player->direction = (DIRECTION)saved->direction;
    player->move_down = (saved->flags & MOVE_DOWN_FLAG) != 0;
    player->move_left = (saved->flags & MOVE_LEFT_FLAG) != 0;
    player->move_right = (saved->flags & MOVE_RIGHT_FLAG) != 0;
    player->move_up = (saved->flags & MOVE_UP_FLAG) != 0;
    player->is_dead = (saved->flags & DEAD_FLAG) != 0;
    player->immortal = i == 0 && (saved->flags & IMMORTAL_FLAG) != 0;
    if (save->version >= 2) {
      player->shield = (saved->flags & SHIELD_FLAG) != 0;
      player->kick = (saved->flags & KICK_FLAG) != 0;
      player->remote_control = (saved->abilities & REMOTE_CONTROL_FLAG) != 0;
      player->shield_frames = saved->shield_frames;
    }
    player->sprite.x = saved->sprite_x;
    player->hitbox.x = (int)(player->x - player->hitbox.w / 2);
    player->hitbox.y = (int)(player->y - player->hitbox.h / 2);

    x = from_pixel_to_grid_coord(board, player->x, 1);
    y = from_pixel_to_grid_coord(board, player->y, 0);
    board->grid[y][x].bomberman[i] = player;
  }
}

static EFI_STATUS RestoreCells(CONST SAVED_ROUND *save, BOARD *board, BOMBERMAN *players,
                               CONST ASSETS *assets)
{
  for (int y = 0; y < BOARD_SIZE; ++y) {
    for (int x = 0; x < BOARD_SIZE; ++x) {
      CONST SAVED_CELL *saved = &save->cells[y][x];
      CELL *cell = &board->grid[y][x];
      cell->type = (CELL_TYPE)saved->type;
      if (saved->bonus != 0) {
        cell->bonus = AllocatePool(sizeof(*cell->bonus));
        if (cell->bonus == NULL) {
          return EFI_OUT_OF_RESOURCES;
        }
        init_bonus(cell->bonus, assets, (BONUS_TYPE)(saved->bonus - 1));
      }

      CONST SAVED_BOMB *data = &saved->bomb;
      if (data->owner != 0) {
        BOMBERMAN *owner = &players[data->owner - 1];
        BOMB *bomb = init_bomb(x, y, data->power, &owner->bomb_left);
        if (bomb == NULL) {
          return EFI_OUT_OF_RESOURCES;
        }
        ++owner->bomb_left;
        bomb->timer = data->timer;
        bomb->has_explode = (data->flags & EXPLODED_FLAG) != 0;
        bomb->remote = (data->flags & REMOTE_BOMB_FLAG) != 0;
        bomb->up = data->up;
        bomb->down = data->down;
        bomb->left = data->left;
        bomb->right = data->right;
        bomb->sprite.x = data->sprite_x;
        cell->bomb = bomb;
      }
    }
  }
  return EFI_SUCCESS;
}

EFI_STATUS LoadRound(BOARD **board, BOMBERMAN **players, ASSETS *assets, ROUND_STATE *round)
{
  SAVED_ROUND *save = AllocatePool(sizeof(*save));
  if (save == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  BOARD *restored_board = NULL;
  BOMBERMAN *restored_players = NULL;
  EFI_STATUS status = ReadRound(save);
  if (EFI_ERROR(status)) {
    goto failed;
  }

  restored_board = alloc_board();
  restored_players = alloc_bomberman();
  if (restored_board == NULL || restored_players == NULL) {
    status = EFI_OUT_OF_RESOURCES;
    goto failed;
  }
  RestorePlayers(save, restored_board, restored_players);
  status = RestoreCells(save, restored_board, restored_players, assets);
  if (EFI_ERROR(status)) {
    goto failed;
  }

  free_board(*board);
  free_bomberman(*players);
  restored_board->scenery_dirty = TRUE;
  *board = restored_board;
  *players = restored_players;
  assets->ground.x = save->ground_x;
  assets->wall_breakable.x = save->wall_x;
  *round = (ROUND_STATE){
    .elapsed_frames = save->elapsed_frames,
    .random_state = save->random_state,
    .move_until = save->move_until,
    .move_direction = (DIRECTION)save->move_direction,
    .music_track = save->music_track,
    .paused = save->paused,
    .game_over = save->game_over,
  };
  FreePool(save);
  return EFI_SUCCESS;

failed:
  if (restored_board != NULL) {
    free_board(restored_board);
  }
  if (restored_players != NULL) {
    free_bomberman(restored_players);
  }
  FreePool(save);
  return status;
}
