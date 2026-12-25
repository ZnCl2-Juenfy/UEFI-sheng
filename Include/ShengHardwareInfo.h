// SPDX-License-Identifier: MIT
// Included after the generic and Qualcomm SMBIOS helpers have run.
#include "ShengIdentity.h"

// A missing field must not terminate the string pack before a later field.
STATIC UINT8
ShengAppendField (CHAR8 **Pack, UINT8 *Count, CHAR8 *Text)
{
  if (Text == NULL || Text[0] == '\0' ||
      AsciiStrnLenS (Text, SHENG_IDENTITY_CAPACITY) == SHENG_IDENTITY_CAPACITY) {
    return 0;
  }
  Pack[*Count] = Text;
  ++*Count;
  Pack[*Count] = NULL;
  return *Count;
}

STATIC VOID
ShengRegisterEnclosure (SHENG_IDENTITY *Id)
{
  SMBIOS_TABLE_TYPE2 *Board = &mSmBiosType2.Table;
  SMBIOS_TABLE_TYPE3 *Case = &mSmBiosType3.Table;
  EFI_SMBIOS_HANDLE Handle = SMBIOS_HANDLE_INVALID;
  CHAR8 *Strings[6] = {mSmBiosType3.Strings[0], NULL};
  UINT8 Count = 1;
  Case->Version = ShengAppendField (Strings, &Count, Id->ChassisVersion);
  Case->SerialNumber = ShengAppendField (Strings, &Count, Id->ChassisSerial);
  Case->AssetTag = ShengAppendField (Strings, &Count, Id->ChassisAsset);
  // SMBIOS 3.8: the SKU index immediately follows the variable-length array.
  Case->ContainedElementCount = 0;
  Case->ContainedElementRecordLength = 0;
  Case->Hdr.Length = OFFSET_OF (SMBIOS_TABLE_TYPE3, ContainedElements) + 1;
  ((UINT8 *)Case)[Case->Hdr.Length - 1] = ShengAppendField (Strings, &Count, Id->ChassisSku);
  RegisterTable ((EFI_SMBIOS_TABLE_HEADER *)Case, Strings, &Handle);

  Board->ChassisHandle = Handle;
  Board->NumberOfContainedObjectHandles = 0;
  Board->Hdr.Length = OFFSET_OF (SMBIOS_TABLE_TYPE2, ContainedObjectHandles);
  Count = 2;
  Board->LocationInChassis = ShengAppendField (mSmBiosType2.Strings, &Count, "Mainboard");
  Board->Version = ShengAppendField (mSmBiosType2.Strings, &Count, Id->BoardVersion);
  Board->SerialNumber = ShengAppendField (mSmBiosType2.Strings, &Count, Id->BoardSerial);
  Board->AssetTag = ShengAppendField (mSmBiosType2.Strings, &Count, Id->BoardAsset);
  RegisterTable ((EFI_SMBIOS_TABLE_HEADER *)Board, mSmBiosType2.Strings, NULL);
}

STATIC VOID
ShengRegisterSystem (VOID)
{
  SHENG_IDENTITY Empty = {0};
  SHENG_IDENTITY *Id = &Empty;
#if defined(SHENG_DDR_TEST)
  EFI_GUID Guid = SHENG_IDENTITY_GUID;
  VOID *Hob = GetFirstGuidHob (&Guid);
  if (Hob != NULL && GET_GUID_HOB_DATA_SIZE (Hob) == sizeof (*Id)) {
    Id = GET_GUID_HOB_DATA (Hob);
  }
#endif
  // Use a local string array so the Qualcomm cleanup still owns slot 5.
  CHAR8 *Strings[7] = {mSmBiosType1.Strings[0], mSmBiosType1.Strings[1],
    mSmBiosType1.Strings[2], mSmBiosType1.Strings[4], mSmBiosType1.Strings[5], NULL};
  UINT8 Count = 5;
  mSmBiosType1.Table.SKUNumber = 4;
  mSmBiosType1.Table.Family = 5;
  mSmBiosType1.Table.SerialNumber = ShengAppendField (Strings, &Count, Id->SystemSerial);
  RegisterTable ((EFI_SMBIOS_TABLE_HEADER *)&mSmBiosType1.Table, Strings, NULL);
  ShengRegisterEnclosure (Id);
}

