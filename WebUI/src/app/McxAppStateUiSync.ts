/**
 * ABDMCX0X -- McxAppStateUiSync.ts
 * LCD, part initialization, editor sync, transport, and focus helpers for McxAppState.
 */

import type { McxHostBridge, McxSystemSettingsDto } from '../bridge/McxHostBridge';
import { t } from '../i18n/mcxI18n';
import { findPartLocation, formatSlotLabel, type McxBankLayoutData } from '../ui/McxBankLayout';
import { createDefaultPartState, type McxPartUiState } from '../ui/McxMixerConsole';
import { syncPianoRollPart } from './McxPianoRollSync';
import type { McxUiRefs } from './McxAppStateTypes';

export interface McxUiSyncContext {
  partsState: McxPartUiState[];
  bankLayout: McxBankLayoutData;
  focusedPart: number;
  isRecording: boolean;
  globalSettings: McxSystemSettingsDto;
  refs: McxUiRefs;
  bridge: McxHostBridge;
  updateLcdLine1(activeVoices?: number): void;
  setLcdLine2(text: string): void;
  refreshPartList(): void;
  syncBankLayoutToHost(): void;
  syncArpModalForPart(idx: number): void;
  syncPianoRollForPart(idx: number): void;
  syncOpenEditorsToFocusedPart(): void;
  syncFocusedKeyboardPlayableNotes(): void;
}

export function initAllocatedPartOp(ctx: McxUiSyncContext, partId: number, defaultChannel: number): void {
  ctx.partsState[partId] = {
    ...createDefaultPartState(Math.max(16, partId)),
    enabled: true, midiChannel: defaultChannel, midiInPortIndex: 0, midiPortIndex: 0,
  };
  ctx.bridge.setParam(partId, 'partEnabled', 1);
  ctx.bridge.setParam(partId, 'partMidiChannel', defaultChannel);
  ctx.bridge.setParam(partId, 'partMidiInPort', 0);
  ctx.bridge.setParam(partId, 'partMidiPort', 0);
  ctx.bridge.setParam(partId, 'routeMode', 0);
  ctx.bridge.setParam(partId, 'partKind', 0);
  ctx.bridge.setParam(partId, 'partMute', 0);
  ctx.bridge.setParam(partId, 'partSolo', 0);
  ctx.bridge.setPartPresetName(partId, 'Init Tone');
}

export function syncOpenEditorsToFocusedPartOp(ctx: McxUiSyncContext): void {
  const idx = ctx.focusedPart, ps = ctx.partsState[idx];
  if (!ps) return;
  if (ctx.refs.toneDrawer?.isOpen()) ctx.refs.toneDrawer.syncPart(idx, ps);
  if (ctx.refs.padModal?.isOpen()) ctx.refs.padModal.syncPart(idx, ps);
  if (ctx.refs.arpModal?.isOpen()) ctx.syncArpModalForPart(idx);
  if (ctx.refs.pianoRollModal?.isOpen() || ctx.isRecording) ctx.syncPianoRollForPart(idx);
  if (ctx.refs.synthModal?.isOpen()) ctx.refs.synthModal.open(idx);
  if (ctx.refs.midiFx) ctx.refs.midiFx.syncPart(idx);
  if (ctx.refs.performanceModal?.isOpen()) ctx.refs.performanceModal.syncFromAppState();
  ctx.refs.qlinksBar?.syncAutoContextFromUi();
  ctx.refs.qlinksBar?.syncValues();
}

export function loadRecordedPatternFromHostOp(ctx: McxUiSyncContext, partIdx: number, patternJson: string): void {
  const ps = ctx.partsState[partIdx];
  if (!ps || !patternJson) return;
  try {
    const parsed = JSON.parse(patternJson);
    const notes = Array.isArray(parsed?.notes) ? parsed.notes : [];
    const seq = {
      bars: Number(parsed?.bars || 1), ppq: Number(parsed?.ppq || 96),
      mode: (ps.kind === 'drum_map' ? 'drum' : 'chromatic') as 'drum' | 'chromatic', notes, motion: ps.sequence?.motion || {},
    };
    ps.sequence = seq;
    ctx.refs.stepStrip?.syncFromSequence(partIdx, seq);
    if (partIdx === ctx.focusedPart) ctx.refs.pianoRollModal?.setNotes?.(notes);
  } catch { /* ignore malformed recorded pattern */ }
}

