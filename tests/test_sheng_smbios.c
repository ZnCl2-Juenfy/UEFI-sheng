// SPDX-License-Identifier: MIT
// Run with the exact packed SMBIOS types and string arrays from the build.
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#define STATIC static
#define CONST const
#define VOID void
#define IN
#define OUT
#define BIT2 4
#define BIT3 8
#define BIT5 32
#define BIT7 128
#define AsciiStrCmp strcmp
#define AsciiStrnLenS strnlen
#define OFFSET_OF offsetof
#define ARRAY_SIZE(x) (sizeof(x) / sizeof((x)[0]))
typedef char CHAR8;
typedef uint8_t UINT8;
typedef uint16_t UINT16, EFI_SMBIOS_HANDLE;
typedef uint32_t UINT32;
typedef uint64_t UINT64;
typedef struct { UINT8 bytes[16]; } GUID;
#include "SmBiosTableLib.h"
typedef SMBIOS_STRUCTURE EFI_SMBIOS_TABLE_HEADER;
static EFI_SMBIOS_TYPE1 mSmBiosType1;
static EFI_SMBIOS_TYPE2 mSmBiosType2;
static EFI_SMBIOS_TYPE3 mSmBiosType3;
static EFI_SMBIOS_TYPE4 mSmBiosType4;
static EFI_SMBIOS_TYPE7 mSmBiosType7_L1I, mSmBiosType7_L1D, mSmBiosType7_L2, mSmBiosType7_L3;
static EFI_SMBIOS_TYPE17 mSmBiosType17;
static EFI_SMBIOS_TYPE19 mSmBiosType19;
static void RegisterTable(EFI_SMBIOS_TABLE_HEADER *, CHAR8 **, UINT16 *);
#include "ShengHardwareInfo.h"

static SHENG_IDENTITY id;
static int missing, stage, mask;
static void check(CHAR8 **strings, UINT8 index, const char *expected) {
    if (!*expected) { assert(index == 0); return; }
    assert(index > 0 && index <= 6 && strings[index-1]);
    assert(strcmp(strings[index-1], expected) == 0);
}
static void RegisterTable(EFI_SMBIOS_TABLE_HEADER *h, CHAR8 **s, UINT16 *out) {
    unsigned count = 0;
    while (s[count]) { assert(count < 20 && *s[count]); ++count; }
    switch (h->Type) {
    case 1:
        assert(stage++ == 0 && !out && count == 5);
        check(s, mSmBiosType1.Table.SerialNumber, "");
        check(s, mSmBiosType1.Table.SKUNumber, "SKU");
        check(s, mSmBiosType1.Table.Family, "Family");
        break;
    case 3: {
        SMBIOS_TABLE_TYPE3 *c = (void *)h;
        assert(stage++ == 1 && h->Length == 22 && out && count <= 5);
        check(s, c->Version, id.ChassisVersion);
        check(s, c->SerialNumber, id.ChassisSerial);
        check(s, c->AssetTag, id.ChassisAsset);
        check(s, ((UINT8 *)c)[21], id.ChassisSku);
        if (!missing) *out = 0x347;
        break;
    }
    case 2: {
        SMBIOS_TABLE_TYPE2 *b = (void *)h;
        assert(stage++ == 2 && h->Length == 15 && !out && count <= 6);
        assert(b->ChassisHandle == (missing ? 0xffff : 0x347));
        check(s, b->LocationInChassis, "Mainboard");
        check(s, b->Version, id.BoardVersion);
        check(s, b->SerialNumber, id.BoardSerial);
        check(s, b->AssetTag, id.BoardAsset);
        break;
    }
    case 8: {
        SMBIOS_TABLE_TYPE8 *p = (void *)h;
        assert(h->Length == 9 && count == 1 && p->ExternalConnectorType == 0x23 && p->PortType == 16);
        check(s, p->ExternalReferenceDesignator, "USB Type-C");
        mask |= 1;
        break;
    }
    case 41: {
        SMBIOS_TABLE_TYPE41 *d = (void *)h;
        assert(h->Length == 11 && count == 1 && d->ReferenceDesignation == 1);
        assert(d->SegmentGroupNum == 0xffff && d->BusNum == 255 && d->DevFuncNum == 255);
        assert(d->DeviceTypeInstance == 1);
        if (d->DeviceType == 0x83) { check(s, 1, "Qualcomm Adreno 740"); mask |= 2; }
        else if (d->DeviceType == 0x87) { check(s, 1, "Qualcomm Aqstic"); mask |= 4; }
        else { assert(d->DeviceType == 0x90); check(s, 1, "Qualcomm UFS Host Controller"); mask |= 8; }
        break;
    }
    case 11:
        assert(count == ((SMBIOS_TABLE_TYPE11 *)h)->StringCount);
        break;
    default: assert(0);
    }
}
int main(void) {
    mSmBiosType1.Table.Hdr.Type = 1;
    mSmBiosType2.Table.Hdr.Type = 2;
    mSmBiosType3.Table.Hdr.Type = 3;
    CHAR8 *system[] = {"Xiaomi", "Sheng", "Pad", "Not Specified", "SKU", "Family"};
    memcpy(mSmBiosType1.Strings, system, sizeof(system));
    mSmBiosType2.Strings[0] = mSmBiosType3.Strings[0] = "Xiaomi";
    mSmBiosType2.Strings[1] = "Pad";
    ShengRegisterSystem();
    assert(stage == 3 && !strcmp(mSmBiosType1.Strings[5], "Family"));
    for (unsigned bits = 0; bits < 256; bits++) {
        missing = bits & 128;
        stage = 1;
        memset(&id, 0, sizeof(id));
        CHAR8 *fields[] = {id.BoardVersion, id.BoardSerial, id.BoardAsset, id.ChassisVersion,
                           id.ChassisSerial, id.ChassisAsset, id.ChassisSku};
        for (unsigned j = 0; j < ARRAY_SIZE(fields); j++)
            if (bits & (1u << j)) fields[j][0] = (char)('A' + j);
        ShengRegisterEnclosure(&id);
        assert(stage == 3);
    }
    mSmBiosType4.Table.CoreCount = mSmBiosType4.Table.EnabledCoreCount = mSmBiosType4.Table.ThreadCount = 8;
    mSmBiosType4.Strings[5] = "SM8550";
    ShengUpdateHardwareInfo();
    assert(mSmBiosType4.Table.MaxSpeed == 3187 && mSmBiosType4.Table.CoreCount2 == 8 &&
           mSmBiosType4.Table.ThreadCount2 == 8 && mSmBiosType4.Table.EnabledCoreCount2 == 8);
    assert(mSmBiosType7_L1I.Table.InstalledSize.Size == 288 && mSmBiosType7_L1D.Table.InstalledSize.Size == 288);
    assert(mSmBiosType7_L2.Table.InstalledSize.Size == 3456 && mSmBiosType7_L3.Table.InstalledSize.Size == 8192);
    ShengRegisterPeripherals();
    ShengRegisterOemStrings();
    assert(mask == 15);
    puts("SMBIOS record lengths, string combinations, handles and onboard devices passed");
}
