#include "Audio.h"
#include "Hda.h"

#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/LoadedImage.h>
#include <Protocol/SimpleFileSystem.h>

#define TRACKS 2
#define SOUNDS 2
#define PCM_RATE 44100
#define PCM_CHANNELS 2
#define FADE_FRAMES (3 * PCM_RATE)
#define MAX_AUDIO_BYTES (128U * 1024 * 1024)
#define PACK_MAGIC SIGNATURE_32('B', 'M', 'A', '1')

typedef struct {
  INT16 *pcm;
  UINTN samples;
} CLIP;

typedef struct {
  UINTN sample;
  UINTN loops;
} EFFECT;

static CLIP clips[TRACKS + SOUNDS];
static EFFECT effects[SOUNDS];
static UINTN music;
static UINTN music_sample;
static UINTN written;
static UINTN fade_frames;
static BOOLEAN fading;
static BOOLEAN paused;
static BOOLEAN playing;
static BOOLEAN ready;

static EFI_FILE_PROTOCOL *OpenPack(EFI_HANDLE Image)
{
  EFI_LOADED_IMAGE_PROTOCOL *loaded;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *filesystem;
  EFI_FILE_PROTOCOL *root, *audio = NULL;
  if (EFI_ERROR(gBS->HandleProtocol(Image, &gEfiLoadedImageProtocolGuid, (VOID **)&loaded)) ||
      EFI_ERROR(gBS->HandleProtocol(loaded->DeviceHandle, &gEfiSimpleFileSystemProtocolGuid, (VOID **)&filesystem)) ||
      EFI_ERROR(filesystem->OpenVolume(filesystem, &root))) {
    return NULL;
  }

  if (EFI_ERROR(root->Open(root, &audio, L"\\EFI\\BOOT\\BMAUDIO.BIN", EFI_FILE_MODE_READ, 0))) {
    if (EFI_ERROR(root->Open(root, &audio, L"\\BMAUDIO.BIN", EFI_FILE_MODE_READ, 0))) {
      audio = NULL;
    }
  }
  root->Close(root);
  return audio;
}

static BOOLEAN LoadClips(EFI_FILE_PROTOCOL *file)
{
  UINT32 header[1 + TRACKS + SOUNDS];
  UINTN size = sizeof(header);
  if (EFI_ERROR(file->Read(file, &size, header)) || size != sizeof(header) || header[0] != PACK_MAGIC) {
    return FALSE;
  }

  UINTN total = 0;
  for (UINTN i = 1; i < ARRAY_SIZE(header); ++i) {
    UINT32 bytes = header[i];
    if (bytes == 0 || bytes % (PCM_CHANNELS * sizeof(INT16)) != 0 || bytes > MAX_AUDIO_BYTES - total) {
      return FALSE;
    }
    total += bytes;
  }

  for (UINTN i = 0; i < ARRAY_SIZE(clips); ++i) {
    size = header[i + 1];
    clips[i].pcm = AllocatePool(size);
    if (clips[i].pcm == NULL || EFI_ERROR(file->Read(file, &size, clips[i].pcm)) || size != header[i + 1]) {
      return FALSE;
    }
    clips[i].samples = size / sizeof(INT16);
  }
  return TRUE;
}

BOOLEAN AudioInit(EFI_HANDLE image)
{
  EFI_FILE_PROTOCOL *file = OpenPack(image);
  if (file == NULL) {
    return FALSE;
  }
  if (HdaInit()) {
    ready = LoadClips(file);
  }
  file->Close(file);
  if (!ready) {
    AudioClose();
  }
  return ready;
}

VOID AudioClose(VOID)
{
  playing = ready = FALSE;
  HdaClose();
  for (UINTN i = 0; i < ARRAY_SIZE(clips); ++i) {
    if (clips[i].pcm != NULL) {
      FreePool(clips[i].pcm);
      clips[i].pcm = NULL;
    }
  }
}

static VOID MixBlock(INT16 *buffer)
{
  if (paused) {
    ZeroMem(buffer, HDA_BLOCK_BYTES);
    return;
  }

  const CLIP *track = &clips[music];
  for (UINTN i = 0; i < HDA_BLOCK_BYTES / sizeof(INT16); ++i) {
    INT32 sum = 0;
    if (!fading) {
      sum = track->pcm[music_sample];
    } else if (fade_frames != 0) {
      sum = (INT32)(((INT64)track->pcm[music_sample] * fade_frames) / FADE_FRAMES);
      if ((i % PCM_CHANNELS) == PCM_CHANNELS - 1) {
        --fade_frames;
      }
    }
    if (++music_sample == track->samples) {
      music_sample = 0;
    }
    for (UINTN effect = 0; effect < SOUNDS; ++effect) {
      EFFECT *voice = &effects[effect];
      const CLIP *clip = &clips[TRACKS + effect];
      if (voice->loops != 0) {
        sum += clip->pcm[voice->sample++];
        if (voice->sample == clip->samples) {
          voice->sample = 0;
          --voice->loops;
        }
      }
    }
    buffer[i] = (INT16)(sum / 4);
  }
}

VOID AudioRestart(UINTN track)
{
  if (!ready) {
    return;
  }
  HdaRun(FALSE);
  music = track;
  music_sample = written = 0;
  paused = fading = FALSE;
  ZeroMem(effects, sizeof(effects));
  for (UINTN block = 0; block < HDA_BLOCK_COUNT; ++block) {
    MixBlock(HdaBlock(block));
  }
  HdaRun(TRUE);
  playing = TRUE;
}

VOID AudioFade(VOID)
{
  fading = TRUE;
  fade_frames = FADE_FRAMES;
}

VOID AudioPause(BOOLEAN pause)
{
  paused = pause;
}

VOID AudioPlayEffect(SOUND_EFFECT effect)
{
  effects[effect].sample = 0;
  effects[effect].loops = (effect == BonusSound) ? 2 : 1;
}

VOID AudioUpdate(VOID)
{
  if (!playing) {
    return;
  }
  UINTN current = HdaCurrentBlock();
  while (written != current) {
    MixBlock(HdaBlock(written));
    written = (written + 1) % HDA_BLOCK_COUNT;
  }
}
