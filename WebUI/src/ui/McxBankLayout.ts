/**
 * ABDMCX0X -- McxBankLayout.ts
 * Pure 8x8 visual bank layout model: state shape, stable DSP partId 0..63, constants, bank-name and
 * mute/solo helpers (getters and setters) plus the read-only queries shared by every other module.
 * JSON codec: McxBankLayoutJson.ts. Bank/part mutations: McxBankLayoutOps.ts. Moves: McxBankLayoutMoves.ts.
 */

export const MAX_BANKS = 8;
export const SLOTS_PER_BANK = 8;
export const MAX_PARTS = 64;
export const MAX_BANK_NAME_LEN = 20;
export const BANK_LETTERS = ['A', 'B', 'C', 'D', 'E', 'F', 'G', 'H'] as const;
export const BANK_COLOR_VARS = [
  'var(--color-bank-a)', 'var(--color-bank-b)', 'var(--color-bank-c)', 'var(--color-bank-d)',
  'var(--color-bank-e)', 'var(--color-bank-f)', 'var(--color-bank-g)', 'var(--color-bank-h)',
] as const;

export interface McxBankLayoutData {
  bankCount: number;
  activeBank: number;
  banks: Array<Array<number | null>>;
  pinnedParts: Set<number>;
  bankMuteMask: number;
  bankSoloMask: number;
  bankNames: string[];
}

export interface PartLocation { bankIdx: number; slotIdx: number; }
export interface MovePartResult {
  ok: boolean;
  reason?: 'invalid' | 'empty' | 'same' | 'source_pinned' | 'target_pinned' | 'overflow_blocked' | 'max_banks';
  destBank?: number;
  destSlot?: number;
  removedEmptyBank?: boolean;
  createdBankIdx?: number | null;
}

/** Empty slot row; shared with McxBankLayoutJson.ts, McxBankLayoutOps.ts and McxBankLayoutMoves.ts. */
export const emptyRow = (): Array<number | null> => Array<number | null>(SLOTS_PER_BANK).fill(null);
const emptyBankNames = (): string[] => Array<string>(MAX_BANKS).fill('');

export function sanitizeBankName(raw: string): string {
  return String(raw ?? '').replace(/[\x00-\x1F\x7F]/g, '').trim().slice(0, MAX_BANK_NAME_LEN).trim();
}

export function getBankName(layout: McxBankLayoutData, bankIdx: number): string {
  if (bankIdx < 0 || bankIdx >= MAX_BANKS) return '';
  return sanitizeBankName(layout.bankNames?.[bankIdx] ?? '');
}

export function setBankName(layout: McxBankLayoutData, bankIdx: number, rawName: string): string {
  if (bankIdx < 0 || bankIdx >= MAX_BANKS) return '';
  if (!Array.isArray(layout.bankNames) || layout.bankNames.length < MAX_BANKS) {
    const next = emptyBankNames();
    (layout.bankNames ?? []).forEach((v, i) => { if (i < MAX_BANKS) next[i] = v; });
    layout.bankNames = next;
  }
  const clean = sanitizeBankName(rawName);
  layout.bankNames[bankIdx] = clean;
  return clean;
}

export function formatBankDisplayName(layout: McxBankLayoutData, bankIdx: number, bankLabel: string): string {
  const base = `${bankLabel} ${BANK_LETTERS[bankIdx] ?? '?'}`;
  const custom = getBankName(layout, bankIdx);
  return custom ? `${base} · ${custom}` : base;
}

export function removeBankBit(mask: number, removedBankIdx: number): number {
  const lowMask = (1 << removedBankIdx) - 1;
  const highBits = (mask >>> (removedBankIdx + 1)) << removedBankIdx;
  return ((mask & lowMask) | highBits) & 0xFF;
}

export function isBankMuted(layout: McxBankLayoutData, bankIdx: number): boolean {
  if (bankIdx < 0 || bankIdx >= MAX_BANKS) return false;
  return ((layout.bankMuteMask ?? 0) & (1 << bankIdx)) !== 0;
}

export function setBankMuted(layout: McxBankLayoutData, bankIdx: number, muted: boolean): void {
  if (bankIdx < 0 || bankIdx >= MAX_BANKS) return;
  const bit = 1 << bankIdx;
  layout.bankMuteMask = muted ? ((layout.bankMuteMask ?? 0) | bit) & 0xFF : ((layout.bankMuteMask ?? 0) & ~bit) & 0xFF;
}

