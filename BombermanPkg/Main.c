#include "Game.h"

#include <Library/BaseLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Protocol/SimpleTextIn.h>

#include "Audio.h"
#include "assets.h"
#include "board.h"
#include "bomb.h"
#include "bomberman.h"
#include "graphic_param.h"

// The COFF compiler emits this marker when using floating-point game coordinates.
#if defined(_MSC_VER)
__attribute__((used)) int _fltused = 0;
#endif

#define FRAME_PERIOD_100NS 166667
#define MOVE_FRAMES 5

static UINT32 elapsed_frames;
static UINT32 random_state = 1;

UINT32 GameTicks(VOID)
{
  return (UINT32)((UINT64)elapsed_frames * 1000 / 60);
}

UINT32 GameRandom(VOID)
{
  random_state ^= random_state << 13;
  random_state ^= random_state >> 17;
  random_state ^= random_state << 5;
  return random_state;
}

static void SeedRandom(VOID)
{
  EFI_TIME time;
  UINT32 seed = (UINT32)AsmReadTsc();
  if (!EFI_ERROR(gRT->GetTime(&time, NULL))) {
    seed ^= (UINT32)time.Minute << 24 | (UINT32)time.Second << 16 | time.Nanosecond;
  }
  random_state = seed == 0 ? 1 : seed;
}

typedef struct {
  DIRECTION direction;
  UINT32 move_until;
} INPUT;

static DIRECTION ReadDirection(CONST EFI_INPUT_KEY *key)
{
  switch (key->ScanCode) {
    case SCAN_UP:    return UP;
    case SCAN_DOWN:  return DOWN;
    case SCAN_LEFT:  return LEFT;
    case SCAN_RIGHT: return RIGHT;
  }
  return NONE;
}

static BOOLEAN UpdateInput(INPUT *input, BOARD *board, BOMBERMAN *player, BOOLEAN game_over,
                           BOOLEAN *pause, BOOLEAN *restart)
{
  EFI_INPUT_KEY key;
  while (!EFI_ERROR(gST->ConIn->ReadKeyStroke(gST->ConIn, &key))) {
    DIRECTION direction = ReadDirection(&key);
    if (key.ScanCode == SCAN_F10 || key.UnicodeChar == L'q' || key.UnicodeChar == L'Q') {
      return FALSE;
    }
    if (key.ScanCode == SCAN_ESC) {
      *restart = TRUE;
    } else if (key.UnicodeChar == L'p' || key.UnicodeChar == L'P') {
      if (!game_over) {
        *pause = !*pause;
        AudioPause(*pause);
      }
    } else if (key.UnicodeChar == L'`' || key.UnicodeChar == L'~' ||
               key.UnicodeChar == (CHAR16)0x0451 || key.UnicodeChar == (CHAR16)0x0401) {
      // Cheat: toggle the immortality of the human player ("yo" / backtick key).
      // 0x0451 and 0x0401 are the Cyrillic letters reported by RU-layout firmware.
      player->immortal = !player->immortal;
    } else if (!*pause && !game_over && !player->is_dead) {
      if (direction != NONE) {
        input->direction = direction;
        input->move_until = elapsed_frames + MOVE_FRAMES;
      } else if (key.UnicodeChar == L' ' && can_drop_bomb(board, player)) {
        drop_bomb(board, player);
      }
    }
  }

  // The UEFI console reports key presses and repeats without key-up events.
  DIRECTION movement = NONE;
  if (!*pause && !game_over && !player->is_dead &&
      (INT32)(input->move_until - elapsed_frames) > 0) {
    movement = input->direction;
  }
  player->move_up    = movement == UP;
  player->move_down  = movement == DOWN;
  player->move_left  = movement == LEFT;
  player->move_right = movement == RIGHT;
  if (movement != NONE) {
    player->direction = movement;
  }
  return TRUE;
}

static void ResetGame(BOARD *board, BOMBERMAN *players, ASSETS *assets)
{
  reset_board(board);
  reset_bomberman(players, board);
  assets->ground.x = 68 + 17 * (GameRandom() % 4);
  assets->wall_breakable.x = 17 + 17 * (GameRandom() % 3);
  AudioRestart(GameRandom() % 2);
}

EFI_STATUS EFIAPI UefiMain(EFI_HANDLE image, EFI_SYSTEM_TABLE *system)
{
  RENDERER renderer = { 0 };
  ASSETS assets = { 0 };
  RECT draw = { 0 };
  GRAPHIC_PARAM graphics = { &renderer, &assets, &draw };
  BOARD *board = NULL;
  BOMBERMAN *players = NULL;
  EFI_EVENT frame = NULL;
  INPUT input = { NONE, 0 };
  BOOLEAN cursor = system->ConOut->Mode->CursorVisible;
  BOOLEAN pause = FALSE;
  BOOLEAN restart = TRUE;
  BOOLEAN game_over = FALSE;
  UINTN index;

  EFI_STATUS status = InitRenderer(&renderer, system->ConsoleOutHandle);
  if (EFI_ERROR(status)) {
    goto done;
  }
  system->ConOut->EnableCursor(system->ConOut, FALSE);

  init_assets(&assets);
  board = alloc_board();
  players = alloc_bomberman();
  if (board == NULL || players == NULL) {
    status = EFI_OUT_OF_RESOURCES;
    goto done;
  }

  SeedRandom();
  AudioInit(image);
  status = gBS->CreateEvent(EVT_TIMER, TPL_APPLICATION, NULL, NULL, &frame);
  if (EFI_ERROR(status)) {
    goto done;
  }
  status = gBS->SetTimer(frame, TimerPeriodic, FRAME_PERIOD_100NS);
  if (EFI_ERROR(status)) {
    goto done;
  }

  for (;;) {
    if (restart) {
      ResetGame(board, players, &assets);
      restart = pause = game_over = FALSE;
      input.move_until = elapsed_frames;
    }

    if (!UpdateInput(&input, board, players, game_over, &pause, &restart)) {
      break;
    }
    display_board(&graphics, board, players);
    if (!pause && !game_over && update_board(&graphics, board, players)) {
      game_over = TRUE;
      AudioFade();
    }
    display_status(&graphics, pause, game_over);
    status = Present(&renderer);
    if (EFI_ERROR(status)) {
      break;
    }
    AudioUpdate();
    status = gBS->WaitForEvent(1, &frame, &index);
    if (EFI_ERROR(status)) {
      break;
    }
    ++elapsed_frames;
  }

done:
  if (frame != NULL) {
    gBS->CloseEvent(frame);
  }
  AudioClose();
  if (board != NULL) {
    free_board(board);
  }
  if (players != NULL) {
    free_bomberman(players);
  }
  CloseRenderer(&renderer);
  system->ConOut->ClearScreen(system->ConOut);
  system->ConOut->EnableCursor(system->ConOut, cursor);
  if (EFI_ERROR(status)) {
    system->ConOut->OutputString(system->ConOut, L"Bomberman could not start or continue. A UEFI graphics console is required.\r\n");
  }
  return status;
}
