/**
 * ABDMCX0X -- McxStepStrip.ts
 * Integrates the canonical 16-Step Hardware Pad Strip from @abdsynths/shared.
 * Modes: Part Select/Mute/Solo, TR-REC (Drum vs Chromatic), Accent, Slide.
 * Mode change and pad/label click handling lives in McxStepStripHandlers.ts. 100% tokenized.
 */

import { StepButtonStrip } from '@abdsynths/shared/components/Controls/stepButtonStrip.js';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { t } from '../i18n/mcxI18n';
import { createDefaultBankLayout, hasAnyBankSoloed, MAX_PARTS, type McxBankLayoutData } from './McxBankLayout';
import type { McxPartUiState } from './McxPartState';
import { buildPartPadState, resolvePadMapping, type StepStripMode } from './McxStepStripHelpers';
import { handleModeChange, handlePadClick, handlePadLabelClick, type McxStepStripHandlerContext } from './McxStepStripHandlers';
import { buildTrRecPadState } from './McxStepStripTrRec';

export type { StepStripMode } from './McxStepStripHelpers';

export interface McxStepStripCallbacks {
  getFocusedPart: () => number;
  setFocusedPart: (idx: number) => void;
  getPartsState: () => McxPartUiState[];
  getBankLayout?: () => McxBankLayoutData;
  onToggleMute: (partIdx: number) => void;
  onToggleSolo?: (partIdx: number) => void;
  setLcdNotice: (text: string) => void;
  onPatternChange?: (partIdx: number, seq: any) => void;
  onPreviewNote?: (partIdx: number, note: number, vel: number) => void;
}

export class McxStepStrip {
  private strip: StepButtonStrip;
  private bridge: McxHostBridge;
  private cbs: McxStepStripCallbacks;
  private partPorta: { enabled: boolean; timeMs: number }[];
  private runningChaser = -1;
  private currentBpm = 120;
  private isRunning = false;
  private swing = 0.5;
  private selectedDrumNote = 36; // Kick Drum por defecto
  private activePitch = 60; // C3 por defecto

  constructor(container: HTMLElement, bridge: McxHostBridge, cbs: McxStepStripCallbacks) {
    this.bridge = bridge;
    this.cbs = cbs;
    this.partPorta = Array.from({ length: MAX_PARTS }, () => ({ enabled: true, timeMs: 60 }));

    this.strip = new StepButtonStrip(container, {
      padCount: 16,
      modesPosition: 'right',
      showModeHeader: false,
      modeRows: 2,
      modes: [
        { id: 'part-select', label: 'PART SEL', title: t('mcx.stripPartSelHint') },
        { id: 'part-mute', label: 'PART MUTE', title: t('mcx.stripPartMuteHint') },
        { id: 'part-solo', label: 'PART SOLO', title: t('mcx.stripPartSoloHint') },
        { id: 'tr-rec', label: 'TR-REC', title: 'TR-REC: Step Sequencer' },
        { id: 'step-accent', label: 'ACCENT', title: t('mcx.stripStepAccHint') },
        { id: 'step-slide', label: 'SLIDE / GLIDE', title: t('mcx.stripStepSlideHint') },
      ],
      activeMode: 'part-select',
      onModeChange: (mode: string) => handleModeChange(this.handlerContext(), mode as StepStripMode),
      onPadClick: (padIdx: number, ev: MouseEvent) => handlePadClick(this.handlerContext(), padIdx, ev),
      onPadLabelClick: (padIdx: number) => handlePadLabelClick(this.handlerContext(), padIdx),
    });
    this.strip.setChaserStep(-1);
    this.refresh();
  }

  public refresh(): void {
    const rawMode = this.strip.getMode();
    const mode = (rawMode === 'step-mute' ? 'tr-rec' : rawMode) as StepStripMode;
    const focused = this.cbs.getFocusedPart();
    const parts = this.cbs.getPartsState();
    const part = parts[focused];
    const layout = this.cbs.getBankLayout?.() ?? createDefaultBankLayout();
    const anySolo = parts.some((pt) => pt.enabled !== false && pt.solo) || hasAnyBankSoloed(layout);

    for (let i = 0; i < 16; i++) {
      if (mode === 'part-select' || mode === 'part-mute' || mode === 'part-solo') {
        const mapping = resolvePadMapping(layout, i);
        this.strip.setPadState(i, buildPartPadState(mode, focused, parts, mapping, layout, anySolo));
      } else {
        this.strip.setPadState(i, buildTrRecPadState(mode, i, part, this.selectedDrumNote, this.activePitch));
      }
    }
  }

  private handlerContext(): McxStepStripHandlerContext {
    return {
      strip: this.strip,
      bridge: this.bridge,
      cbs: this.cbs,
      partPorta: this.partPorta,
      getSelectedDrumNote: () => this.selectedDrumNote,
      getActivePitch: () => this.activePitch,
      setActiveDrumNote: (note: number) => this.setActiveDrumNote(note),
      refresh: () => this.refresh(),
    };
  }

  public setActiveDrumNote(note: number): void {
    this.selectedDrumNote = note;
    this.refresh();
  }

  public getActiveDrumNote(): number { return this.selectedDrumNote; }

  public setActivePitch(pitch: number): void {
    this.activePitch = Math.max(0, Math.min(127, Math.round(pitch)));
    this.refresh();
  }

  public getActivePitch(): number { return this.activePitch; }

  public setPortaTime(partIdx: number, ms: number): void {
    if (this.partPorta[partIdx]) { this.partPorta[partIdx].timeMs = Math.max(0, Math.min(1000, ms)); this.bridge.setParam(partIdx, 'portaTimeMs', this.partPorta[partIdx].timeMs); }
  }

  public setPortaEnabled(partIdx: number, enabled: boolean): void {
    if (this.partPorta[partIdx]) { this.partPorta[partIdx].enabled = enabled; this.bridge.setParam(partIdx, 'portaEnabled', enabled ? 1 : 0); }
  }

  public setBpm(bpm: number): void { this.currentBpm = Math.max(20, Math.min(300, bpm)); }
  public setSwing(swing: number): void { this.swing = Math.max(0, Math.min(1, swing)); }
  public getSwing(): number { return this.swing; }

  public setChaserStep(step: number): void {
    const next = step >= 0 ? (step % 16) : -1;
    if (next !== this.runningChaser) { this.runningChaser = next; this.strip.setChaserStep(next); }
  }

  public setTransportRunning(running: boolean, bpm = this.currentBpm): void {
    this.isRunning = running;
    this.currentBpm = Math.max(20, Math.min(300, bpm));
    if (!running) this.setChaserStep(-1);
  }

  public syncFromSequence(partIdx: number, _seq?: any): void {
    if (partIdx === this.cbs.getFocusedPart()) this.refresh();
  }

  public destroy(): void { this.strip.destroy(); }
}
