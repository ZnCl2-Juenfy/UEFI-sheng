// SPDX-License-Identifier: MIT
// Read only the stock frequency LUT. Never change an EPSS vote or voltage.
#ifndef SHENG_CPPC_RATINGS_H
#define SHENG_CPPC_RATINGS_H
#include "SharkyBootConfig.h"

// Return the highest non-boost performance in 100 kHz units. The terminal
// duplicate is a sentinel, not another indication of boost eligibility.
static inline sharky_u32 ShengCppcNominal (sharky_u32 Domain, sharky_u32 Low, sharky_u32 High)
{
  if (Domain >= 3 || Low == 0 || High < Low) { return 0; }
  sharky_u32 Base = 0x17D91000u + Domain * 0x1000u;
  sharky_u32 Enable = MmioRead32 (Base);
  if (Enable == 0xffffffffu || !(Enable & 1u)) { return 0; }
  sharky_u32 Prev = 0, Normal = 0;
  for (sharky_u32 I = 0; I < 40; ++I) {
    sharky_u32 Row = MmioRead32 (Base + 0x100u + 4u * I);
    if (Row == 0xffffffffu) { return 0; }
    sharky_u32 Perf = (Row >> 30) ? (Row & 255u) * 192u : 3000u;
    if (Perf < Prev || Perf > High || (!I && Perf != Low)) { return 0; }
    if (Perf == Prev) { return (I >= 2 && Prev == High && Normal > Low) ? Normal : 0; }
    if (((Row >> 16) & 7u) != 1u) { Normal = Perf; }
    Prev = Perf;
  }
  return 0;
}
#endif
