// SPDX-License-Identifier: MIT
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#define STATIC static
#define CONST const
#define OUT
#define TRUE 1
#define FALSE 0
typedef char CHAR8;
typedef uint8_t BOOLEAN, UINT8;
typedef uint16_t UINT16;
typedef uint32_t UINT32;
static UINT16 ReadUnaligned16(const UINT16 *p) { UINT16 v; memcpy(&v,p,2); return v; }
static UINT32 ReadUnaligned32(const UINT32 *p) { UINT32 v; memcpy(&v,p,4); return v; }
#define SHENG_DDR_CAPTURE 1
#define SHENG_DDR_HOST 1
#include "ShengDdr.h"

static UINT8 smem[SHENG_SMEM_SIZE];
static void w32(UINT8 *p, UINT32 x) { memcpy(p,&x,4); }
static void w16(UINT8 *p, UINT16 x) { memcpy(p,&x,2); }
static UINT8 *make_item(int cached) {
    memset(smem,0,sizeof(smem));
    UINT8 *toc=smem+sizeof(smem)-4096, *part=smem+4096;
    memcpy(toc,"$TOC",4); w32(toc+8,1); w32(toc+32,4096); w32(toc+36,4096);
    w32(toc+44,0xfffefffe); w32(toc+48,32);
    memcpy(part,"$PRT",4); w32(part+12,cached ? 32 : 48+512); w32(part+16,cached ? 4096-32-512 : 4096);
    UINT8 *hdr=part+(cached ? 4096-32 : 32);
    w16(hdr,0xa5a5); w16(hdr+2,603); w32(hdr+4,512);
    UINT8 *d=cached ? hdr-512 : hdr+16;
    d[0]=6; d[1]=9; d[208]=4; d[184]=3;
    w32(d+72,200000); d[76]=1; w32(d+80,2133000); d[84]=1;
    w32(d+88,2300000); d[92]=0;
    memset(d+192,0xff,8); // An invalid firmware pointer must never be followed.
    return d;
}
int main(void) {
    assert(!ShengReadDdr(smem).Valid);
    for (int cached=0;cached<=1;++cached) {
        UINT8 *d=make_item(cached);
        SHENG_DDR_INFO r=ShengReadDdr(smem);
        assert(r.Valid && r.Mr5==6 && r.Type==9 && r.Channels==4 && r.MaxPlanKHz==2133000);
        assert(strcmp(ShengDdrVendor(r.Mr5),"SK hynix")==0);
        d[0]=42; assert(!ShengDdrVendor(ShengReadDdr(smem).Mr5));
        d[184]=15; assert(!ShengReadDdr(smem).Valid);
        d[184]=3; d[208]=9; assert(!ShengReadDdr(smem).Valid);
        d[208]=4; d[1]=5; assert(!ShengReadDdr(smem).Valid);
        d[1]=8; w32(d+80,90000); assert(!ShengReadDdr(smem).Valid);
        w32(d+80,2000000); d[84]=2; assert(!ShengReadDdr(smem).Valid);
        d[84]=1; assert(ShengReadDdr(smem).Valid);
        UINT8 *hdr=cached ? d+512 : d-16;
        w16(hdr+8,300); assert(!ShengReadDdr(smem).Valid);
        w16(hdr+8,600); assert(!ShengReadDdr(smem).Valid);
        w16(hdr+8,0); w32(hdr+4,0xffffffff); assert(!ShengReadDdr(smem).Valid);
        w32(hdr+4,512); w16(hdr+2,402); assert(!ShengReadDdr(smem).Valid);
        const UINT8 *ptr=NULL; UINT32 len=0;
        assert(ShengSmemFindItem(smem,402,&ptr,&len) && ptr==d && len==512);
        w32(smem+sizeof(smem)-4096+32,0xfffffff0); assert(!ShengSmemFindItem(smem,402,&ptr,&len));
    }
    memset(smem,0,sizeof(smem));
    UINT8 *legacy=smem+0xd0+402*16;
    w32(legacy,1); w32(legacy+4,8192); w32(legacy+8,100);
    const UINT8 *p=NULL; UINT32 n=0;
    assert(ShengSmemFindItem(smem,402,&p,&n) && n==100 && p==smem+8192);
    w32(legacy+4,0xfffffff0); assert(!ShengSmemFindItem(smem,402,&p,&n));
    assert(!ShengDdrVendor(0) && !strcmp(ShengDdrVendor(1),"Samsung") && !strcmp(ShengDdrVendor(255),"Micron"));
    puts("SMEM RAM and DDR fixtures passed");
}
