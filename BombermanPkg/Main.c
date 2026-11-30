#include "Game.h"

#include <Library/BaseLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Protocol/SimpleTextIn.h>

#include "Audio.h"
#include "Save.h"
#include "assets.h"
#include "board.h"
#include "bomb.h"
#include "bomberman.h"
#include "graphic_param.h"

#if defined(_MSC_VER)
__attribute__((used)) int _fltused = 0;
#endif

#define FRAME_PERIOD_100NS 166667
#define MOVE_FRAMES 5
#define SAVE_NOTICE_FRAMES 120

static ROUND_STATE round = {.random_state = 1, .move_direction = NONE};

UINT32 GameTicks(VOID)
{
  return (UINT32)((UINT64)round.elapsed_frames * 1000 / 60);
}

UINT32 GameRandom(VOID)
{
  round.random_state ^= round.random_state << 13;
  round.random_state ^= round.random_state >> 17;
  round.random_state ^= round.random_state << 5;
  return round.random_state;
}

static void SeedRandom(VOID)
{
  EFI_TIME time;
  UINT32 seed = (UINT32)AsmReadTsc();
  if (!EFI_ERROR(gRT->GetTime(&time, NULL)))
  {
    seed ^= (UINT32)time.Minute << 24 | (UINT32)time.Second << 16 | time.Nanosecond;
  }
  round.random_state = seed == 0 ? 1 : seed;
}

typedef enum
{
  RoundContinue,
  RoundQuit,
  RoundRestart,
  RoundSave,
  RoundLoad
} ROUND_ACTION;

static DIRECTION ReadDirection(CONST EFI_INPUT_KEY *key)
{
  switch (key->ScanCode)
  {
  case SCAN_UP:
    return UP;
  case SCAN_DOWN:
    return DOWN;
  case SCAN_LEFT:
    return LEFT;
  case SCAN_RIGHT:
    return RIGHT;
  }
  return NONE;
}

static ROUND_ACTION UpdateInput(BOARD *board, BOMBERMAN *player)
{
  EFI_INPUT_KEY key;
  ROUND_ACTION action = RoundContinue;
  while (!EFI_ERROR(gST->ConIn->ReadKeyStroke(gST->ConIn, &key)))
  {
    if (key.UnicodeChar == L'q' || key.UnicodeChar == L'Q')
    {
      return RoundQuit;
    }
    if (key.ScanCode == SCAN_ESC)
    {
      return RoundRestart;
    }
    if (key.UnicodeChar == L's' || key.UnicodeChar == L'S')
    {
      action = RoundSave;
      break;
    }
    if (key.UnicodeChar == L'l' || key.UnicodeChar == L'L')
    {
      action = RoundLoad;
      break;
    }

    if (key.UnicodeChar == L'p' || key.UnicodeChar == L'P')
    {
      if (!round.game_over)
      {
        round.paused = !round.paused;
        AudioPause(round.paused);
      }
    }
    else if (key.UnicodeChar == L'`' || key.UnicodeChar == L'~' ||
             key.UnicodeChar == (CHAR16)0x0451 || key.UnicodeChar == (CHAR16)0x0401)
    {
      player->immortal = !player->immortal;
    }
    else if (!round.paused && !round.game_over && !player->is_dead)
    {
      DIRECTION direction = ReadDirection(&key);
      if (direction != NONE)
      {
        round.move_direction = direction;
        round.move_until = round.elapsed_frames + MOVE_FRAMES;
      }
      else if (key.UnicodeChar == L' ' && can_drop_bomb(board, player))
      {
        drop_bomb(board, player);
      }
      else if ((key.UnicodeChar == L'b' || key.UnicodeChar == L'B') &&
               can_drop_bomb(board, player))
      {
        drop_super_bomb(board, player);
      }
      else if (key.UnicodeChar == L'x' || key.UnicodeChar == L'X')
      {
        drop_remote_bomb(board, player);
      }
      else if (player->remote_control && (key.UnicodeChar == L'r' || key.UnicodeChar == L'R'))
      {
        detonate_remote_bombs(board, player);
      }
    }
  }

  DIRECTION movement = NONE;
  if (!round.paused && !round.game_over && !player->is_dead &&
      (INT32)(round.move_until - round.elapsed_frames) > 0)
  {
    movement = round.move_direction;
  }
  player->move_up = movement == UP;
  player->move_down = movement == DOWN;
  player->move_left = movement == LEFT;
  player->move_right = movement == RIGHT;
  if (movement != NONE)
  {
    player->direction = movement;
  }
  return action;
}

