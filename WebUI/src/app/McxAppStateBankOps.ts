/**
 * ABDMCX0X -- McxAppStateBankOps.ts
 * Bank layout mutations, part slot allocation/deletion/moves, pinning, and renaming.
 */

import type { McxHostBridge } from '../bridge/McxHostBridge';
import { t } from '../i18n/mcxI18n';
import {
  BANK_LETTERS,
  createDefaultBankLayout,
  findPartLocation,
  formatBankDisplayName,
  formatSlotLabel,
  getBankName,
  hasPinnedInBank,
  MAX_PARTS,
  type McxBankLayoutData,
  removeBankBit,
  setBankName,
} from '../ui/McxBankLayout';
import { movePart, movePartToBank } from '../ui/McxBankLayoutMoves';
import { addBank, addPartInFirstFreeSlot, deletePart, pinBank, togglePin, unpinBank } from '../ui/McxBankLayoutOps';
import { createDefaultPartState, type McxPartUiState } from '../ui/McxMixerConsole';
import { openRenameBankModal } from '../ui/McxRenameBankModal';
import type { McxUiRefs } from './McxAppStateTypes';

export interface McxBankOpsContext {
  partsState: McxPartUiState[];
  bankLayout: McxBankLayoutData;
  performanceMaps: Record<string, any>;
  focusedPart: number;
  refs: McxUiRefs;
  bridge: McxHostBridge;
  preSoloMutedBankMask: number;
  preSoloMutedParts: Set<number>;
  initAllocatedPart(partId: number, defaultChannel: number): void;
  findFirstPlacedPart(preferredBank?: number): number;
  syncBankLayoutToHost(): void;
  refreshPartList(): void;
  syncOpenEditorsToFocusedPart(): void;
  updateLcdLine1(activeVoices?: number): void;
  setLcdLine2(text: string): void;
  clearPreSoloMemory(): void;
}

export function selectBankOp(ctx: McxBankOpsContext, bankIdx: number): void {
  const next = Math.max(0, Math.min(ctx.bankLayout.bankCount - 1, bankIdx));
  if (next === ctx.bankLayout.activeBank) return;
  ctx.bankLayout.activeBank = next;
  const curLoc = findPartLocation(ctx.bankLayout, ctx.focusedPart);
  if (!curLoc || curLoc.bankIdx !== next) ctx.focusedPart = ctx.findFirstPlacedPart(next);
  ctx.syncBankLayoutToHost(); ctx.refreshPartList();
  ctx.refs.stepStrip?.syncFromSequence(ctx.focusedPart, ctx.partsState[ctx.focusedPart]?.sequence);
  ctx.syncOpenEditorsToFocusedPart(); ctx.updateLcdLine1(0);
  ctx.setLcdLine2(formatBankDisplayName(ctx.bankLayout, next, t('mcx.bankLabel')));
}

export function addNewBankOp(ctx: McxBankOpsContext): void {
  const res = addBank(ctx.bankLayout);
  if (!res.ok || res.bankIdx === undefined) return;
  res.allocated.forEach((a) => ctx.initAllocatedPart(a.partId, a.defaultChannel));
  ctx.focusedPart = res.allocated[0].partId;
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.refs.stepStrip?.syncFromSequence(ctx.focusedPart, ctx.partsState[ctx.focusedPart]?.sequence);
  ctx.syncOpenEditorsToFocusedPart();
  ctx.updateLcdLine1(0);
  ctx.setLcdLine2(`${t('mcx.bankLabel')} ${BANK_LETTERS[res.bankIdx]} ${t('mcx.bankCreated')}`);
}

export function addPartAtFirstFreeSlotOp(ctx: McxBankOpsContext, bankIdx: number): void {
  const res = addPartInFirstFreeSlot(ctx.bankLayout, bankIdx);
  if (!res.ok || res.partId === undefined || res.slotIdx === undefined || res.defaultChannel === undefined) return;
  ctx.initAllocatedPart(res.partId, res.defaultChannel);
  ctx.focusedPart = res.partId;
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.refs.stepStrip?.syncFromSequence(ctx.focusedPart, ctx.partsState[ctx.focusedPart]?.sequence);
  ctx.syncOpenEditorsToFocusedPart();
  ctx.updateLcdLine1(0);
  ctx.setLcdLine2(`${formatSlotLabel(bankIdx, res.slotIdx)} · P${String(res.partId + 1).padStart(2, '0')} ${t('mcx.bankAddPart')}`);
}

