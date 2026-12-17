// SPDX-License-Identifier: MIT
// Capture scalars only. Never dereference a pointer supplied by another firmware.
#ifndef SHENG_DDR_H
#define SHENG_DDR_H

#define SHENG_DDR_GUID { 0x9a668ce1, 0x9669, 0x4211, {0xa3,0x8c,0xfe,0xe1,0xc9,0x97,0x8a,0xcb} }
typedef struct {
  UINT32 Bytes;
  UINT32 MaxPlanKHz;
  UINT8  Mr5;
  UINT8  Type;
  UINT8  Channels;
  UINT8  Valid;
  UINT32 Reserved;
} SHENG_DDR_INFO;

#if defined(SHENG_DDR_CAPTURE)
#include "ShengSmem.h"
// Qualcomm DDRDetails.h v7, AArch64: 8 channels, 14 rows of 8 bytes.
// The build checks offsets against the SDK. Reject different layouts.
#define SHENG_DDR_HEADER_SIZE   216U
#define SHENG_DDR_PLAN_OFFSET    72U
#define SHENG_DDR_COUNT_OFFSET  184U
#define SHENG_DDR_CH_OFFSET     208U
STATIC SHENG_DDR_INFO
ShengReadDdr (CONST UINT8 *Smem)
{
  SHENG_DDR_INFO Info = {0};
  CONST UINT8 *Data = NULL;
  UINT32 Size = 0;
  if (!ShengSmemFindItem (Smem, SHENG_SMEM_ITEM_DDR, &Data, &Size)) { return Info; }
  Info.Bytes = Size;
  if (Size < SHENG_DDR_HEADER_SIZE || Size > 4096U) { return Info; }
  UINT8 Type = Data[1];
  UINT8 Channels = Data[SHENG_DDR_CH_OFFSET];
  UINT8 Count = Data[SHENG_DDR_COUNT_OFFSET];
  if ((Type != 8 && Type != 9) || Channels == 0 || Channels > 8 || Count < 2 || Count > 14) {
    return Info;
  }
  UINT32 Last = 0;
  UINT32 Enabled = 0;
  for (UINT32 I = 0; I < Count; ++I) {
    CONST UINT8 *Row = Data + SHENG_DDR_PLAN_OFFSET + I * 8U;
    if (Row[4] == 0) { continue; }
    UINT32 Khz = ReadUnaligned32 ((CONST UINT32 *)Row);
    if (Row[4] != 1 || Khz < 1000U || Khz > 5000000U || Khz <= Last) { return Info; }
    Last = Khz;
    ++Enabled;
  }
  if (Enabled < 2) { return Info; }
  Info.Mr5 = Data[0];
  Info.Type = Type;
  Info.Channels = Channels;
  Info.MaxPlanKHz = Last;
  Info.Valid = 1;
  return Info;
}
#endif

#if defined(SHENG_DDR_TEST) || defined(SHENG_DDR_HOST)
STATIC CHAR8 *
ShengDdrVendor (UINT8 Mr5)
{
  switch (Mr5) {
    case 1:   return "Samsung";
    case 6:   return "SK hynix";
    case 255: return "Micron";
    default:  return NULL;
  }
}
#endif
#endif
