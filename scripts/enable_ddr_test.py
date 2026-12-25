#!/usr/bin/env python3
"""Prepare read-only DDR inventory in the target build tree."""
from pathlib import Path
import shutil
import sys

root = Path(sys.argv[1])
pkg = root / 'Silicon/Silicium/SiliciumPkg'
include = Path(__file__).resolve().parents[1] / 'Include'
sec = pkg / 'Sec/Sec.c'
sec_inf = sec.parent / 'Sec.inf'
dxe = pkg / 'Drivers/SmBiosTableDxe/SmBiosTable.c'
inf = dxe.parent / 'SmBiosTableDxe.inf'


def patch(path, edits):
    s = path.read_text()
    for before, after in edits:
        assert s.count(before) == 1, (path, before)
        s = s.replace(before, after)
    backup = path.with_name(path.name + '.daily')
    assert not backup.exists()
    shutil.copy2(path, backup)
    path.write_text(s)


if sys.argv[2:] == ['--restore']:
    for path in (sec, sec_inf, dxe, inf):
        path.with_name(path.name + '.daily').replace(path)
    sys.exit(0)
assert len(sys.argv) == 2
for name in ('ShengDdr.h', 'ShengSmem.h', 'ShengIdentity.h'):
    shutil.copy2(include / name, sec.parent / name)
for name in ('ShengDdr.h', 'ShengDdrSmbios.h'):
    shutil.copy2(include / name, dxe.parent / name)
shutil.copy2(root / 'Silicon/Qualcomm/QcomPkg/Include/Protocol/DDRDetails.h', sec.parent / 'DDRDetails.h')
# SEC can read the same SMEM window used by sheng's memory-map fallback. Pass
# just the scalar snapshot into DXE after the normal HOB list is ready.
patch(sec_inf, [('[LibraryClasses]\n', '[LibraryClasses]\n  FdtLib\n')])
patch(sec, [
    ('#include "Sec.h"', '''#include "Sec.h"
#include <Library/BaseLib.h>
#include <Library/FdtLib.h>
#define SHENG_IDENTITY_CAPTURE 1
#include "ShengIdentity.h"
#include "DDRDetails.h"
#define SHENG_DDR_CAPTURE 1
#include "ShengDdr.h"
STATIC_ASSERT (DDR_DETAILS_STRUCT_VERSION == 0x70000, "DDR version");
STATIC_ASSERT (DDR_INFO_SMEM_END == SHENG_DDR_V7_SIZE, "DDR SMEM size");
STATIC_ASSERT (sizeof (SHENG_DDR_INFO) % 8 == 0, "DDR HOB alignment");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, manufacturer_id) == 0, "DDR MR5");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, device_type) == 1, "DDR type");
STATIC_ASSERT (DDR_TYPE_LPDDR5 == 8 && DDR_TYPE_LPDDR5X == 9, "DDR types");
STATIC_ASSERT (sizeof (struct ddr_freq_table) == 8, "DDR stride");
STATIC_ASSERT (OFFSET_OF (struct ddr_freq_table, enable) == 4, "DDR enable");
STATIC_ASSERT (SHENG_DDR_PLAN_OFFSET + 8 * SHENG_DDR_ROWS == SHENG_DDR_COUNT_OFFSET, "DDR slots");
STATIC_ASSERT (sizeof (ddr_details_entry) == SHENG_DDR_HEADER_SIZE, "DDR size");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, ddr_freq_tbl) == SHENG_DDR_PLAN_OFFSET, "DDR start");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, ddr_freq_tbl.num_ddr_freqs) == SHENG_DDR_COUNT_OFFSET, "DDR rows");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, num_channels) == SHENG_DDR_CH_OFFSET, "DDR channels");
STATIC_ASSERT (DDR_REGIONS_ENTRY_SMEM_OFFSET + OFFSET_OF (DDR_REGIONS_ENTRY, ddr_rank0_size) == SHENG_DDR_RANK0_OFFSET, "DDR rank 0");
STATIC_ASSERT (DDR_REGIONS_ENTRY_SMEM_OFFSET + OFFSET_OF (DDR_REGIONS_ENTRY, ddr_rank1_size) == SHENG_DDR_RANK1_OFFSET, "DDR rank 1");
STATIC_ASSERT (sizeof (((DDR_REGIONS_ENTRY *)0)->ddr_rank0_size) == sizeof (UINT64), "DDR rank 0 width");
STATIC_ASSERT (sizeof (((DDR_REGIONS_ENTRY *)0)->ddr_rank1_size) == sizeof (UINT64), "DDR rank 1 width");'''),
    ('  PlatformInitialize ();', '''  PlatformInitialize ();
  SHENG_DDR_INFO DdrInfo = ShengReadDdr ((CONST UINT8 *)(UINTN)SHENG_SMEM_BASE);
  SHENG_IDENTITY Identity = ShengReadIdentity ((CONST VOID *)(UINTN)gSecEntryArg0);'''),
    ('  // Pass on what the previous stage handed over', '''  EFI_GUID DdrGuid = SHENG_DDR_GUID;
  BuildGuidDataHob (&DdrGuid, &DdrInfo, sizeof (DdrInfo));
  EFI_GUID IdGuid = SHENG_IDENTITY_GUID;
  BuildGuidDataHob (&IdGuid, &Identity, sizeof (Identity));

  // Pass on what the previous stage handed over'''),
])
patch(inf, [('[LibraryClasses]\n', '[LibraryClasses]\n  HobLib\n')])
patch(dxe, [
    ('STATIC EFI_SMBIOS_PROTOCOL *mSmBiosProtocol = NULL;',
     'STATIC EFI_SMBIOS_HANDLE mShengRamHandle = SMBIOS_HANDLE_PI_RESERVED;\n'
     'STATIC EFI_SMBIOS_PROTOCOL *mSmBiosProtocol = NULL;'),
    ('mSmBiosType17.Strings, NULL);', 'mSmBiosType17.Strings, &mShengRamHandle);'),
    ('  RegisterSmBiosTables ();', '  RegisterSmBiosTables ();\n  ShengRegisterChannels (mShengRamHandle);'),
    ('#include "ShengHardwareInfo.h"', '''#define SHENG_DDR_TEST 1
#include "ShengDdrSmbios.h"
#include "ShengHardwareInfo.h"''')])
