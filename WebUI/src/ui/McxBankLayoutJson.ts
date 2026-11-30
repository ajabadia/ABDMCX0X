/**
 * ABDMCX0X -- McxBankLayoutJson.ts
 * JSON codec for McxBankLayoutData: banks, 64-bit pin mask, mute/solo masks and bank names.
 * Model and helpers live in McxBankLayout.ts; bank/part mutations in McxBankLayoutOps.ts and moves in
 * McxBankLayoutMoves.ts.
 */

import {
  createDefaultBankLayout, emptyRow, sanitizeBankName, MAX_BANKS, MAX_PARTS, SLOTS_PER_BANK,
  type McxBankLayoutData,
} from './McxBankLayout';

export function serializeBankLayoutJson(layout: McxBankLayoutData): string {
  const bankCount = Math.max(1, Math.min(MAX_BANKS, layout.bankCount));
  const activeBank = Math.max(0, Math.min(bankCount - 1, layout.activeBank));
  const banks = Array.from({ length: bankCount }, (_, b) =>
    Array.from({ length: SLOTS_PER_BANK }, (_, s) => layout.banks[b]?.[s] ?? -1),
  );
  const words = [0, 0, 0, 0];
  layout.pinnedParts.forEach((pid) => {
    if (pid >= 0 && pid < MAX_PARTS) words[Math.floor(pid / 16)] |= (1 << (pid % 16));
  });
  const bankMuteMask = (layout.bankMuteMask ?? 0) & 0xFF;
  const bankSoloMask = (layout.bankSoloMask ?? 0) & 0xFF;
  const bankNames = Array.from({ length: bankCount }, (_, b) => sanitizeBankName(layout.bankNames?.[b] ?? ''));
  return JSON.stringify({ bankCount, activeBank, banks, pinnedMask64: words, bankMuteMask, bankSoloMask, bankNames });
}

export function deserializeBankLayoutJson(jsonText: string | undefined): McxBankLayoutData {
  if (!jsonText) return createDefaultBankLayout();
  try {
    const parsed = JSON.parse(jsonText);
    if (!parsed || !Array.isArray(parsed.banks) || parsed.banks.length === 0) return createDefaultBankLayout();
    const bankCount = Math.max(1, Math.min(MAX_BANKS, Number(parsed.bankCount ?? parsed.banks.length) || parsed.banks.length));
    const banks = Array.from({ length: MAX_BANKS }, () => emptyRow());
    const seen = new Set<number>();
    for (let b = 0; b < Math.min(bankCount, parsed.banks.length); ++b) {
      const srcRow = parsed.banks[b];
      if (!Array.isArray(srcRow)) continue;
      for (let s = 0; s < Math.min(SLOTS_PER_BANK, srcRow.length); ++s) {
        const pid = Number(srcRow[s]);
        if (Number.isInteger(pid) && pid >= 0 && pid < MAX_PARTS && !seen.has(pid)) {
          seen.add(pid);
          banks[b][s] = pid;
        }
      }
    }
    const pinnedParts = new Set<number>();
    if (Array.isArray(parsed.pinnedMask64)) {
      for (let w = 0; w < Math.min(4, parsed.pinnedMask64.length); ++w) {
        const word = Number(parsed.pinnedMask64[w] ?? 0) & 0xFFFF;
        for (let bit = 0; bit < 16; ++bit) {
          if ((word & (1 << bit)) !== 0) pinnedParts.add(w * 16 + bit);
        }
      }
    } else {
      for (let i = 0; i < 16; ++i) pinnedParts.add(i);
    }
    const bankMuteMask = Math.max(0, Math.min(255, Number(parsed.bankMuteMask ?? 0) || 0)) & 0xFF;
    const bankSoloMask = Math.max(0, Math.min(255, Number(parsed.bankSoloMask ?? 0) || 0)) & 0xFF;
    const bankNames = Array<string>(MAX_BANKS).fill('');
    if (Array.isArray(parsed.bankNames)) {
      for (let b = 0; b < Math.min(MAX_BANKS, parsed.bankNames.length); ++b) {
        bankNames[b] = sanitizeBankName(String(parsed.bankNames[b] ?? ''));
      }
    }
    return {
      bankCount,
      activeBank: Math.max(0, Math.min(bankCount - 1, Number(parsed.activeBank ?? 0) || 0)),
      banks,
      pinnedParts,
      bankMuteMask,
      bankSoloMask,
      bankNames,
    };
  } catch {
    return createDefaultBankLayout();
  }
}
