// SPDX-License-Identifier: MIT
// SEC copies only validated, explicitly attributed strings into a GUID HOB.
#ifndef SHENG_IDENTITY_H
#define SHENG_IDENTITY_H

#define SHENG_IDENTITY_GUID { 0x7b6d7ff5, 0xcc5c, 0x4a29, {0xa5,0xa3,0x58,0x9b,0x00,0x7d,0x24,0x8a} }
#define SHENG_IDENTITY_CAPACITY 64U

typedef struct {
  CHAR8 SystemSerial[SHENG_IDENTITY_CAPACITY];
  CHAR8 BoardVersion[SHENG_IDENTITY_CAPACITY];
  CHAR8 BoardSerial[SHENG_IDENTITY_CAPACITY];
  CHAR8 BoardAsset[SHENG_IDENTITY_CAPACITY];
  CHAR8 ChassisVersion[SHENG_IDENTITY_CAPACITY];
  CHAR8 ChassisSerial[SHENG_IDENTITY_CAPACITY];
  CHAR8 ChassisAsset[SHENG_IDENTITY_CAPACITY];
  CHAR8 ChassisSku[SHENG_IDENTITY_CAPACITY];
} SHENG_IDENTITY;

#if defined(SHENG_IDENTITY_CAPTURE)
STATIC BOOLEAN
ShengIdentityPlaceholder (CONST CHAR8 *Value)
{
  CONST CHAR8 *Reject[] = {
    "unknown", "unspecified", "not specified", "not available", "not applicable",
    "not provided", "not set", "none", "null", "n/a", "default", "default string",
    "to be filled by o.e.m.", "to be filled by oem", "system serial number",
    "chassis serial number", "base board serial number", "no asset tag",
    "0123456789abcdef", "123456789", "1234567890"
  };
  for (UINTN I = 0; I < ARRAY_SIZE (Reject); ++I) {
    if (AsciiStriCmp (Value, Reject[I]) == 0) { return TRUE; }
  }
  return FALSE;
}

STATIC VOID
ShengIdentityProperty (CONST VOID *Fdt, INT32 Node, CONST CHAR8 *Name, CHAR8 *Dest)
{
  if (Node < 0) { return; }
  INT32 Length = 0;
  CONST CHAR8 *Value = FdtGetProp (Fdt, Node, Name, &Length);
  if (Value == NULL || Length < 2 || (UINTN)Length > SHENG_IDENTITY_CAPACITY) { return; }

  // FdtGetProp returns a pointer into the original blob. Reject unexpected
  // ranges before looking for the sole terminator or calling string helpers.
  UINTN Total = FdtTotalSize (Fdt);
  UINTN Offset = (UINTN)Value - (UINTN)Fdt;
  if (Offset < 40 || Offset >= Total || (UINTN)Length > Total - Offset) { return; }
  if (Value[Length - 1] != '\0' || Value[0] == ' ' || Value[Length - 2] == ' ') { return; }
  BOOLEAN AllZero = TRUE;
  BOOLEAN AllF = TRUE;
  BOOLEAN HasAlnum = FALSE;
  for (INT32 I = 0; I < Length - 1; ++I) {
    UINT8 C = (UINT8)Value[I];
    if (C < 0x20 || C > 0x7e) { return; }
    if (C != '0') { AllZero = FALSE; }
    if (C != 'f' && C != 'F') { AllF = FALSE; }
    if ((C >= '0' && C <= '9') || (C >= 'A' && C <= 'Z') || (C >= 'a' && C <= 'z')) {
      HasAlnum = TRUE;
    }
  }
  if (!HasAlnum || AllZero || (AllF && Length >= 5) || ShengIdentityPlaceholder (Value)) { return; }
  CopyMem (Dest, Value, (UINTN)Length);
}

STATIC SHENG_IDENTITY
ShengReadIdentity (CONST VOID *Fdt)
{
  SHENG_IDENTITY Id = {0};
  if (Fdt == NULL || ((UINTN)Fdt & 3) || FdtCheckHeader (Fdt) != 0) { return Id; }
  UINTN Total = FdtTotalSize (Fdt);
  if (Total < 40 || Total > SIZE_4MB || (UINTN)Fdt > MAX_UINTN - Total) { return Id; }
  INT32 Root = FdtPathOffset (Fdt, "/");
  if (Root < 0) { return Id; }

  // DTSpec root serial-number identifies the whole device, never its parts.
  ShengIdentityProperty (Fdt, Root, "serial-number", Id.SystemSerial);
  if (!Id.SystemSerial[0]) {
    INT32 System = FdtPathOffset (Fdt, "/sysinfo/smbios/system");
    ShengIdentityProperty (Fdt, System, "serial", Id.SystemSerial);
  }
  INT32 Board = FdtPathOffset (Fdt, "/sysinfo/smbios/baseboard");
  ShengIdentityProperty (Fdt, Board, "version", Id.BoardVersion);
  ShengIdentityProperty (Fdt, Board, "serial", Id.BoardSerial);
  ShengIdentityProperty (Fdt, Board, "asset-tag", Id.BoardAsset);
  INT32 Chassis = FdtPathOffset (Fdt, "/sysinfo/smbios/chassis");
  ShengIdentityProperty (Fdt, Chassis, "version", Id.ChassisVersion);
  ShengIdentityProperty (Fdt, Chassis, "serial", Id.ChassisSerial);
  ShengIdentityProperty (Fdt, Chassis, "asset-tag", Id.ChassisAsset);
  ShengIdentityProperty (Fdt, Chassis, "sku", Id.ChassisSku);
  return Id;
}
#endif
#endif
