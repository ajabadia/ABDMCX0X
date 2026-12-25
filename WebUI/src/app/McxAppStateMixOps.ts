/**
 * ABDMCX0X -- McxAppStateMixOps.ts
 * Live mute/solo state transitions for banks and parts, including pre-solo memory.
 */

import type { McxHostBridge } from '../bridge/McxHostBridge';
import { t } from '../i18n/mcxI18n';
import {
  formatBankDisplayName,
  isBankMuted,
  isBankSoloed,
  type McxBankLayoutData,
  setBankMuted,
  setBankSoloed,
} from '../ui/McxBankLayout';
import type { McxPartUiState } from '../ui/McxMixerConsole';
import type { McxUiRefs } from './McxAppStateTypes';

export interface McxMixOpsContext {
  partsState: McxPartUiState[];
  bankLayout: McxBankLayoutData;
  refs: McxUiRefs;
  bridge: McxHostBridge;
  preSoloMutedBankMask: number;
  preSoloMutedParts: Set<number>;
  syncBankLayoutToHost(): void;
  refreshPartList(): void;
  syncOpenEditorsToFocusedPart(): void;
  notifyPartMetadataChanged(idx: number): void;
  setLcdLine2(text: string): void;
}

export function clearAllSolosOp(ctx: McxMixOpsContext): void {
  ctx.bankLayout.bankSoloMask = 0;
  for (let b = 0; b < ctx.bankLayout.bankCount; ++b) {
    if ((ctx.preSoloMutedBankMask & (1 << b)) !== 0) setBankMuted(ctx.bankLayout, b, true);
  }
  ctx.preSoloMutedBankMask = 0;
  ctx.partsState.forEach((ps, i) => {
    if (ps.solo) { ps.solo = false; ctx.bridge.setParam(i, 'partSolo', 0); }
    if (ps.enabled !== false && ctx.preSoloMutedParts.has(i)) {
      ps.mute = true;
      ctx.bridge.setParam(i, 'partMute', 1);
    }
  });
  ctx.preSoloMutedParts.clear();
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.syncOpenEditorsToFocusedPart();
  ctx.setLcdLine2(t('mcx.allSolosCleared'));
}

export function toggleLiveMuteBankOp(ctx: McxMixOpsContext, bankIdx: number, immediate = false): void {
  if (bankIdx < 0 || bankIdx >= ctx.bankLayout.bankCount) return;
  if (!immediate && ctx.refs.queueBankMute?.(bankIdx)) return;
  const nextMuted = !isBankMuted(ctx.bankLayout, bankIdx);
  setBankMuted(ctx.bankLayout, bankIdx, nextMuted);
  const bit = 1 << bankIdx;
  if (nextMuted) {
    ctx.preSoloMutedBankMask &= ~bit;
    setBankSoloed(ctx.bankLayout, bankIdx, false);
  }
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  const statusTxt = nextMuted ? t('mcx.bankMutedStatus') : t('mcx.bankActiveStatus');
  ctx.setLcdLine2(`${formatBankDisplayName(ctx.bankLayout, bankIdx, t('mcx.bankLabel'))}: ${statusTxt}`);
}

export function toggleLiveSoloBankOp(ctx: McxMixOpsContext, bankIdx: number): void {
  if (bankIdx < 0 || bankIdx >= ctx.bankLayout.bankCount) return;
  const nextSolo = !isBankSoloed(ctx.bankLayout, bankIdx);
  const bit = 1 << bankIdx;
  if (nextSolo) {
    if (isBankMuted(ctx.bankLayout, bankIdx)) {
      ctx.preSoloMutedBankMask |= bit;
      setBankMuted(ctx.bankLayout, bankIdx, false);
    }
    setBankSoloed(ctx.bankLayout, bankIdx, true);
  } else {
    setBankSoloed(ctx.bankLayout, bankIdx, false);
    if ((ctx.preSoloMutedBankMask & bit) !== 0) {
      ctx.preSoloMutedBankMask &= ~bit;
      setBankMuted(ctx.bankLayout, bankIdx, true);
    }
  }
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  const statusTxt = nextSolo ? t('mcx.bankSoloStatus') : t('mcx.bankActiveStatus');
  ctx.setLcdLine2(`${formatBankDisplayName(ctx.bankLayout, bankIdx, t('mcx.bankLabel'))}: ${statusTxt}`);
}

export function clearAllBankMutesOp(ctx: McxMixOpsContext): void {
  ctx.bankLayout.bankMuteMask = 0;
  ctx.preSoloMutedBankMask = 0;
  ctx.syncBankLayoutToHost();
  ctx.refreshPartList();
  ctx.setLcdLine2(t('mcx.allBankMutesCleared'));
}

export function togglePartMuteOp(ctx: McxMixOpsContext, partIdx: number, immediate = false): void {
  const ps = ctx.partsState[partIdx];
  if (!ps) return;
  if (!immediate && ctx.refs.queuePartMute?.(partIdx)) return;
  const nextMuted = !ps.mute;
  ps.mute = nextMuted;
  ctx.bridge.setParam(partIdx, 'partMute', nextMuted ? 1 : 0);
  if (nextMuted) {
    ctx.preSoloMutedParts.delete(partIdx);
    if (ps.solo) {
      ps.solo = false;
      ctx.bridge.setParam(partIdx, 'partSolo', 0);
    }
  }
  ctx.notifyPartMetadataChanged(partIdx);
}

export function togglePartSoloOp(ctx: McxMixOpsContext, partIdx: number): void {
  const ps = ctx.partsState[partIdx];
  if (!ps) return;
  const nextSolo = !ps.solo;
  if (nextSolo) {
    if (ps.mute) {
      ctx.preSoloMutedParts.add(partIdx);
      ps.mute = false;
      ctx.bridge.setParam(partIdx, 'partMute', 0);
    }
    ps.solo = true;
    ctx.bridge.setParam(partIdx, 'partSolo', 1);
  } else {
    ps.solo = false;
    ctx.bridge.setParam(partIdx, 'partSolo', 0);
    if (ctx.preSoloMutedParts.delete(partIdx)) {
      ps.mute = true;
      ctx.bridge.setParam(partIdx, 'partMute', 1);
    }
  }
  ctx.notifyPartMetadataChanged(partIdx);
}
