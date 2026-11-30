/**
 * ABDMCX0X -- McxStepStripHandlers.ts
 * Mode change and pad/label click handlers of the 16-Step Hardware Pad Strip.
 */

import type { StepButtonStrip } from '@abdsynths/shared/components/Controls/stepButtonStrip.js';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { t } from '../i18n/mcxI18n';
import { createDefaultBankLayout, formatSlotLabel } from './McxBankLayout';
import type { McxStepStripCallbacks } from './McxStepStrip';
import { DRUM_INSTRUMENTS, getDrumInstrument, midiToNoteName, resolvePadMapping, type StepStripMode } from './McxStepStripHelpers';
import { toggleTrRecStep } from './McxStepStripTrRec';

export interface McxStepStripHandlerContext {
  strip: StepButtonStrip;
  bridge: McxHostBridge;
  cbs: McxStepStripCallbacks;
  partPorta: { enabled: boolean; timeMs: number }[];
  getSelectedDrumNote: () => number;
  getActivePitch: () => number;
  setActiveDrumNote: (note: number) => void;
  refresh: () => void;
}

export function handleModeChange(ctx: McxStepStripHandlerContext, mode: StepStripMode): void {
  const focused = ctx.cbs.getFocusedPart();
  const part = ctx.cbs.getPartsState()[focused];
  const isDrum = part?.kind === 'drum_map';
  const porta = ctx.partPorta[focused];
  const drum = getDrumInstrument(ctx.getSelectedDrumNote());
  const activePitch = ctx.getActivePitch();

  const msgs: Record<string, string> = {
    'part-select': t('mcx.stripModePartSelect'),
    'part-mute': t('mcx.stripModePartMute'),
    'part-solo': t('mcx.stripModePartSolo'),
    'tr-rec': isDrum
      ? `TR-REC DRUM [P${focused + 1}]: ${drum.name} (${drum.code} ${drum.note})`
      : `TR-REC MELODIC [P${focused + 1}]: PITCH ${midiToNoteName(activePitch)} (${activePitch})`,
    'step-mute': isDrum ? `TR-REC DRUM: ${drum.name}` : `TR-REC MELODIC: ${midiToNoteName(activePitch)}`,
    'step-accent': `ACCENT EDIT (P${focused + 1}) — VEL 127`,
    'step-slide': `SLIDE / GLIDE (P${focused + 1}: ${porta.timeMs}ms)`,
  };
  ctx.cbs.setLcdNotice(msgs[mode] || mode);
  ctx.refresh();
}

export function handlePadClick(ctx: McxStepStripHandlerContext, padIdx: number, ev: MouseEvent): void {
  const rawMode = ctx.strip.getMode();
  const mode = (rawMode === 'step-mute' ? 'tr-rec' : rawMode) as StepStripMode;
  const focused = ctx.cbs.getFocusedPart();
  const parts = ctx.cbs.getPartsState();
  const part = parts[focused];

  if (mode === 'part-select' || mode === 'part-mute' || mode === 'part-solo') {
    const layout = ctx.cbs.getBankLayout?.() ?? createDefaultBankLayout();
    const mapping = resolvePadMapping(layout, padIdx);
    if (mapping.bankIdx === null || mapping.partId === null) return;
    const pid = mapping.partId;
    const slotTag = formatSlotLabel(mapping.bankIdx, mapping.slotIdx);
    if (mode === 'part-select') {
      if (ev.shiftKey) ctx.cbs.onToggleMute(pid);
      else { ctx.cbs.setFocusedPart(pid); ctx.cbs.setLcdNotice(`FOCUSED ${slotTag} · P${String(pid + 1).padStart(2, '0')}`); }
    } else if (mode === 'part-solo') {
      ctx.cbs.onToggleSolo?.(pid);
      ctx.cbs.setLcdNotice(`${slotTag} · P${String(pid + 1).padStart(2, '0')} ${parts[pid]?.solo ? 'SOLO ON' : 'SOLO OFF'}`);
    } else {
      ctx.cbs.onToggleMute(pid);
      ctx.cbs.setLcdNotice(`${slotTag} · P${String(pid + 1).padStart(2, '0')} ${parts[pid]?.mute ? 'MUTED' : 'UNMUTED'}`);
    }
  } else if (part) {
    const res = toggleTrRecStep(part, focused, padIdx, ctx.getSelectedDrumNote(), ctx.getActivePitch(), mode);
    part.sequence = res.seq;
    ctx.bridge.setPartPattern(focused, res.seq);
    ctx.cbs.onPatternChange?.(focused, res.seq);
    if (res.auditionNote !== null) {
      ctx.cbs.onPreviewNote?.(focused, res.auditionNote, res.auditionVel);
    }
    ctx.cbs.setLcdNotice(res.notice);
  }
  ctx.refresh();
}

export function handlePadLabelClick(ctx: McxStepStripHandlerContext, padIdx: number): void {
  const rawMode = ctx.strip.getMode();
  const mode = (rawMode === 'step-mute' ? 'tr-rec' : rawMode) as StepStripMode;
  const focused = ctx.cbs.getFocusedPart();
  const part = ctx.cbs.getPartsState()[focused];

  if (mode === 'tr-rec' && part?.kind === 'drum_map') {
    const curIdx = DRUM_INSTRUMENTS.findIndex((d) => d.note === ctx.getSelectedDrumNote());
    const nextDrum = DRUM_INSTRUMENTS[(curIdx + 1) % DRUM_INSTRUMENTS.length];
    ctx.setActiveDrumNote(nextDrum.note);
    ctx.cbs.onPreviewNote?.(focused, nextDrum.note, 100);
    ctx.cbs.setLcdNotice(`TR-REC DRUM SELECT: ${nextDrum.name} (${nextDrum.code} ${nextDrum.note})`);
  } else if (mode === 'step-slide') {
    const cur = ctx.partPorta[focused];
    cur.timeMs = cur.timeMs >= 300 ? 30 : cur.timeMs + 45;
    ctx.bridge.setParam(focused, 'portaTimeMs', cur.timeMs);
    ctx.cbs.setLcdNotice(`P${focused + 1} PORTAMENTO TIME: ${cur.timeMs} ms`);
  } else {
    const layout = ctx.cbs.getBankLayout?.() ?? createDefaultBankLayout();
    const mapping = resolvePadMapping(layout, padIdx);
    if (mapping.bankIdx !== null && mapping.partId !== null) {
      ctx.cbs.setFocusedPart(mapping.partId);
      ctx.cbs.setLcdNotice(`FOCUSED ${formatSlotLabel(mapping.bankIdx, mapping.slotIdx)} · P${String(mapping.partId + 1).padStart(2, '0')}`);
      ctx.refresh();
    }
  }
}