export function requestDeletePartOp(ctx: McxBankOpsContext, bankIdx: number, slotIdx: number, forceUnpin = false): void {
  const res = deletePart(ctx.bankLayout, bankIdx, slotIdx, { forceUnpin });
  if (!res.ok) {
    if (res.reason === 'last_part') ctx.setLcdLine2(t('mcx.bankDeleteLastBlocked'));
    else if (res.reason === 'pinned') ctx.setLcdLine2(t('mcx.bankMoveBlockedPinned'));
    return;
  }
  if (res.partId !== undefined) {
    const ps = ctx.partsState[res.partId];
    if (ps) { ps.enabled = false; ps.mute = false; ps.solo = false; }
    ctx.preSoloMutedParts.delete(res.partId);
    ctx.bridge.setParam(res.partId, 'partEnabled', 0);
    ctx.bridge.setParam(res.partId, 'partMute', 0);
    ctx.bridge.setParam(res.partId, 'partSolo', 0);
    if (ctx.focusedPart === res.partId) ctx.focusedPart = ctx.findFirstPlacedPart(ctx.bankLayout.activeBank);
  }
  if (res.removedBank) ctx.preSoloMutedBankMask = removeBankBit(ctx.preSoloMutedBankMask, bankIdx);
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.refs.stepStrip?.syncFromSequence(ctx.focusedPart, ctx.partsState[ctx.focusedPart]?.sequence);
  ctx.syncOpenEditorsToFocusedPart();
  ctx.updateLcdLine1(0);
  ctx.setLcdLine2(res.removedBank ? t('mcx.bankRemoved') : t('mcx.bankEmptySlotNotice'));
}

export function movePartSlotOp(ctx: McxBankOpsContext, fromBank: number, fromSlot: number, toBank: number, toSlot: number): void {
  const res = toSlot < 0 ? movePartToBank(ctx.bankLayout, fromBank, fromSlot, toBank) : movePart(ctx.bankLayout, fromBank, fromSlot, toBank, toSlot);
  if (!res.ok) {
    ctx.setLcdLine2(res.reason === 'overflow_blocked' ? t('mcx.bankMoveOverflowBlocked') : t('mcx.bankMoveBlockedPinned'));
    return;
  }
  if (res.removedEmptyBank) ctx.preSoloMutedBankMask = removeBankBit(ctx.preSoloMutedBankMask, fromBank);
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.updateLcdLine1(0);
  const destLabel = formatSlotLabel(res.destBank ?? toBank, res.destSlot ?? Math.max(0, toSlot));
  if (res.createdBankIdx !== null && res.createdBankIdx !== undefined) {
    ctx.setLcdLine2(`${t('mcx.bankMoveOverflowNotice')} ${t('mcx.bankLabel')} ${BANK_LETTERS[res.createdBankIdx]}`);
  } else if (res.removedEmptyBank) {
    ctx.setLcdLine2(`${destLabel} — ${t('mcx.bankRemoved')}`);
  } else {
    ctx.setLcdLine2(`${formatSlotLabel(fromBank, fromSlot)} ${t('mcx.bankMovedNotice')} ${destLabel}`);
  }
}

export function togglePartPinOp(ctx: McxBankOpsContext, partId: number): void {
  const pinned = togglePin(ctx.bankLayout, partId);
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.setLcdLine2(`P${String(partId + 1).padStart(2, '0')} ${pinned ? 'PIN ON' : 'PIN OFF'}`);
}

export function unpinActiveBankOp(ctx: McxBankOpsContext): void {
  const count = unpinBank(ctx.bankLayout, ctx.bankLayout.activeBank);
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.setLcdLine2(`${t('mcx.bankLabel')} ${BANK_LETTERS[ctx.bankLayout.activeBank]}: ${count} ${t('mcx.bankUnpinnedCount')}`);
}

export function togglePinActiveBankOp(ctx: McxBankOpsContext): void {
  const b = ctx.bankLayout.activeBank;
  if (hasPinnedInBank(ctx.bankLayout, b)) {
    const count = unpinBank(ctx.bankLayout, b);
    ctx.syncBankLayoutToHost();
    ctx.refreshPartList();
    ctx.setLcdLine2(`${t('mcx.bankLabel')} ${BANK_LETTERS[b]}: ${count} ${t('mcx.bankUnpinnedCount')}`);
  } else {
    const count = pinBank(ctx.bankLayout, b);
    ctx.syncBankLayoutToHost();
    ctx.refreshPartList();
    ctx.setLcdLine2(`${t('mcx.bankLabel')} ${BANK_LETTERS[b]}: ${count} ${t('mcx.bankPinnedCount')}`);
  }
}

export function openRenameBankDialogOp(ctx: McxBankOpsContext, bankIdx = ctx.bankLayout.activeBank): void {
  if (bankIdx < 0 || bankIdx >= ctx.bankLayout.bankCount) return;
  openRenameBankModal({
    bankIdx,
    currentName: getBankName(ctx.bankLayout, bankIdx),
    onSave: (idx, nextName) => renameBankOp(ctx, idx, nextName),
  });
}

export function renameBankOp(ctx: McxBankOpsContext, bankIdx: number, rawName: string): void {
  if (bankIdx < 0 || bankIdx >= ctx.bankLayout.bankCount) return;
  setBankName(ctx.bankLayout, bankIdx, rawName);
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.setLcdLine2(`${formatBankDisplayName(ctx.bankLayout, bankIdx, t('mcx.bankLabel'))} — ${t('mcx.bankRenamedNotice')}`);
}

export function resetToFactoryLayoutOp(ctx: McxBankOpsContext): void {
  for (let i = 0; i < MAX_PARTS; ++i) ctx.partsState[i] = createDefaultPartState(i);
  ctx.bankLayout = createDefaultBankLayout();
  ctx.performanceMaps = {};
  ctx.clearPreSoloMemory();
  ctx.bridge.clearLocalBankLayoutFallback?.();
  ctx.focusedPart = 0;
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.updateLcdLine1(0);
}
