// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
static uint32_t base, enabled, lut[40];
static uint32_t MmioRead32(uint32_t a) {
    if (a == base) return enabled;
    assert(a >= base+0x100 && a < base+0x1a0 && !(a & 3));
    return lut[(a-base-0x100)/4];
}
#include "ShengCppcRatings.h"
#define OPP(n) ((1u<<30) | (n))
#define BOOST(n) (OPP(n) | (1u<<16))
int main(void) {
    const unsigned lo[] = {16,26,31}, normal[] = {87,141,154}, hi[] = {105,146,166};
    assert(!ShengCppcNominal(3,5952,31872));
    for (unsigned d=0; d<3; ++d) {
        base = 0x17d91000u + 4096*d;
        unsigned low = lo[d]*192, high = hi[d]*192;
        enabled=1; lut[0]=OPP(lo[d]); lut[1]=OPP(normal[d]);
        lut[2]=BOOST(hi[d]); lut[3]=OPP(hi[d]);
        assert(ShengCppcNominal(d,low,high)==normal[d]*192);
        assert(!ShengCppcNominal(d,low,high+192));
        assert(!ShengCppcNominal(d,low+192,high));
        lut[2]=OPP(hi[d]); assert(ShengCppcNominal(d,low,high)==high);
        lut[2]=OPP(lo[d]); assert(!ShengCppcNominal(d,low,high));
        lut[2]=~0u; assert(!ShengCppcNominal(d,low,high));
        lut[2]=BOOST(hi[d]); lut[1]=BOOST(normal[d]); assert(!ShengCppcNominal(d,low,high));
        lut[1]=OPP(normal[d]); enabled=0; assert(!ShengCppcNominal(d,low,high));
        enabled=~0u; assert(!ShengCppcNominal(d,low,high));
    }
    puts("PASS: all three EPSS domains, boost and non-boost bins, invalid tables");
}
