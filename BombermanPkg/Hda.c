#include "Hda.h"

#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/PciIo.h>

/* Intel High Definition Audio registers. This backend targets the QEMU codec. */
#define HDA_GCAP       0x00
#define HDA_GCTL       0x08
#define HDA_STATESTS   0x0e
#define HDA_ICW        0x60
#define HDA_IRR        0x64
#define HDA_ICS        0x68
#define ICS_BUSY       BIT0
#define ICS_VALID      BIT1

#define HDA_STREAM0    0x80
#define HDA_STREAM_LEN 0x20
#define SD_CTL         0x00
#define SD_TAG         0x02
#define SD_STS         0x03
#define SD_LPIB        0x04
#define SD_CBL         0x08
#define SD_LVI         0x0c
#define SD_FMT         0x12
#define SD_BDL_LO      0x18
#define SD_BDL_HI      0x1c
#define SD_RESET       BIT0
#define SD_RUN         BIT1

#define QEMU_VENDOR    0x1af4
#define HDA_STREAM_TAG 1
#define PCM_FORMAT     0x4011  /* 44.1 kHz, signed 16-bit stereo */

typedef struct {
  UINT64 address;
  UINT32 length;
  UINT32 flags;
} BDL_ENTRY;

typedef struct {
  BDL_ENTRY bdl[HDA_BLOCK_COUNT];
  UINT8 padding[128 - HDA_BLOCK_COUNT * sizeof(BDL_ENTRY)];
  INT16 blocks[HDA_BLOCK_COUNT][HDA_BLOCK_BYTES / sizeof(INT16)];
} DMA_BUFFER;

static EFI_PCI_IO_PROTOCOL *pci;
static DMA_BUFFER *dma;
static VOID *mapping;
static UINT64 original_attributes;
static UINTN stream;
static BOOLEAN changed_attributes;
static BOOLEAN ready;

static UINT32 ReadReg(EFI_PCI_IO_PROTOCOL_WIDTH width, UINTN offset)
{
  UINT32 value = 0;
  pci->Mem.Read(pci, width, 0, offset, 1, &value);
  return value;
}

static BOOLEAN WriteReg(EFI_PCI_IO_PROTOCOL_WIDTH width, UINTN offset, UINT32 value)
{
  return !EFI_ERROR(pci->Mem.Write(pci, width, 0, offset, 1, &value));
}

static BOOLEAN WaitReg(EFI_PCI_IO_PROTOCOL_WIDTH width, UINTN offset, UINT32 mask, UINT32 value)
{
  for (UINTN attempt = 0; attempt < 1000; ++attempt) {
    if ((ReadReg(width, offset) & mask) == value) {
      return TRUE;
    }
    gBS->Stall(10);
  }
  return FALSE;
}

static BOOLEAN CodecVerb(UINTN codec, UINTN node, UINT32 verb, UINT32 *response)
{
  if (!WaitReg(EfiPciIoWidthUint16, HDA_ICS, ICS_BUSY, 0) ||
      !WriteReg(EfiPciIoWidthUint16, HDA_ICS, ICS_VALID) ||
      !WriteReg(EfiPciIoWidthUint32, HDA_ICW, (UINT32)(codec << 28 | node << 20 | verb)) ||
      !WriteReg(EfiPciIoWidthUint16, HDA_ICS, ICS_BUSY) ||
      !WaitReg(EfiPciIoWidthUint16, HDA_ICS, ICS_BUSY | ICS_VALID, ICS_VALID)) {
    return FALSE;
  }
  if (response != NULL) {
    *response = ReadReg(EfiPciIoWidthUint32, HDA_IRR);
  }
  return TRUE;
}

static BOOLEAN PrepareCodec(VOID)
{
  UINT32 presence = ReadReg(EfiPciIoWidthUint16, HDA_STATESTS);
  for (UINTN codec = 0; codec < 15; ++codec) {
    if (!(presence & (1U << codec))) {
      continue;
    }
    UINT32 id;
    if (!CodecVerb(codec, 0, 0xf0000, &id) || (id >> 16) != QEMU_VENDOR) {
      continue;
    }
    // QEMU attaches the output converter at node 2 on its HDA codecs.
    return CodecVerb(codec, 2, 0x20000 | PCM_FORMAT, NULL) &&
           CodecVerb(codec, 2, 0x70600 | (HDA_STREAM_TAG << 4), NULL) &&
           CodecVerb(codec, 2, 0x3b04a, NULL);
  }
  return FALSE;
}

