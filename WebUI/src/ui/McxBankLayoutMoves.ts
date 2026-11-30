/**
 * ABDMCX0X -- McxBankLayoutMoves.ts
 * Drag-and-drop moves: in-bank reorder skipping pins, cross-bank cascade, overflow bank creation
 * and empty-bank compaction. Other mutations live in McxBankLayoutOps.ts.
 */

import {
  emptyRow, getFirstFreeSlot, setBankMuted, setBankName, setBankSoloed, MAX_BANKS, SLOTS_PER_BANK,
  type McxBankLayoutData, type MovePartResult,
} from './McxBankLayout';
import { compactRemovedBankMeta, isRowEmpty } from './McxBankLayoutOps';

const cloneBanks = (banks: Array<Array<number | null>>): Array<Array<number | null>> => banks.map((r) => [...r]);

export function movePart(layout: McxBankLayoutData, fromBank: number, fromSlot: number, toBank: number, toSlot: number): MovePartResult {
  if (fromBank < 0 || fromBank >= layout.bankCount || toBank < 0 || toBank >= layout.bankCount
    || fromSlot < 0 || fromSlot >= SLOTS_PER_BANK || toSlot < 0 || toSlot >= SLOTS_PER_BANK) {
    return { ok: false, reason: 'invalid' };
  }
  const movingPart = layout.banks[fromBank][fromSlot];
  if (movingPart === null) return { ok: false, reason: 'empty' };
  if (layout.pinnedParts.has(movingPart)) return { ok: false, reason: 'source_pinned' };
  if (fromBank === toBank && fromSlot === toSlot) return { ok: false, reason: 'same' };
  const targetPart = layout.banks[toBank][toSlot];
  if (targetPart !== null && layout.pinnedParts.has(targetPart)) return { ok: false, reason: 'target_pinned' };

  const copy = cloneBanks(layout.banks);
  let nextBankCount = layout.bankCount;
  let createdBankIdx: number | null = null;

  if (targetPart === null) {
    copy[fromBank][fromSlot] = null;
    copy[toBank][toSlot] = movingPart;
  } else if (fromBank === toBank) {
    const step = fromSlot < toSlot ? 1 : -1;
    const unpinnedIdx: number[] = [];
    for (let s = fromSlot; s !== toSlot + step; s += step) {
      const pid = copy[fromBank][s];
      if (pid === null || !layout.pinnedParts.has(pid)) unpinnedIdx.push(s);
    }
    const vals = unpinnedIdx.map((s) => copy[fromBank][s]);
    const shifted = [...vals.slice(1), vals[0]];
    unpinnedIdx.forEach((s, k) => { copy[fromBank][s] = shifted[k]; });
  } else {
    copy[fromBank][fromSlot] = null;
    let carry: number | null = movingPart;
    for (let b = toBank; b < MAX_BANKS && carry !== null; ++b) {
      if (b >= nextBankCount) { nextBankCount = b + 1; if (createdBankIdx === null) createdBankIdx = b; }
      const startS = b === toBank ? toSlot : 0;
      for (let s = startS; s < SLOTS_PER_BANK && carry !== null; ++s) {
        const existing = copy[b][s];
        if (existing === null) { copy[b][s] = carry; carry = null; }
        else if (!layout.pinnedParts.has(existing)) { copy[b][s] = carry; carry = existing; }
      }
    }
    if (carry !== null) return { ok: false, reason: 'overflow_blocked' };
  }

  let destBank = toBank;
  let removedEmptyBank = false;
  if (fromBank !== toBank && nextBankCount > 1 && isRowEmpty(copy[fromBank])) {
    copy.splice(fromBank, 1);
    copy.push(emptyRow());
    nextBankCount -= 1;
    removedEmptyBank = true;
    if (destBank > fromBank) destBank -= 1;
    if (createdBankIdx !== null && createdBankIdx > fromBank) createdBankIdx -= 1;
  }
  layout.banks = copy;
  layout.bankCount = nextBankCount;
  layout.activeBank = destBank;
  if (removedEmptyBank) compactRemovedBankMeta(layout, fromBank);
  return { ok: true, destBank, destSlot: toSlot, removedEmptyBank, createdBankIdx };
}

export function movePartToBank(layout: McxBankLayoutData, fromBank: number, fromSlot: number, targetBank: number): MovePartResult {
  if (targetBank === layout.bankCount) {
    if (layout.bankCount >= MAX_BANKS) return { ok: false, reason: 'max_banks' };
    const movingPart = layout.banks[fromBank]?.[fromSlot] ?? null;
    if (movingPart === null) return { ok: false, reason: 'empty' };
    if (layout.pinnedParts.has(movingPart)) return { ok: false, reason: 'source_pinned' };
    const copy = cloneBanks(layout.banks);
    copy[fromBank][fromSlot] = null;
    copy[targetBank] = emptyRow();
    copy[targetBank][0] = movingPart;
    setBankName(layout, targetBank, '');
    setBankMuted(layout, targetBank, false);
    setBankSoloed(layout, targetBank, false);
    let nextBankCount = layout.bankCount + 1;
    let destBank = targetBank;
    let removedEmptyBank = false;
    if (nextBankCount > 1 && isRowEmpty(copy[fromBank])) {
      copy.splice(fromBank, 1);
      copy.push(emptyRow());
      nextBankCount -= 1;
      destBank -= 1;
      removedEmptyBank = true;
    }
    layout.banks = copy;
    layout.bankCount = nextBankCount;
    layout.activeBank = destBank;
    if (removedEmptyBank) compactRemovedBankMeta(layout, fromBank);
    return { ok: true, destBank, destSlot: 0, removedEmptyBank, createdBankIdx: destBank };
  }
  if (targetBank === fromBank) return { ok: false, reason: 'same' };
  const firstFree = getFirstFreeSlot(layout, targetBank);
  return movePart(layout, fromBank, fromSlot, targetBank, firstFree >= 0 ? firstFree : 0);
}
