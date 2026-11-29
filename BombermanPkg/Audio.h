#ifndef BOMBERMAN_AUDIO_H
#define BOMBERMAN_AUDIO_H

#include <Uefi.h>

typedef enum { ExplosionSound, BonusSound } SOUND_EFFECT;

BOOLEAN AudioInit(EFI_HANDLE image);
VOID AudioClose(VOID);
VOID AudioRestart(UINTN track);
VOID AudioFade(VOID);
VOID AudioPause(BOOLEAN paused);
VOID AudioPlayEffect(SOUND_EFFECT effect);
VOID AudioUpdate(VOID);

#endif
