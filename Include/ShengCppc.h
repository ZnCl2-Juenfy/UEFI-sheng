// SPDX-License-Identifier: MIT
// Windows CPPC trial. Install a separate SSDT, leaving the base DSDT intact.
#include <Protocol/AcpiTable.h>
#include "ShengCppcAml.h"

STATIC EFI_STATUS
ShengInstallCppc (VOID)
{
  STATIC BOOLEAN Installed = FALSE;
  EFI_GUID Guid = EFI_ACPI_TABLE_PROTOCOL_GUID;
  EFI_ACPI_TABLE_PROTOCOL *Tables = NULL;
  EFI_PHYSICAL_ADDRESS Nvs = 0;
  UINTN Key;
  UINT64 Features, Rate;
  if (Installed) { return EFI_ALREADY_STARTED; }
  __asm__ volatile ("mrs %0, id_aa64pfr0_el1" : "=r" (Features));
  __asm__ volatile ("mrs %0, cntfrq_el0" : "=r" (Rate));
  if (((Features >> 44) & 15) != 1 || Rate != 19200000) { return EFI_UNSUPPORTED; }
  EFI_STATUS Status = gBS->LocateProtocol (&Guid, NULL, (VOID **)&Tables);
  if (EFI_ERROR (Status)) { return Status; }
  UINT8 *Table = AllocateCopyPool (sizeof (mShengCppcAml), mShengCppcAml);
  if (Table == NULL) { return EFI_OUT_OF_RESOURCES; }
  Status = gBS->AllocatePages (AllocateAnyPages, EfiACPIMemoryNVS, 1, &Nvs);
  if (!EFI_ERROR (Status)) {
    // One isolated page for unused Desired and Limited slots in autonomous
    // mode. No hardware register is writable via this SSDT. Only the AMU
    // counters supply feedback. SM8550Perf retains all clock/thermal control.
    ZeroMem ((VOID *)(UINTN)Nvs, EFI_PAGE_SIZE);
    STATIC_ASSERT (ARRAY_SIZE (mShengCppcOffsets) == 16, "CPPC slot count");
    for (UINTN I = 0; I < ARRAY_SIZE (mShengCppcOffsets); ++I) {
      UINT64 Address = Nvs + I * sizeof (UINT32);
      CopyMem (Table + mShengCppcOffsets[I], &Address, sizeof (Address));
    }
    Table[9] = 0;
    Table[9] = CalculateCheckSum8 (Table, sizeof (mShengCppcAml));
    Status = Tables->InstallAcpiTable (Tables, Table, sizeof (mShengCppcAml), &Key);
    if (EFI_ERROR (Status)) {
      gBS->FreePages (Nvs, 1);
    } else {
      Installed = TRUE;
    }
  }
  FreePool (Table);
  return Status;
}
