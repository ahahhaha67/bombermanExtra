/**
  DO NOT EDIT
  FILE auto-generated
  Module name:
    AutoGen.h
  Abstract:       Auto-generated AutoGen.h for building module or library.
**/

#ifndef _AUTOGENH_25E91B6C_A2FD_4A54_AF54_C90D2205F19B
#define _AUTOGENH_25E91B6C_A2FD_4A54_AF54_C90D2205F19B

#ifdef __cplusplus
extern "C" {
#endif

#include <Uefi.h>

extern GUID  gEfiCallerIdGuid;
extern GUID  gEdkiiDscPlatformGuid;
extern CHAR8 *gEfiCallerBaseName;

#define EFI_CALLER_ID_GUID \
  {0x25E91B6C, 0xA2FD, 0x4A54, {0xAF, 0x54, 0xC9, 0x0D, 0x22, 0x05, 0xF1, 0x9B}}
#define EDKII_DSC_PLATFORM_GUID \
  {0xDD24AEA8, 0x47F5, 0x4CA1, {0x90, 0xF1, 0xB1, 0x71, 0x7B, 0x3F, 0x9C, 0xD8}}
#define STACK_COOKIE_VALUE 0x9ABB9245D8122FB1ULL

// Guids
extern EFI_GUID gEfiMdePkgTokenSpaceGuid;

// Protocols
extern EFI_GUID gEfiGraphicsOutputProtocolGuid;
extern EFI_GUID gEfiLoadedImageProtocolGuid;
extern EFI_GUID gEfiSimpleFileSystemProtocolGuid;
extern EFI_GUID gEfiPciIoProtocolGuid;

// Definition of SkuId Array
extern UINT64 _gPcd_SkuId_Array[];

// Definition of PCDs used in libraries is in AutoGen.c


EFI_STATUS
EFIAPI
UefiMain (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  );





#ifdef __cplusplus
}
#endif

#endif
