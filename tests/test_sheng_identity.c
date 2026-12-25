// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#define AsciiStriCmp _stricmp
#else
#include <strings.h>
#define AsciiStriCmp strcasecmp
#endif
#define CopyMem memcpy
#define STATIC static
#define VOID void
#define CONST const
#define TRUE 1
#define FALSE 0
#define SIZE_4MB 0x400000U
#define MAX_UINTN UINTPTR_MAX
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
typedef uint8_t UINT8, BOOLEAN;
typedef char CHAR8;
typedef uintptr_t UINTN;
typedef int32_t INT32;

// The FdtLib stub exposes only the permitted node/property pairs.
enum { ROOT, SYSTEM, BOARD, CHASSIS };
static const char *paths[] = { "/", "/sysinfo/smbios/system",
    "/sysinfo/smbios/baseboard", "/sysinfo/smbios/chassis" };
static const char *keys[][4] = { {"serial-number"}, {"serial"},
    {"version", "serial", "asset-tag"}, {"version", "serial", "asset-tag", "sku"} };
static struct {
    uint32_t header[10];
    char values[4][4][96];
} fdt;
static INT32 lengths[4][4], missing = -1;
static int bad_header;
static UINTN total = sizeof(fdt);
static int FdtCheckHeader(const void *p) { assert(p == &fdt); return bad_header; }
static UINTN FdtTotalSize(const void *p) { assert(p == &fdt); return total; }
static INT32 FdtPathOffset(const void *p, const char *path) {
    assert(p == &fdt);
    for (INT32 i = 0; i < 4; ++i)
        if (!strcmp(path, paths[i])) return i == missing ? -1 : i;
    assert(0); return -1;
}
static const void *FdtGetProp(const void *p, INT32 n, const char *name, INT32 *len) {
    assert(p == &fdt && n >= 0 && n < 4 && n != missing);
    for (int k = 0; k < 4; ++k) {
        if (!keys[n][k] || strcmp(keys[n][k], name)) continue;
        *len = lengths[n][k];
        return *len ? fdt.values[n][k] : NULL;
    }
    assert(0); return NULL;
}
#define SHENG_IDENTITY_CAPTURE 1
#include "ShengIdentity.h"
_Static_assert(sizeof(SHENG_IDENTITY) == 512, "Unexpected identity HOB size");

static void set(int n, int k, const char *s) {
    size_t len = strlen(s) + 1;
    assert(len <= sizeof(fdt.values[n][k]));
    memcpy(fdt.values[n][k], s, len);
    lengths[n][k] = (INT32)len;
}
static void expect_empty(const void *p) {
    SHENG_IDENTITY value = ShengReadIdentity(p), empty = {0};
    assert(!memcmp(&value, &empty, sizeof(value)));
}
int main(void) {
    expect_empty(&fdt);
    set(ROOT, 0, "Device-1");
    set(SYSTEM, 0, "System-2");
    expect_empty(NULL);
    expect_empty((const char *)&fdt + 1);
    bad_header = 1; expect_empty(&fdt); bad_header = 0;
    missing = ROOT; expect_empty(&fdt); missing = -1;
    total = 39; expect_empty(&fdt);
    total = SIZE_4MB + 1; expect_empty(&fdt);
    total = 42; expect_empty(&fdt); // both properties cross or start beyond the blob
    total = sizeof(fdt);
    SHENG_IDENTITY id = ShengReadIdentity(&fdt);
    assert(!strcmp(id.SystemSerial, "Device-1"));
    assert(!id.BoardSerial[0] && !id.ChassisSerial[0]);
    set(ROOT, 0, "UNKNOWN");
    set(BOARD, 0, "Rev 1.2"); set(BOARD, 1, "Board-3"); set(BOARD, 2, "Asset-4");
    set(CHASSIS, 0, "R5"); set(CHASSIS, 1, "Enclosure-6");
    set(CHASSIS, 2, "Case-7"); set(CHASSIS, 3, "Model-8");
    id = ShengReadIdentity(&fdt);
    assert(!strcmp(id.SystemSerial, "System-2"));
    assert(!strcmp(id.BoardVersion, "Rev 1.2") && !strcmp(id.BoardSerial, "Board-3"));
    assert(!strcmp(id.BoardAsset, "Asset-4") && !strcmp(id.ChassisVersion, "R5"));
    assert(!strcmp(id.ChassisSerial, "Enclosure-6") && !strcmp(id.ChassisAsset, "Case-7"));
    assert(!strcmp(id.ChassisSku, "Model-8"));
    missing = BOARD;
    id = ShengReadIdentity(&fdt);
    assert(!id.BoardVersion[0] && !id.BoardSerial[0] && !id.BoardAsset[0] && id.ChassisSku[0]);
    missing = -1;
    memset(lengths, 0, sizeof(lengths));
    const char *reject[] = {"", " ", " abc", "abc ", "Bad\t", "abc\x80",
        "Not Specified", "Default String", "To Be Filled By O.E.M.", "N/A",
        "00000000", "fFfFfFfF", "-----", "0123456789ABCDEF"};
    for (size_t i = 0; i < ARRAY_SIZE(reject); ++i) {
        set(BOARD, 1, reject[i]); expect_empty(&fdt);
    }
    memcpy(fdt.values[BOARD][1], "A\0B", 4);
    lengths[BOARD][1] = 4; expect_empty(&fdt);
    lengths[BOARD][1] = -1; expect_empty(&fdt);
    memset(fdt.values[BOARD][1], 'x', 64);
    lengths[BOARD][1] = 64; expect_empty(&fdt);
    fdt.values[BOARD][1][64] = 0;
    lengths[BOARD][1] = 65; expect_empty(&fdt);
    fdt.values[BOARD][1][63] = 0;
    lengths[BOARD][1] = 64;
    id = ShengReadIdentity(&fdt);
    assert(strlen(id.BoardSerial) == 63);
    puts("FDT identity source isolation and invalid property tests passed");
}
