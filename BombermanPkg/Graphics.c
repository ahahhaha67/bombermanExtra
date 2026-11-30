#include "Game.h"

#include <Library/UefiBootServicesTableLib.h>

EFI_STATUS InitRenderer(RENDERER *renderer, EFI_HANDLE console)
{
  EFI_STATUS status = gBS->HandleProtocol(console, &gEfiGraphicsOutputProtocolGuid,
                                         (VOID **)&renderer->gop);
  if (EFI_ERROR(status)) {
    status = gBS->LocateProtocol(&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&renderer->gop);
  }
  if (EFI_ERROR(status)) {
    return status;
  }

  EFI_GRAPHICS_OUTPUT_PROTOCOL *gop = renderer->gop;
  renderer->originalMode = gop->Mode->Mode;
  if (gop->Mode->Info->HorizontalResolution < WIDTH || gop->Mode->Info->VerticalResolution < HEIGHT) {
    UINT32 best = gop->Mode->MaxMode;
    UINT64 area = MAX_UINT64;
    for (UINT32 mode = 0; mode < gop->Mode->MaxMode; ++mode) {
      EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info;
      UINTN size;
      if (!EFI_ERROR(gop->QueryMode(gop, mode, &size, &info))) {
        UINT64 candidate = (UINT64)info->HorizontalResolution * info->VerticalResolution;
        if (info->HorizontalResolution >= WIDTH && info->VerticalResolution >= HEIGHT && candidate < area) {
          best = mode;
          area = candidate;
        }
        FreePool(info);
      }
    }
    if (best == gop->Mode->MaxMode) {
      return EFI_UNSUPPORTED;
    }
    status = gop->SetMode(gop, best);
    if (EFI_ERROR(status)) {
      return status;
    }
  }

  renderer->frame = AllocatePool(WIDTH * HEIGHT * sizeof(*renderer->frame));
  renderer->scenery = AllocatePool(WIDTH * HEIGHT * sizeof(*renderer->scenery));
  if (renderer->frame == NULL || renderer->scenery == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }
  renderer->target = renderer->frame;
  renderer->x = (gop->Mode->Info->HorizontalResolution - WIDTH) / 2;
  renderer->y = (gop->Mode->Info->VerticalResolution - HEIGHT) / 2;
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL black = { 0, 0, 0, 0 };
  return gop->Blt(gop, &black, EfiBltVideoFill, 0, 0, 0, 0,
                  gop->Mode->Info->HorizontalResolution, gop->Mode->Info->VerticalResolution, 0);
}

EFI_STATUS Present(RENDERER *renderer)
{
  return renderer->gop->Blt(renderer->gop, renderer->frame, EfiBltBufferToVideo, 0, 0,
                           renderer->x, renderer->y, WIDTH, HEIGHT, WIDTH * sizeof(*renderer->frame));
}

VOID CloseRenderer(RENDERER *renderer)
{
  if (renderer->frame != NULL) {
    FreePool(renderer->frame);
  }
  if (renderer->scenery != NULL) {
    FreePool(renderer->scenery);
  }
  if (renderer->gop != NULL && renderer->gop->Mode->Mode != renderer->originalMode) {
    renderer->gop->SetMode(renderer->gop, renderer->originalMode);
  }
}

static UINT8 Blend(UINT32 foreground, UINT32 background, UINT32 alpha)
{
  return (UINT8)((foreground * alpha + background * (255 - alpha)) / 255);
}

VOID DrawSpriteEx(RENDERER *renderer, CONST TEXTURE *texture, CONST RECT *src, CONST RECT *dst,
                  int angle, CONST POINT *center, SPRITE_FLIP flip)
{
  RECT entire = { 0, 0, texture->w, texture->h };
  if (src == NULL) {
    src = &entire;
  }
  if (src->x < 0 || src->y < 0 || src->x + src->w > texture->w || src->y + src->h > texture->h) {
    return;
  }

  BOOLEAN rotated = (angle == 90);
  int left = dst->x;
  int top = dst->y;
  int width = dst->w;
  int height = dst->h;
  if (rotated) {
    left += center->x + center->y - dst->h;
    top += center->y - center->x;
    width = dst->h;
    height = dst->w;
  }

  for (int y = 0; y < height; ++y) {
    int frame_y = top + y;
    if (frame_y < 0 || frame_y >= HEIGHT) {
      continue;
    }
    EFI_GRAPHICS_OUTPUT_BLT_PIXEL *row = renderer->target + frame_y * WIDTH;
    for (int x = 0; x < width; ++x) {
      int frame_x = left + x;
      if (frame_x < 0 || frame_x >= WIDTH) {
        continue;
      }

      int u = (rotated ? y : x) * src->w / dst->w;
      int v = (rotated ? width - 1 - x : y) * src->h / dst->h;
      if (flip == FlipVertical) {
        v = src->h - 1 - v;
      }
      UINT32 pixel = texture->pixels[(src->y + v) * texture->w + src->x + u];
      UINT32 alpha = pixel >> 24;
      if (alpha == 255) {
        row[frame_x].Blue = (UINT8)pixel;
        row[frame_x].Green = (UINT8)(pixel >> 8);
        row[frame_x].Red = (UINT8)(pixel >> 16);
        row[frame_x].Reserved = 0;
      } else if (alpha != 0) {
        row[frame_x].Blue = Blend(pixel & 255, row[frame_x].Blue, alpha);
        row[frame_x].Green = Blend((pixel >> 8) & 255, row[frame_x].Green, alpha);
        row[frame_x].Red = Blend((pixel >> 16) & 255, row[frame_x].Red, alpha);
      }
    }
  }
}

