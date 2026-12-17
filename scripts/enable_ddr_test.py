#!/usr/bin/env python3
"""Prepare an isolated, read-only DDR experiment in the 12 GiB build tree."""
from pathlib import Path
import shutil
import sys

root = Path(sys.argv[1])
pkg = root / 'Silicon/Silicium/SiliciumPkg'
include = Path(__file__).resolve().parents[1] / 'Include'
sec = pkg / 'Sec/Sec.c'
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
    for path in (sec, dxe, inf):
        path.with_name(path.name + '.daily').replace(path)
    sys.exit(0)
assert len(sys.argv) == 2
for name in ('ShengDdr.h', 'ShengSmem.h'):
    shutil.copy2(include / name, sec.parent / name)
for name in ('ShengDdr.h', 'ShengDdrSmbios.h'):
    shutil.copy2(include / name, dxe.parent / name)
shutil.copy2(root / 'Silicon/Qualcomm/QcomPkg/Include/Protocol/DDRDetails.h', sec.parent / 'DDRDetails.h')
# SEC can read the same SMEM window used by sheng's memory-map fallback. Pass
# just the scalar snapshot into DXE after the normal HOB list is ready.
patch(sec, [
    ('#include "Sec.h"', '''#include "Sec.h"
#include <Library/BaseLib.h>
#include "DDRDetails.h"
#define SHENG_DDR_CAPTURE 1
#include "ShengDdr.h"
STATIC_ASSERT (sizeof (ddr_details_entry) == SHENG_DDR_HEADER_SIZE, "DDR size");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, ddr_freq_tbl) == SHENG_DDR_PLAN_OFFSET, "DDR start");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, ddr_freq_tbl.num_ddr_freqs) == SHENG_DDR_COUNT_OFFSET, "DDR rows");
STATIC_ASSERT (OFFSET_OF (ddr_details_entry, num_channels) == SHENG_DDR_CH_OFFSET, "DDR channels");'''),
    ('  PlatformInitialize ();', '''  PlatformInitialize ();
  SHENG_DDR_INFO DdrInfo = ShengReadDdr ((CONST UINT8 *)(UINTN)SHENG_SMEM_BASE);'''),
    ('  // Pass on what the previous stage handed over', '''  EFI_GUID DdrGuid = SHENG_DDR_GUID;
  BuildGuidDataHob (&DdrGuid, &DdrInfo, sizeof (DdrInfo));

  // Pass on what the previous stage handed over'''),
])
patch(inf, [('[LibraryClasses]\n', '[LibraryClasses]\n  HobLib\n')])
patch(dxe, [('#include "ShengHardwareInfo.h"', '''#define SHENG_DDR_TEST 1
#include "ShengDdrSmbios.h"
#include "ShengHardwareInfo.h"''')])