export function isBankSoloed(layout: McxBankLayoutData, bankIdx: number): boolean {
  if (bankIdx < 0 || bankIdx >= MAX_BANKS) return false;
  return ((layout.bankSoloMask ?? 0) & (1 << bankIdx)) !== 0;
}

export function setBankSoloed(layout: McxBankLayoutData, bankIdx: number, soloed: boolean): void {
  if (bankIdx < 0 || bankIdx >= MAX_BANKS) return;
  const bit = 1 << bankIdx;
  layout.bankSoloMask = soloed ? ((layout.bankSoloMask ?? 0) | bit) & 0xFF : ((layout.bankSoloMask ?? 0) & ~bit) & 0xFF;
}

export function hasAnyBankSoloed(layout: McxBankLayoutData): boolean {
  for (let b = 0; b < layout.bankCount; ++b) {
    if (isBankSoloed(layout, b) && countOccupiedInBank(layout, b) > 0) return true;
  }
  return false;
}

export function createDefaultBankLayout(): McxBankLayoutData {
  const banks = Array.from({ length: MAX_BANKS }, () => emptyRow());
  for (let s = 0; s < SLOTS_PER_BANK; ++s) {
    banks[0][s] = s;
    banks[1][s] = 8 + s;
  }
  const pinnedParts = new Set<number>();
  for (let i = 0; i < 16; ++i) pinnedParts.add(i);
  return { bankCount: 2, activeBank: 0, banks, pinnedParts, bankMuteMask: 0, bankSoloMask: 0, bankNames: emptyBankNames() };
}

export function createSinglePartBankLayout(): McxBankLayoutData {
  const banks = Array.from({ length: MAX_BANKS }, () => emptyRow());
  banks[0][0] = 0;
  const pinnedParts = new Set<number>();
  pinnedParts.add(0);
  return { bankCount: 1, activeBank: 0, banks, pinnedParts, bankMuteMask: 0, bankSoloMask: 0, bankNames: emptyBankNames() };
}

export function formatSlotLabel(bankIdx: number, slotIdx: number): string {
  return `${BANK_LETTERS[bankIdx] ?? '?'}${slotIdx + 1}`;
}

export function defaultChannelForSlot(bankIdx: number, slotIdx: number): number {
  return (bankIdx % 2 === 0) ? (slotIdx + 1) : (slotIdx + 9);
}

export function findPartLocation(layout: McxBankLayoutData, partId: number): PartLocation | null {
  for (let b = 0; b < layout.bankCount; ++b) {
    for (let s = 0; s < SLOTS_PER_BANK; ++s) {
      if (layout.banks[b][s] === partId) return { bankIdx: b, slotIdx: s };
    }
  }
  return null;
}

export function countOccupiedInBank(layout: McxBankLayoutData, bankIdx: number): number {
  const row = layout.banks[bankIdx];
  return row ? row.reduce<number>((acc, cell) => acc + (cell !== null ? 1 : 0), 0) : 0;
}

export function countTotalOccupied(layout: McxBankLayoutData): number {
  let total = 0;
  for (let b = 0; b < layout.bankCount; ++b) total += countOccupiedInBank(layout, b);
  return total;
}

export function getFirstFreeSlot(layout: McxBankLayoutData, bankIdx: number): number {
  const row = layout.banks[bankIdx];
  return row ? row.findIndex((cell) => cell === null) : -1;
}

export function hasPinnedInBank(layout: McxBankLayoutData, bankIdx: number): boolean {
  const row = layout.banks[bankIdx];
  return row ? row.some((pid) => pid !== null && layout.pinnedParts.has(pid)) : false;
}

export function allocateFreePartId(layout: McxBankLayoutData): number | null {
  const used = new Set<number>();
  for (let b = 0; b < layout.bankCount; ++b) {
    for (let s = 0; s < SLOTS_PER_BANK; ++s) {
      const pid = layout.banks[b][s];
      if (pid !== null) used.add(pid);
    }
  }
  for (let id = 0; id < MAX_PARTS; ++id) {
    if (!used.has(id)) return id;
  }
  return null;
}

export function getTopStripPair(activeBank: number, bankCount: number): { leftBank: number; rightBank: number | null } {
  const count = Math.max(1, Math.min(MAX_BANKS, bankCount));
  const act = Math.max(0, Math.min(count - 1, activeBank));
  if (count <= 1) return { leftBank: 0, rightBank: null };
  const pairBase = act - (act % 2);
  if (pairBase + 1 < count) return { leftBank: pairBase, rightBank: pairBase + 1 };
  return { leftBank: act - 1, rightBank: act };
}