static void ResetGame(BOARD *board, BOMBERMAN *players, ASSETS *assets)
{
  reset_board(board);
  reset_bomberman(players, board);
  assets->ground.x = 68 + 17 * (GameRandom() % 4);
  assets->wall_breakable.x = 17 + 17 * (GameRandom() % 3);
  round.music_track = (UINT8)(GameRandom() % 2);
  round.paused = round.game_over = FALSE;
  round.move_direction = NONE;
  round.move_until = round.elapsed_frames;
  AudioRestart(round.music_track);
}

EFI_STATUS EFIAPI UefiMain(EFI_HANDLE image, EFI_SYSTEM_TABLE *system)
{
  RENDERER renderer = {0};
  ASSETS assets = {0};
  RECT draw = {0};
  GRAPHIC_PARAM graphics = {&renderer, &assets, &draw};
  BOARD *board = NULL;
  BOMBERMAN *players = NULL;
  EFI_EVENT frame = NULL;
  BOOLEAN cursor = system->ConOut->Mode->CursorVisible;
  CONST CHAR8 *notice = NULL;
  UINTN notice_frames = 0;
  UINTN index;

  EFI_STATUS status = InitRenderer(&renderer, system->ConsoleOutHandle);
  if (EFI_ERROR(status))
  {
    goto done;
  }
  system->ConOut->EnableCursor(system->ConOut, FALSE);

  init_assets(&assets);
  board = alloc_board();
  players = alloc_bomberman();
  if (board == NULL || players == NULL)
  {
    status = EFI_OUT_OF_RESOURCES;
    goto done;
  }

  SeedRandom();
  AudioInit(image);
  status = gBS->CreateEvent(EVT_TIMER, TPL_APPLICATION, NULL, NULL, &frame);
  if (EFI_ERROR(status))
  {
    goto done;
  }
  status = gBS->SetTimer(frame, TimerPeriodic, FRAME_PERIOD_100NS);
  if (EFI_ERROR(status))
  {
    goto done;
  }

  ResetGame(board, players, &assets);
  for (;;)
  {
    ROUND_ACTION action = UpdateInput(board, players);
    if (action == RoundQuit)
    {
      break;
    }

    switch (action)
    {
    case RoundRestart:
      ResetGame(board, players, &assets);
      notice_frames = 0;
      break;
    case RoundSave:
      notice = EFI_ERROR(SaveRound(board, players, &assets, &round)) ? "SAVE FAILED" : "SAVED";
      notice_frames = SAVE_NOTICE_FRAMES;
      break;
    case RoundLoad:
    {
      EFI_STATUS load_status = LoadRound(&board, &players, &assets, &round);
      if (load_status == EFI_NOT_FOUND)
      {
        notice = "NO SAVE";
      }
      else if (EFI_ERROR(load_status))
      {
        notice = "LOAD FAILED";
      }
      else
      {
        AudioRestart(round.music_track);
        AudioPause(round.paused);
        if (round.game_over)
        {
          AudioFade();
        }
        notice = "LOADED";
      }
      notice_frames = SAVE_NOTICE_FRAMES;
      break;
    }
    default:
      break;
    }

    display_board(&graphics, board, players);
    if (!round.paused && !round.game_over && update_board(&graphics, board, players))
    {
      round.game_over = TRUE;
      AudioFade();
    }
    display_status(&graphics, round.paused, round.game_over);
    display_player_hud(&renderer, players);
    if (notice_frames != 0)
    {
      DrawSaveNotice(&renderer, notice);
      --notice_frames;
    }
    status = Present(&renderer);
    if (EFI_ERROR(status))
    {
      break;
    }
    AudioUpdate();
    status = gBS->WaitForEvent(1, &frame, &index);
    if (EFI_ERROR(status))
    {
      break;
    }
    ++round.elapsed_frames;
  }

done:
  if (frame != NULL)
  {
    gBS->CloseEvent(frame);
  }
  AudioClose();
  if (board != NULL)
  {
    free_board(board);
  }
  if (players != NULL)
  {
    free_bomberman(players);
  }
  CloseRenderer(&renderer);
  system->ConOut->ClearScreen(system->ConOut);
  system->ConOut->EnableCursor(system->ConOut, cursor);
  if (EFI_ERROR(status))
  {
    system->ConOut->OutputString(system->ConOut, L"Bomberman could not start or continue. A UEFI graphics console is required.\r\n");
  }
  return status;
}
