// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static uint32_t MmioRead32(uint32_t address);
static void MmioWrite32(uint32_t address, uint32_t value);
#include "ShengPrimeHandoff.h"

static uint32_t enabled, vote, writes, lut[40], temp[3];
static uint32_t MmioRead32(uint32_t a) {
    if (a == SHENG_PRIME_BASE) return enabled;
    if (a == SHENG_PRIME_VOTE) return vote;
    if (a >= SHENG_PRIME_LUT && a < SHENG_PRIME_LUT + sizeof(lut)) return lut[(a-SHENG_PRIME_LUT)/4];
    assert(a >= 0x0c2710d4 && a <= 0x0c2710dc);
    return temp[(a-0x0c2710d4)/4];
}
static void MmioWrite32(uint32_t a, uint32_t v) {
    assert(a == 0x17d93320 && v == 20);
    vote = v;
    writes++;
}
static void reset(void) {
    enabled = 1; vote = 19; writes = 0;
    memset(lut,0,sizeof(lut));
    for (unsigned i=0; i<20; ++i) lut[i] = (1u<<30) | (16u+i*7u);
    lut[20] = lut[21] = (1u<<30) | (1u<<16) | 166u;
    for (unsigned i=0; i<3; ++i) temp[i] = (1u<<21) | 650u;
}
#define SKIP(change) do { reset(); change; ShengPrimeHandoff(); assert(!writes); } while(0)
int main(void) {
    assert(ShengPrimeWindowsPath("\\EFI\\Microsoft\\Boot\\bootmgfw.efi"));
    assert(ShengPrimeWindowsPath("efi\\microsoft\\boot\\BOOTMGFW.EFI"));
    assert(!ShengPrimeWindowsPath(NULL));
    assert(!ShengPrimeWindowsPath("\\EFI\\Boot\\bootaa64.efi"));
    assert(!ShengPrimeWindowsPath("\\EFI\\Boot\\grubaa64.efi"));
    reset(); ShengPrimeHandoff(); assert(writes == 1 && vote == 20);
    ShengPrimeHandoff(); assert(writes == 1);
    SKIP(enabled=0); SKIP(enabled=~0u); SKIP(vote=~0u);
    SKIP(lut[3]=~0u); SKIP(lut[4]=lut[3]); SKIP(lut[4]=lut[1]);
    SKIP(lut[20]++); SKIP(lut[21]=0); SKIP(lut[20]=lut[21]=(1u<<30)|154u);
    for (unsigned i=0;i<3;++i) {
        SKIP(temp[i]=0); SKIP(temp[i]=(1u<<21)|800u); SKIP(temp[i]=~0u);
    }
    puts("PASS: Windows path, stock Prime vote, LUT, thermal and no-write guards");
    return 0;
}
