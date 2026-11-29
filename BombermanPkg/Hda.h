#ifndef BOMBERMAN_HDA_H
#define BOMBERMAN_HDA_H

#include <Uefi.h>

#define HDA_BLOCK_BYTES 4096
#define HDA_BLOCK_COUNT 4

BOOLEAN HdaInit(VOID);
VOID HdaClose(VOID);
VOID HdaRun(BOOLEAN run);
INT16 *HdaBlock(UINTN index);
UINTN HdaCurrentBlock(VOID);

#endif
