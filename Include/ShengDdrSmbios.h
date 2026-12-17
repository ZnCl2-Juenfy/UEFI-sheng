// SPDX-License-Identifier: MIT
// Independent 12 GiB inventory experiment. No clock, voltage or power changes.
#include <Library/HobLib.h>
#include "ShengDdr.h"

STATIC CHAR8 mShengDdrSource[64] = "DDR: no SEC handoff";
STATIC CHAR8 mShengDdrPlan[64] = "DDR: frequency plan unavailable";

STATIC VOID
ShengApplyDdrInfo (SMBIOS_TABLE_TYPE17 *Ram)
{
  EFI_GUID Guid = SHENG_DDR_GUID;
  VOID *Hob = GetFirstGuidHob (&Guid);
  if (Hob == NULL || GET_GUID_HOB_DATA_SIZE (Hob) != sizeof (SHENG_DDR_INFO)) { return; }
  CONST SHENG_DDR_INFO *Info = GET_GUID_HOB_DATA (Hob);
  if (Info->Valid != 1) {
    AsciiSPrint (mShengDdrSource, sizeof (mShengDdrSource),
                 "DDR: SMEM 603 unavailable or unsupported (%u bytes)", Info->Bytes);
    return;
  }
  CHAR8 *Vendor = ShengDdrVendor (Info->Mr5);
  if (Vendor != NULL && Ram->Manufacturer == 0) {
    mSmBiosType17.Strings[2] = Vendor;
    Ram->Manufacturer = 3;
  }
  AsciiSPrint (mShengDdrSource, sizeof (mShengDdrSource),
               "DDR: SMEM 603 MR5=0x%02x type=%u channels=%u",
               (UINT32)Info->Mr5, (UINT32)Info->Type, (UINT32)Info->Channels);
  // The clock plan lacks a verified WCK ratio. Type 17 requires MT/s.
  AsciiSPrint (mShengDdrPlan, sizeof (mShengDdrPlan),
               "DDR: maximum enabled clock plan entry %u kHz", Info->MaxPlanKHz);
}
