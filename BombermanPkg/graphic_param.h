#ifndef GRAPHIC_PARAM_H_
#define GRAPHIC_PARAM_H_

#include "Game.h"
#include "assets.h"

typedef struct GRAPHIC_PARAM {
  RENDERER *renderer;
  ASSETS *assets;
  RECT *draw_pos;
} GRAPHIC_PARAM;

#endif