STATIC VOID
ShengRegisterOnboard (UINT8 Type, CHAR8 *Name)
{
  CHAR8 *Strings[] = {Name, NULL};
  SMBIOS_TABLE_TYPE41 Device = {0};
  Device.Hdr.Type = SMBIOS_TYPE_ONBOARD_DEVICES_EXTENDED_INFORMATION;
  Device.Hdr.Length = sizeof (Device);
  Device.ReferenceDesignation = 1;
  Device.DeviceType = BIT7 | Type;
  Device.DeviceTypeInstance = 1;
  // These SoC devices have no PCI segment, bus or device/function address.
  Device.SegmentGroupNum = 0xFFFF;
  Device.BusNum = 0xFF;
  Device.DevFuncNum = 0xFF;
  RegisterTable ((EFI_SMBIOS_TABLE_HEADER *)&Device, Strings, NULL);
}

STATIC VOID
ShengRegisterPeripherals (VOID)
{
  CHAR8 *Strings[] = {"USB Type-C", NULL};
  SMBIOS_TABLE_TYPE8 Port = {0};
  Port.Hdr.Type = SMBIOS_TYPE_PORT_CONNECTOR_INFORMATION;
  Port.Hdr.Length = sizeof (Port);
  Port.ExternalReferenceDesignator = 1;
  Port.ExternalConnectorType = PortConnectorTypeUsbTypeC;
  Port.PortType = PortTypeUsb;
  RegisterTable ((EFI_SMBIOS_TABLE_HEADER *)&Port, Strings, NULL);
  ShengRegisterOnboard (OnBoardDeviceExtendedTypeVideo, "Qualcomm Adreno 740");
  ShengRegisterOnboard (OnBoardDeviceExtendedTypeSound, "Qualcomm Aqstic");
  ShengRegisterOnboard (0x10, "Qualcomm UFS Host Controller");
}

STATIC VOID
ShengCacheSize (SMBIOS_TABLE_TYPE7 *Cache, UINT16 KiB)
{
  Cache->InstalledSize.Size     = KiB;
  Cache->MaximumCacheSize.Size  = KiB;
  Cache->InstalledSize2.Size    = KiB;
  Cache->MaximumCacheSize2.Size = KiB;
}

