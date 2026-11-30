#ifndef BOMBERMAN_GAME_H
#define BOMBERMAN_GAME_H

#include <Uefi.h>
#include <Protocol/GraphicsOutput.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>

#define WIDTH 480
#define HEIGHT 480
#define HUD_HEIGHT 32
#define FRAME_HEIGHT (HEIGHT + HUD_HEIGHT)
#define BOARD_SIZE 20
#define NB_BOMBERMAN 4

typedef struct { int x, y, w, h; } RECT;
typedef struct { int x, y; } POINT;
typedef enum { FlipNone, FlipVertical } SPRITE_FLIP;

typedef struct {
  int w, h;
  CONST UINT32 *pixels;
} TEXTURE;

typedef struct {
  EFI_GRAPHICS_OUTPUT_PROTOCOL *gop;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *frame;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *scenery;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *target;
  UINTN x, y, present_height;
  UINT32 originalMode;
} RENDERER;

EFI_STATUS InitRenderer(RENDERER *renderer, EFI_HANDLE console);
EFI_STATUS Present(RENDERER *renderer);
VOID CloseRenderer(RENDERER *renderer);
VOID DrawSprite(RENDERER *renderer, CONST TEXTURE *texture, CONST RECT *src, CONST RECT *dst);
VOID DrawSpriteEx(RENDERER *renderer, CONST TEXTURE *texture, CONST RECT *src, CONST RECT *dst,
                  int angle, CONST POINT *center, SPRITE_FLIP flip);
VOID DrawAura(RENDERER *renderer, CONST RECT *rect, UINT32 rgb, UINT8 alpha, int thickness);
VOID DrawPanel(RENDERER *renderer, CONST RECT *rect, UINT32 rgb);
VOID DrawHudText(RENDERER *renderer, int x, int y, CONST CHAR8 *text, UINT32 rgb);
VOID DrawBonusBadge(RENDERER *renderer, int x, int y, CHAR8 label, UINT32 rgb);
VOID DrawSaveNotice(RENDERER *renderer, CONST CHAR8 *message);
BOOLEAN RectsIntersect(CONST RECT *a, CONST RECT *b);

extern CONST TEXTURE SpriteSheet;
extern CONST TEXTURE GameOver;
extern CONST TEXTURE PressEscape;
extern CONST TEXTURE GamePaused;

UINT32 GameTicks(VOID);
UINT32 GameRandom(VOID);

STATIC inline int GameAbs(int number)
{
  return number < 0 ? -number : number;
}

#endif