VOID DrawSprite(RENDERER *renderer, CONST TEXTURE *texture, CONST RECT *src, CONST RECT *dst)
{
  DrawSpriteEx(renderer, texture, src, dst, 0, NULL, FlipNone);
}

static VOID BlendPixel(RENDERER *renderer, int x, int y, UINT8 red, UINT8 green, UINT8 blue, UINT8 alpha)
{
  if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) {
    return;
  }
  EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pixel = renderer->target + (UINTN)y * WIDTH + (UINTN)x;
  pixel->Blue = Blend(blue, pixel->Blue, alpha);
  pixel->Green = Blend(green, pixel->Green, alpha);
  pixel->Red = Blend(red, pixel->Red, alpha);
  pixel->Reserved = 0;
}

VOID DrawAura(RENDERER *renderer, CONST RECT *rect, UINT32 rgb, UINT8 alpha, int thickness)
{
  UINT8 red = (UINT8)(rgb >> 16);
  UINT8 green = (UINT8)(rgb >> 8);
  UINT8 blue = (UINT8)rgb;

  for (int y = rect->y - thickness; y < rect->y + rect->h + thickness; ++y) {
    for (int x = rect->x - thickness; x < rect->x + rect->w + thickness; ++x) {
      BOOLEAN in_rect = x >= rect->x && x < rect->x + rect->w &&
                        y >= rect->y && y < rect->y + rect->h;
      if (!in_rect) {
        BlendPixel(renderer, x, y, red, green, blue, alpha);
      }
    }
  }
}

BOOLEAN RectsIntersect(CONST RECT *a, CONST RECT *b)
{
  return a->x < b->x + b->w && b->x < a->x + a->w &&
         a->y < b->y + b->h && b->y < a->y + a->h;
}

VOID DrawSaveNotice(RENDERER *renderer, CONST CHAR8 *message)
{
  static CONST UINT8 glyphs[26][7] = {
    ['A' - 'A'] = { 14, 17, 17, 31, 17, 17, 17 },
    ['D' - 'A'] = { 30, 17, 17, 17, 17, 17, 30 },
    ['E' - 'A'] = { 31, 16, 16, 30, 16, 16, 31 },
    ['F' - 'A'] = { 31, 16, 16, 30, 16, 16, 16 },
    ['I' - 'A'] = { 31,  4,  4,  4,  4,  4, 31 },
    ['L' - 'A'] = { 16, 16, 16, 16, 16, 16, 31 },
    ['N' - 'A'] = { 17, 25, 21, 19, 17, 17, 17 },
    ['O' - 'A'] = { 14, 17, 17, 17, 17, 17, 14 },
    ['S' - 'A'] = { 15, 16, 16, 14,  1,  1, 30 },
    ['V' - 'A'] = { 17, 17, 17, 17, 17, 10,  4 },
  };
  CONST EFI_GRAPHICS_OUTPUT_BLT_PIXEL background = { 24, 20, 18, 0 };
  CONST EFI_GRAPHICS_OUTPUT_BLT_PIXEL foreground = { 255, 255, 255, 0 };
  int length = 0;
  while (length < WIDTH / 12 - 1 && message[length] != '\0') {
    ++length;
  }
  int width = length * 12 + 8;
  int left = (WIDTH - width) / 2;
  for (int y = 3; y < 21; ++y) {
    for (int x = left; x < left + width; ++x) {
      renderer->target[y * WIDTH + x] = background;
    }
  }

  for (int i = 0; i < length; ++i) {
    int letter = message[i] - 'A';
    if (letter < 0 || letter >= 26) {
      continue;
    }
    for (int row = 0; row < 7; ++row) {
      for (int column = 0; column < 5; ++column) {
        if ((glyphs[letter][row] & (16 >> column)) != 0) {
          EFI_GRAPHICS_OUTPUT_BLT_PIXEL *pixel =
              renderer->target + (5 + row * 2) * WIDTH + left + 5 + i * 12 + column * 2;
          pixel[0] = pixel[1] = pixel[WIDTH] = pixel[WIDTH + 1] = foreground;
        }
      }
    }
  }
}
