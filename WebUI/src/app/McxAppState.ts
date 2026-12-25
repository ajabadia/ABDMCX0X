/**
 * ABDMCX0X -- McxAppState.ts
 * Centralized UI state container, LCD readout sync, transport state, and mixer callbacks.
 */

import type { McxHostBridge, McxMidiDevicesDto, McxSystemSettingsDto } from '../bridge/McxHostBridge';
import { t } from '../i18n/mcxI18n';
import { createDefaultBankLayout, hasAnyBankSoloed, MAX_PARTS, type McxBankLayoutData } from '../ui/McxBankLayout';
import { serializeBankLayoutJson } from '../ui/McxBankLayoutJson';
import { renderMixerConsole, createDefaultPartState, type McxMixerCallbacks, type McxPartUiState } from '../ui/McxMixerConsole';
import type { PerformanceMapState } from '@abdsynths/shared/components/performance-map';
import { createMixerCallbacks } from './McxMixerCallbacksFactory';
import type { McxUiRefs } from './McxAppStateTypes';
import {
  addNewBankOp, addPartAtFirstFreeSlotOp, movePartSlotOp, openRenameBankDialogOp,
  renameBankOp, requestDeletePartOp, resetToFactoryLayoutOp, selectBankOp,
  togglePartPinOp, togglePinActiveBankOp, unpinActiveBankOp,
} from './McxAppStateBankOps';
import {
  clearAllBankMutesOp, clearAllSolosOp, toggleLiveMuteBankOp,
  toggleLiveSoloBankOp, togglePartMuteOp, togglePartSoloOp,
} from './McxAppStateMixOps';
import {
  focusPartOp, initAllocatedPartOp, loadRecordedPatternFromHostOp, notifyPartMetadataChangedOp,
  setTransportPlayingOp, syncOpenEditorsToFocusedPartOp, syncPianoRollPart, updateLcdLine1Op,
} from './McxAppStateUiSync';

export type { McxUiRefs } from './McxAppStateTypes';

export class McxAppState {
  public readonly partsState: McxPartUiState[] = Array.from({ length: MAX_PARTS }, (_, i) => createDefaultPartState(i));
  public bankLayout: McxBankLayoutData = createDefaultBankLayout();
  public performanceMaps: Record<string, PerformanceMapState> = {};
  public midiDevices: McxMidiDevicesDto;
  public focusedPart = 0;
  public isRecording = false;
  public recordMode: 'overdub' | 'replace' = 'overdub';
  public countInBars = 0;
  public recordQuantizeSteps = 16;
  public globalSettings: McxSystemSettingsDto;
  public refs: McxUiRefs = {};
  public readonly bridge: McxHostBridge;
  private cachedPanelCbs: McxMixerCallbacks | null = null;
  public preSoloMutedBankMask = 0;
  public readonly preSoloMutedParts = new Set<number>();

  constructor(bridge: McxHostBridge) {
    this.bridge = bridge;
    this.midiDevices = { isStandalone: !bridge.isNative, inputs: [], outputs: [] };
    this.globalSettings = bridge.loadLocalSettingsFallback();
  }

  public updateLcdLine1 = (activeVoices = 0): void => { updateLcdLine1Op(this, activeVoices); };

  public setLcdLine2 = (text: string): void => {
    const el = document.getElementById('lcd-line2');
    if (el) el.textContent = text;
  };

  public syncOctaveTooltips(): void {
    document.getElementById('oct-up')?.setAttribute('title', t('mcx.octaveUp'));
    document.getElementById('oct-down')?.setAttribute('title', t('mcx.octaveDown'));
    document.getElementById('kbd-transpose-btn')?.setAttribute('title', t('mcx.liveTransposeHint'));
  }

  public refreshPartList = (): void => {
    this.refs.bankRail?.render(this.bankLayout, this.partsState);
    const el = document.getElementById('part-list');
    if (el) renderMixerConsole(el, this.getPanelCallbacks(), this.bridge);
    this.refs.stepStrip?.refresh();
    this.refs.songDrawer?.renderAll();
    this.syncSoloIndicator();
  };

  public clearPreSoloMemory = (): void => {
    this.preSoloMutedBankMask = 0;
    this.preSoloMutedParts.clear();
  };

  public syncSoloIndicator(): void {
    const anySolo = this.partsState.some((p) => p.enabled !== false && p.solo) || hasAnyBankSoloed(this.bankLayout);
    const btn = document.getElementById('mcx-solo-clear-btn');
    if (btn) { btn.hidden = !anySolo; btn.textContent = t('mcx.soloActiveClear'); }
  }

  public syncBankLayoutToHost = (): void => {
    this.bridge.setBankLayout(serializeBankLayoutJson(this.bankLayout));
  };

  public initAllocatedPart = (partId: number, defaultChannel: number): void => { initAllocatedPartOp(this, partId, defaultChannel); };

  public findFirstPlacedPart = (preferredBank = this.bankLayout.activeBank): number => {
    for (const pid of this.bankLayout.banks[preferredBank] ?? []) { if (pid !== null) return pid; }
    for (let b = 0; b < this.bankLayout.bankCount; ++b) {
      for (const pid of this.bankLayout.banks[b]) { if (pid !== null) return pid; }
    }
    return 0;
  };