STATIC VOID
ShengUpdateHardwareInfo (VOID)
{
  SMBIOS_TABLE_TYPE4 *Cpu = &mSmBiosType4.Table;
  Cpu->SerialNumber = 0;
  Cpu->AssetTag = 0;
  Cpu->PartNumber = 4;
  mSmBiosType4.Strings[3] = mSmBiosType4.Strings[5];
  Cpu->SocketType = 5;
  mSmBiosType4.Strings[4] = "Soldered SoC";
  mSmBiosType4.Strings[5] = NULL;
  Cpu->ProcessorFamily2 = ProcessorFamilyARMv9;
  Cpu->CoreCount2 = Cpu->CoreCount;
  Cpu->EnabledCoreCount2 = Cpu->EnabledCoreCount;
  Cpu->ThreadCount2 = Cpu->ThreadCount;
  Cpu->ProcessorUpgrade = ProcessorUpgradeNone;
  // ProcessorId is MIDR, not SMCCC_ARCH_SOC_ID. AArch64, multicore, XN, DVFS.
  Cpu->ProcessorCharacteristics = BIT2 | BIT3 | BIT5 | BIT7;
  Cpu->Status = 0x41;
  Cpu->MaxSpeed = 3187;
  if (Cpu->CurrentSpeed > Cpu->MaxSpeed) { Cpu->CurrentSpeed = 0; }

  // Per-package capacities. Count the A510 pair's shared L2 and DSU L3 once.
  // scripts/sheng_pptt.py checks these totals against Resources/sheng.dtb.
  ShengCacheSize (&mSmBiosType7_L1I.Table, 288);
  ShengCacheSize (&mSmBiosType7_L1D.Table, 288);
  ShengCacheSize (&mSmBiosType7_L2.Table, 3456);
  ShengCacheSize (&mSmBiosType7_L3.Table, 8192);

  SMBIOS_TABLE_TYPE17 *Ram = &mSmBiosType17.Table;
  mSmBiosType17.Strings[0] = "Onboard Memory";
  mSmBiosType17.Strings[1] = "LPDDR5X";
  // The Qualcomm helper uses raw MR5 codes. They are not JEP106 module IDs.
  // Keep any known manufacturer text, never synthesize a part or serial number.
  if (mSmBiosType17.Strings[2] == NULL ||
      AsciiStrCmp (mSmBiosType17.Strings[2], "Not Specified") == 0) {
    Ram->Manufacturer = 0;
    mSmBiosType17.Strings[2] = NULL;
  }
  Ram->ModuleManufacturerID = 0;
#if defined(SHENG_DDR_TEST)
  ShengApplyDdrInfo (Ram);
#endif
  Ram->SerialNumber = 0;
  Ram->AssetTag = 0;
  Ram->PartNumber = 0;
  Ram->FirmwareVersion = 0;
  mSmBiosType17.Strings[3] = NULL;
  Ram->TotalWidth = 64;
  Ram->DataWidth = 64;
#if defined(SHENG_DDR_TEST)
  // One non-removable memory device. Four channels do not imply four slots.
  mSmBiosType16.Table.NumberOfMemoryDevices = 1;
  Ram->FormFactor = MemoryFormFactorChip;
  Ram->DeviceSet = 0;
  mSmBiosType17.Strings[0] = ShengDdrLocator (Ram);
#else
  Ram->FormFactor = MemoryFormFactorRowOfChips;
#endif
  Ram->MemoryType = MemoryTypeLpddr5;
  Ram->TypeDetail.Unknown = 0;
  Ram->TypeDetail.Synchronous = 1;
  Ram->TypeDetail.Unbuffered = 1;
  Ram->MemoryOperatingModeCapability.Bits.Unknown = 0;
  Ram->MemoryOperatingModeCapability.Bits.VolatileMemory = 1;
  Ram->CacheSize = 0;
  // One logical soldered array. The controller is not the DRAM vendor.
  Ram->MemorySubsystemControllerManufacturerID = 0;
  mSmBiosType19.Table.PartitionWidth = 1;
}

STATIC VOID
ShengRegisterOemStrings (VOID)
{
  CHAR8 *Strings[] = {
    "Platform: Xiaomi sheng / Qualcomm SM8550 (Kailua)",
    "CPU: 3x Cortex-A510, 2x Cortex-A715, 2x Cortex-A710",
    "CPU: 1x Cortex-X3 (Prime)",
    "EPSS maximum OPP (MHz): 2016 / 2803.2 / 3187.2",
    "GPU: Qualcomm Adreno 740 (integrated, shared system memory)",
    "Memory: LPDDR5X, 64-bit, onboard",
#if defined(SHENG_DDR_TEST)
    mShengDdrSource,
    mShengDdrVendor,
    mShengDdrPlan,
    mShengDdrRows,
    mShengDdrRate,
#endif
    "Panel: Xiaomi Pad 6S Pro 12.4, 3048 x 2032, dual DSI",
    "Storage interface: UFS",
    "Wireless: Qualcomm WCN7850",
    NULL
  };
  SMBIOS_TABLE_TYPE11 Oem = { { SMBIOS_TYPE_OEM_STRINGS, sizeof (SMBIOS_TABLE_TYPE11), 0 }, ARRAY_SIZE (Strings) - 1 };
  RegisterTable ((EFI_SMBIOS_TABLE_HEADER *)&Oem, Strings, NULL);
}
