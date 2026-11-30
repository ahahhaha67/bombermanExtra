#ifndef BOMBERMAN_SAVE_H
#define BOMBERMAN_SAVE_H

#include "assets.h"
#include "board.h"
#include "bomberman.h"

typedef struct {
  UINT32 elapsed_frames;
  UINT32 random_state;
  UINT32 move_until;
  DIRECTION move_direction;
  UINT8 music_track;
  BOOLEAN paused;
  BOOLEAN game_over;
} ROUND_STATE;

EFI_STATUS SaveRound(CONST BOARD *board, CONST BOMBERMAN *players, CONST ASSETS *assets,
                     CONST ROUND_STATE *round);
EFI_STATUS LoadRound(BOARD **board, BOMBERMAN **players, ASSETS *assets, ROUND_STATE *round);

#endif