  public syncOpenEditorsToFocusedPart = (): void => { syncOpenEditorsToFocusedPartOp(this); };

  public setSequencerRecording(rec: boolean): void {
    this.isRecording = Boolean(rec);
    if (this.isRecording) this.syncPianoRollForPart(this.focusedPart);
    this.bridge.setParam(this.focusedPart, 'seqRecording', this.isRecording ? 1 : 0);
    this.refs.masterPanel?.setRecording(this.isRecording);
    this.refs.pianoRollModal?.setRecording?.(this.isRecording);
    this.refs.performanceModal?.syncTransportUi?.();
  }

  public setRecordConfig(patch: { mode?: 'overdub' | 'replace'; countInBars?: number; quantizeSteps?: number }): void {
    if (patch.mode !== undefined) this.recordMode = patch.mode;
    if (patch.countInBars !== undefined) this.countInBars = Math.max(0, Math.min(2, patch.countInBars));
    if (patch.quantizeSteps !== undefined) this.recordQuantizeSteps = patch.quantizeSteps;
    this.bridge.setSequencerRecordConfig(this.recordMode === 'replace' ? 1 : 0, this.countInBars, this.recordQuantizeSteps);
    this.refs.pianoRollModal?.setRecordMode?.(this.recordMode);
  }

  public loadRecordedPatternFromHost(partIdx: number, patternJson: string): void { loadRecordedPatternFromHostOp(this, partIdx, patternJson); }
  public clearAllSolos(): void { clearAllSolosOp(this); }
  public selectBank(bankIdx: number): void { selectBankOp(this, bankIdx); }
  public addNewBank(): void { addNewBankOp(this); }
  public addPartAtFirstFreeSlot(bankIdx: number): void { addPartAtFirstFreeSlotOp(this, bankIdx); }
  public requestDeletePart(bankIdx: number, slotIdx: number, forceUnpin = false): void { requestDeletePartOp(this, bankIdx, slotIdx, forceUnpin); }
  public movePartSlot(fromBank: number, fromSlot: number, toBank: number, toSlot: number): void { movePartSlotOp(this, fromBank, fromSlot, toBank, toSlot); }
  public togglePartPin(partId: number): void { togglePartPinOp(this, partId); }
  public unpinActiveBank(): void { unpinActiveBankOp(this); }
  public togglePinActiveBank(): void { togglePinActiveBankOp(this); }
  public toggleLiveMuteBank(bankIdx: number, immediate = false): void { toggleLiveMuteBankOp(this, bankIdx, immediate); }
  public toggleLiveSoloBank(bankIdx: number): void { toggleLiveSoloBankOp(this, bankIdx); }
  public clearAllBankMutes(): void { clearAllBankMutesOp(this); }
  public togglePartMute(partIdx: number, immediate = false): void { togglePartMuteOp(this, partIdx, immediate); }
  public togglePartSolo(partIdx: number): void { togglePartSoloOp(this, partIdx); }
  public openRenameBankDialog(bankIdx = this.bankLayout.activeBank): void { openRenameBankDialogOp(this, bankIdx); }
  public renameBank(bankIdx: number, rawName: string): void { renameBankOp(this, bankIdx, rawName); }
  public resetToFactoryLayout(): void { resetToFactoryLayoutOp(this); }
  public syncPianoRollForPart = (idx: number): void => { syncPianoRollPart(this.refs.pianoRollModal, this.partsState[idx], idx); };

  public syncArpModalForPart = (idx: number): void => {
    const ps = this.partsState[idx];
    this.refs.arpModal?.syncPart(idx, {
      enabled: Boolean(ps.arpEnabled), motif: ps.arpMotif ?? 0, rate: ps.arpRate ?? '1/16',
      octaves: ps.arpOctaves ?? 1, gate: ps.arpGate ?? 80, swing: Math.round((ps.patternSwing ?? 0.5) * 100), latch: ps.arpLatch ?? 0,
    });
  };

  public setTransportPlaying(playing: boolean): void { setTransportPlayingOp(this, playing); }

  public uploadInitialPatterns(): void {
    for (let i = 0; i < this.partsState.length; ++i) {
      const seq = this.partsState[i].sequence;
      if (seq) this.bridge.setPartPattern(i, seq);
    }
  }

  public syncFocusedKeyboardPlayableNotes = (): void => {
    const notes = this.refs.synthModal?.getPlayableNotesForPart?.(this.focusedPart) ?? null;
    this.refs.keyboard?.setPlayableNotes?.(notes);
    this.refs.liveTranspose?.syncKeyboardScaleVisuals?.();
  };

  public focusPart(idx: number): void { focusPartOp(this, idx); }
  public notifyPartMetadataChanged = (idx: number): void => { notifyPartMetadataChangedOp(this, idx); };

  public getPanelCallbacks(): McxMixerCallbacks {
    if (!this.cachedPanelCbs) this.cachedPanelCbs = createMixerCallbacks(this, this.bridge);
    return this.cachedPanelCbs;
  }
}