export function setTransportPlayingOp(ctx: McxUiSyncContext, playing: boolean): void {
  ctx.refs.masterPanel?.setPlaying(playing);
  ctx.refs.pianoRollModal?.setPlaying(playing, ctx.globalSettings.standaloneBpm);
  ctx.refs.stepStrip?.setTransportRunning(playing, ctx.globalSettings.standaloneBpm);
  if (playing) {
    ctx.bridge.setTempo(ctx.globalSettings.standaloneBpm);
    ctx.bridge.setTransportPlaying(true, false);
    ctx.setLcdLine2(`TRANSPORT: PLAY (${ctx.globalSettings.standaloneBpm.toFixed(1)} BPM)`);
  } else {
    ctx.bridge.setTransportPlaying(false, true);
    ctx.setLcdLine2('TRANSPORT: STOP');
  }
}

export function focusPartOp(ctx: McxUiSyncContext, idx: number): void {
  if (!ctx.partsState[idx]) return;
  ctx.focusedPart = idx;
  const loc = findPartLocation(ctx.bankLayout, idx);
  if (loc && loc.bankIdx !== ctx.bankLayout.activeBank) {
    ctx.bankLayout.activeBank = loc.bankIdx;
    ctx.syncBankLayoutToHost();
    ctx.refreshPartList();
  } else {
    document.getElementById('part-list')?.querySelectorAll('.mcx-strip').forEach((el) => el.classList.toggle('is-active', el.getAttribute('data-part') === String(idx)));
    ctx.refs.stepStrip?.syncFromSequence(idx, ctx.partsState[idx].sequence);
  }
  ctx.updateLcdLine1(0);
  ctx.syncOpenEditorsToFocusedPart();
  ctx.bridge.requestPartEngineState(idx);
  ctx.syncFocusedKeyboardPlayableNotes();
}

export function notifyPartMetadataChangedOp(ctx: McxUiSyncContext, idx: number): void {
  ctx.refreshPartList();
  ctx.updateLcdLine1(0);
  ctx.refs.stepStrip?.syncFromSequence(idx, ctx.partsState[idx].sequence);
  if (ctx.refs.toneDrawer?.isOpen() && ctx.refs.toneDrawer.getPart() === idx) ctx.refs.toneDrawer.syncPart(idx, ctx.partsState[idx]);
  if (ctx.refs.padModal?.isOpen() && ctx.refs.padModal.getPart() === idx) ctx.refs.padModal.syncPart(idx, ctx.partsState[idx]);
  if (ctx.refs.arpModal?.isOpen() && ctx.refs.arpModal.getPart() === idx) ctx.syncArpModalForPart(idx);
  if (ctx.refs.pianoRollModal?.isOpen() && ctx.focusedPart === idx) ctx.syncPianoRollForPart(idx);
  if (ctx.focusedPart === idx) { ctx.syncFocusedKeyboardPlayableNotes(); ctx.refs.midiFx?.syncPart(idx); }
  if (ctx.refs.performanceModal?.isOpen()) ctx.refs.performanceModal.syncFromAppState();
}

export function updateLcdLine1Op(ctx: McxUiSyncContext, activeVoices = 0): void {
  const ps = ctx.partsState[ctx.focusedPart];
  const budget = Math.max(8, Math.min(64, ctx.globalSettings.maxPolyphony || 64));
  const el = document.getElementById('lcd-line1');
  if (el && ps) {
    const loc = findPartLocation(ctx.bankLayout, ctx.focusedPart);
    const slotPrefix = loc ? `${formatSlotLabel(loc.bankIdx, loc.slotIdx)}·` : '';
    el.textContent = `GROOVEBOX 64P  |  ${slotPrefix}P${String(ctx.focusedPart + 1).padStart(2, '0')} (${ps.kind === 'drum_map' ? 'DRM' : 'CHR'}·CH${ps.midiChannel})  |  ${activeVoices}/${budget} ${t('mcx.voices')}  |  ${ctx.globalSettings.masterTuneHz.toFixed(1)}Hz  |  ${Math.round(ctx.globalSettings.standaloneBpm)} BPM`;
  }
}

export { syncPianoRollPart };