static BOOLEAN ConfigureHda(VOID)
{
  if (EFI_ERROR(pci->Attributes(pci, EfiPciIoAttributeOperationGet, 0, &original_attributes))) {
    return FALSE;
  }
  if (EFI_ERROR(pci->Attributes(pci, EfiPciIoAttributeOperationEnable, EFI_PCI_IO_ATTRIBUTE_MEMORY, NULL))) {
    return FALSE;
  }
  changed_attributes = TRUE;

  UINT32 caps = ReadReg(EfiPciIoWidthUint16, HDA_GCAP);
  UINT32 control = ReadReg(EfiPciIoWidthUint32, HDA_GCTL);
  if ((caps & 0xf000) == 0 || !WriteReg(EfiPciIoWidthUint32, HDA_GCTL, control | BIT0) ||
      !WaitReg(EfiPciIoWidthUint32, HDA_GCTL, BIT0, BIT0) || !PrepareCodec()) {
    return FALSE;
  }

  stream = HDA_STREAM0 + ((caps >> 8) & 0xf) * HDA_STREAM_LEN;
  if (!WriteReg(EfiPciIoWidthUint8, stream + SD_CTL, 0) ||
      !WaitReg(EfiPciIoWidthUint8, stream + SD_CTL, SD_RUN, 0) ||
      !WriteReg(EfiPciIoWidthUint8, stream + SD_CTL, SD_RESET) ||
      !WaitReg(EfiPciIoWidthUint8, stream + SD_CTL, SD_RESET, SD_RESET) ||
      !WriteReg(EfiPciIoWidthUint8, stream + SD_CTL, 0) ||
      !WaitReg(EfiPciIoWidthUint8, stream + SD_CTL, SD_RESET, 0) ||
      EFI_ERROR(pci->Attributes(pci, EfiPciIoAttributeOperationEnable, EFI_PCI_IO_ATTRIBUTE_BUS_MASTER, NULL))) {
    return FALSE;
  }

  UINTN pages = EFI_SIZE_TO_PAGES(sizeof(DMA_BUFFER));
  if (EFI_ERROR(pci->AllocateBuffer(pci, AllocateAnyPages, EfiBootServicesData, pages, (VOID **)&dma, 0))) {
    return FALSE;
  }
  ZeroMem(dma, sizeof(*dma));
  UINTN size = sizeof(*dma);
  EFI_PHYSICAL_ADDRESS address;
  if (EFI_ERROR(pci->Map(pci, EfiPciIoOperationBusMasterCommonBuffer, dma, &size, &address, &mapping)) ||
      size != sizeof(*dma) || (address & 127) != 0) {
    return FALSE;
  }
  for (UINTN i = 0; i < HDA_BLOCK_COUNT; ++i) {
    dma->bdl[i].address = address + OFFSET_OF(DMA_BUFFER, blocks) + i * HDA_BLOCK_BYTES;
    dma->bdl[i].length = HDA_BLOCK_BYTES;
  }

  return WriteReg(EfiPciIoWidthUint8,  stream + SD_STS, BIT2 | BIT3 | BIT4) &&
         WriteReg(EfiPciIoWidthUint8,  stream + SD_TAG, HDA_STREAM_TAG << 4) &&
         WriteReg(EfiPciIoWidthUint32, stream + SD_CBL, HDA_BLOCK_BYTES * HDA_BLOCK_COUNT) &&
         WriteReg(EfiPciIoWidthUint16, stream + SD_LVI, HDA_BLOCK_COUNT - 1) &&
         WriteReg(EfiPciIoWidthUint16, stream + SD_FMT, PCM_FORMAT) &&
         WriteReg(EfiPciIoWidthUint32, stream + SD_BDL_LO, (UINT32)address) &&
         WriteReg(EfiPciIoWidthUint32, stream + SD_BDL_HI, (UINT32)(address >> 32));
}

BOOLEAN HdaInit(VOID)
{
  EFI_HANDLE *devices;
  UINTN count;
  if (EFI_ERROR(gBS->LocateHandleBuffer(ByProtocol, &gEfiPciIoProtocolGuid, NULL, &count, &devices))) {
    return FALSE;
  }
  for (UINTN i = 0; i < count; ++i) {
    EFI_PCI_IO_PROTOCOL *candidate;
    UINT8 config[0x30];
    if (EFI_ERROR(gBS->HandleProtocol(devices[i], &gEfiPciIoProtocolGuid, (VOID **)&candidate)) ||
        EFI_ERROR(candidate->Pci.Read(candidate, EfiPciIoWidthUint8, 0, sizeof(config), config))) {
      continue;
    }
    UINT16 subsystem = config[0x2c] | (UINT16)config[0x2d] << 8;
    if (config[0x0b] != 4 || config[0x0a] != 3 || subsystem != QEMU_VENDOR) {
      continue;
    }
    pci = candidate;
    ready = ConfigureHda();
    if (ready) {
      break;
    }
    HdaClose();
  }
  FreePool(devices);
  return ready;
}

VOID HdaRun(BOOLEAN run)
{
  if (ready) {
    WriteReg(EfiPciIoWidthUint8, stream + SD_CTL, run ? SD_RUN : 0);
    if (!run) {
      WaitReg(EfiPciIoWidthUint8, stream + SD_CTL, SD_RUN, 0);
    }
  }
}

VOID HdaClose(VOID)
{
  if (pci == NULL) {
    return;
  }
  HdaRun(FALSE);
  ready = FALSE;
  if (mapping != NULL) {
    pci->Unmap(pci, mapping);
    mapping = NULL;
  }
  if (dma != NULL) {
    pci->FreeBuffer(pci, EFI_SIZE_TO_PAGES(sizeof(*dma)), dma);
    dma = NULL;
  }
  if (changed_attributes) {
    pci->Attributes(pci, EfiPciIoAttributeOperationSet, original_attributes, NULL);
    changed_attributes = FALSE;
  }
  pci = NULL;
}

INT16 *HdaBlock(UINTN index)
{
  return dma->blocks[index];
}

UINTN HdaCurrentBlock(VOID)
{
  return (ReadReg(EfiPciIoWidthUint32, stream + SD_LPIB) / HDA_BLOCK_BYTES) % HDA_BLOCK_COUNT;
}
