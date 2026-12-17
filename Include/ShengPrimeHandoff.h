// SPDX-License-Identifier: MIT
// SM8550 Prime only. The caller provides MmioRead32/MmioWrite32 or host mocks.
#ifndef SHENG_PRIME_HANDOFF_H
#define SHENG_PRIME_HANDOFF_H
#include "SharkyBootConfig.h"

#define SHENG_PRIME_BASE  0x17D93000u
#define SHENG_PRIME_VOTE  (SHENG_PRIME_BASE + 0x320u)
#define SHENG_PRIME_LUT   (SHENG_PRIME_BASE + 0x100u)
#define SHENG_TSENS0      0x0C271000u

static inline sharky_u32 ShengPrimeWindowsPath (const char *Path)
{
  if (Path == NULL) { return 0; }
  if (*Path == '\\') { Path++; }
  return SharkyStrCaseEq (Path, "EFI\\Microsoft\\Boot\\bootmgfw.efi");
}

/* Only a stock, enabled domain with a terminated LUT matching the 12GB
 * sheng's X3 bin. Use the same row decoding and duplicate sentinel as
 * SM8550Perf. Never program a clock, voltage or LUT entry directly. */
static inline void ShengPrimeHandoff (void)
{
  sharky_u32 Enabled = MmioRead32 (SHENG_PRIME_BASE);
  if (Enabled == 0xffffffffu || !(Enabled & 1u)) { return; }
  sharky_u32 Prev = 0;
  for (sharky_u32 I = 0; I < 40u; ++I) {
    sharky_u32 Row = MmioRead32 (SHENG_PRIME_LUT + I * 4u);
    if (Row == 0xffffffffu) { return; }
    sharky_u32 Khz = (Row >> 30) ? (Row & 255u) * 19200u : 300000u;
    if (Khz < 300000u || Khz < Prev || Khz > 3187200u) { return; }
    if (Prev == Khz) {
      if (Khz != 3187200u || I < 2u) { return; }
      sharky_u32 Target = I - 1u;
      if (MmioRead32 (SHENG_PRIME_VOTE) >= Target) { return; }
      /* TSENS0 channels 13..15 cover CPU7. Skip on stale, invalid, or hot
       * readings. 80 C leaves 10 C below the driver's first mitigation trip. */
      for (sharky_u32 S = 13; S <= 15; ++S) {
        sharky_u32 Status = MmioRead32 (SHENG_TSENS0 + 0xa0u + S * 4u);
        if (!(Status & (1u << 21)) || (Status & 0xfffu) >= 800u) { return; }
      }
      MmioWrite32 (SHENG_PRIME_VOTE, Target);
      return;
    }
    Prev = Khz;
  }
}
#endif
