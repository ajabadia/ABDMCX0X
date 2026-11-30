/**
 * ABDMCX0X -- McxBankLayoutOps.ts
 * Bank layout mutations: add/delete parts and pins, empty-bank compaction.
 * Read-only model in McxBankLayout.ts, JSON codec in McxBankLayoutJson.ts, drag/drop in McxBankLayoutMoves.ts.
 */

import {
  allocateFreePartId, countTotalOccupied, defaultChannelForSlot, emptyRow, getFirstFreeSlot, removeBankBit,
  setBankMuted, setBankName, setBankSoloed, MAX_BANKS, SLOTS_PER_BANK,
  type McxBankLayoutData,
} from './McxBankLayout';

/** Shared with McxBankLayoutMoves.ts. */
export const isRowEmpty = (row: Array<number | null>): boolean => row.every((cell) => cell === null);

/** Shared with McxBankLayoutMoves.ts. */
export function compactRemovedBankMeta(layout: McxBankLayoutData, bankIdx: number): void {
  if (!Array.isArray(layout.bankNames)) layout.bankNames = Array<string>(MAX_BANKS).fill('');
  layout.bankNames.splice(bankIdx, 1);
  while (layout.bankNames.length < MAX_BANKS) layout.bankNames.push('');
  layout.bankNames.length = MAX_BANKS;
  layout.bankMuteMask = removeBankBit(layout.bankMuteMask ?? 0, bankIdx);
  layout.bankSoloMask = removeBankBit(layout.bankSoloMask ?? 0, bankIdx);
}

export function addBank(layout: McxBankLayoutData): { ok: boolean; reason?: 'max_banks' | 'max_parts'; bankIdx?: number; allocated: Array<{ partId: number; slotIdx: number; defaultChannel: number }> } {
  if (layout.bankCount >= MAX_BANKS) return { ok: false, reason: 'max_banks', allocated: [] };
  const newBankIdx = layout.bankCount;
  const allocated: Array<{ partId: number; slotIdx: number; defaultChannel: number }> = [];
  layout.bankCount += 1;
  layout.banks[newBankIdx] = emptyRow();
  setBankName(layout, newBankIdx, '');
  setBankMuted(layout, newBankIdx, false);
  setBankSoloed(layout, newBankIdx, false);
  for (let s = 0; s < SLOTS_PER_BANK; ++s) {
    const pid = allocateFreePartId(layout);
    if (pid === null) break;
    layout.banks[newBankIdx][s] = pid;
    layout.pinnedParts.delete(pid);
    allocated.push({ partId: pid, slotIdx: s, defaultChannel: defaultChannelForSlot(newBankIdx, s) });
  }
  if (allocated.length === 0) {
    layout.bankCount -= 1;
    return { ok: false, reason: 'max_parts', allocated: [] };
  }
  layout.activeBank = newBankIdx;
  return { ok: true, bankIdx: newBankIdx, allocated };
}

export function addPartInFirstFreeSlot(layout: McxBankLayoutData, bankIdx: number): { ok: boolean; reason?: 'bank_full' | 'max_parts'; partId?: number; slotIdx?: number; defaultChannel?: number } {
  const slotIdx = getFirstFreeSlot(layout, bankIdx);
  if (slotIdx < 0) return { ok: false, reason: 'bank_full' };
  const partId = allocateFreePartId(layout);
  if (partId === null) return { ok: false, reason: 'max_parts' };
  layout.banks[bankIdx][slotIdx] = partId;
  layout.pinnedParts.delete(partId);
  return { ok: true, partId, slotIdx, defaultChannel: defaultChannelForSlot(bankIdx, slotIdx) };
}

export function deletePart(layout: McxBankLayoutData, bankIdx: number, slotIdx: number, opts?: { forceUnpin?: boolean }): { ok: boolean; reason?: 'empty' | 'last_part' | 'pinned'; partId?: number; removedBank?: boolean } {
  const pid = layout.banks[bankIdx]?.[slotIdx] ?? null;
  if (pid === null) return { ok: false, reason: 'empty' };
  if (countTotalOccupied(layout) <= 1) return { ok: false, reason: 'last_part', partId: pid };
  if (layout.pinnedParts.has(pid) && !opts?.forceUnpin) return { ok: false, reason: 'pinned', partId: pid };

  layout.pinnedParts.delete(pid);
  layout.banks[bankIdx][slotIdx] = null;
  let removedBank = false;
  if (layout.bankCount > 1 && isRowEmpty(layout.banks[bankIdx])) {
    layout.banks.splice(bankIdx, 1);
    layout.banks.push(emptyRow());
    layout.bankCount -= 1;
    compactRemovedBankMeta(layout, bankIdx);
    if (layout.activeBank > bankIdx) layout.activeBank -= 1;
    if (layout.activeBank >= layout.bankCount) layout.activeBank = layout.bankCount - 1;
    removedBank = true;
  }
  return { ok: true, partId: pid, removedBank };
}

export function togglePin(layout: McxBankLayoutData, partId: number): boolean {
  if (layout.pinnedParts.has(partId)) { layout.pinnedParts.delete(partId); return false; }
  layout.pinnedParts.add(partId);
  return true;
}

export function unpinBank(layout: McxBankLayoutData, bankIdx: number): number {
  const row = layout.banks[bankIdx];
  if (!row) return 0;
  let count = 0;
  for (const pid of row) {
    if (pid !== null && layout.pinnedParts.delete(pid)) ++count;
  }
  return count;
}

export function pinBank(layout: McxBankLayoutData, bankIdx: number): number {
  const row = layout.banks[bankIdx];
  if (!row) return 0;
  let count = 0;
  for (const pid of row) {
    if (pid !== null && !layout.pinnedParts.has(pid)) {
      layout.pinnedParts.add(pid);
      ++count;
    }
  }
  return count;
}

export function areAllPinnedInBank(layout: McxBankLayoutData, bankIdx: number): boolean {
  const row = layout.banks[bankIdx];
  if (!row) return false;
  let occupied = 0;
  for (const pid of row) {
    if (pid === null) continue;
    ++occupied;
    if (!layout.pinnedParts.has(pid)) return false;
  }
  return occupied > 0;
}
