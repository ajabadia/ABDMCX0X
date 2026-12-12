/**
 * ABDMCX0X -- McxChordModal.ts
 * Performance Chord Pads, Voicing, Strumming & Chord Memory Modal.
 * Canonical WebFrame createModalDialog implementation (< 175 lines).
 */

import '../styles/mcx-chord-modal.css';
import { ChordModal, createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxAppState } from '../app/McxAppState';
import {
  McxChordMemoryBank, SCALE_NAMES, strumChord, noteName,
  type McxScaleType, type McxChordVoicing, type McxStrumDirection,
} from '../app/McxChordModel';
import { McxPolyChordRouter } from '../app/McxPolyChordRouter';
import { printChordProgressionToPattern } from '../app/McxPrintArpToPattern';
import { buildPartSequence, dumpPrintedToPart } from '../app/McxPrintPatternWiring';

export interface McxChordModalOptions { bridge: McxHostBridge; state: McxAppState; }

export class McxChordModal {
  private readonly shell: ModalDialogInstance;
  private readonly polyRouter = new McxPolyChordRouter();
  private sharedChordModal: ChordModal | null = null;
  private partIdx = 0;
  private rootMidi = 60;
  private scale: McxScaleType = 'Major';
  private voicing: McxChordVoicing = 'Close';
  private strumDir: McxStrumDirection = 'Down';
  private strumMs = 40;
  private altUp = false;
  private memory = new McxChordMemoryBank('Major', 60);
  private activeNotes = new Set<number>();
  private activeTimers: number[] = [];

  constructor(private opts: McxChordModalOptions) {
    this.shell = createModalDialog({
      id: 'mcx-chord-dialog', badge: 'CHORD', title: 'CHORD PERFORMER & MEMORY', subtitle: '16 Pads · Voicing & Strum',
      size: 'md', mode: 'modeless', className: 'mcx-chord-dialog', closeLabel: 'Cerrar (Esc)',
      subbar: this.buildSubbarHtml(), footer: this.buildFooterHtml(),
    });
    this.shell.body.innerHTML = this.buildBodyHtml();
    this.sharedChordModal = new ChordModal({
      container: this.shell.body.querySelector<HTMLElement>('.mcx-chord-poly-host'), locale: 'es', initialState: this.polyRouter.getPartState(0),
      onParamChange: (k, v) => this.polyRouter.updatePartState(this.partIdx, { [k]: v }),
      onPolyChange: (k, entry) => this.polyRouter.setPolyKey(this.partIdx, k, entry),
    });
    this.bindEvents();
  }

  public isOpen(): boolean { return this.shell.isOpen(); }
  public open(partIdx = this.opts.state.focusedPart): void {
    this.partIdx = partIdx;
    this.sharedChordModal?.syncState(this.polyRouter.getPartState(partIdx));
    this.shell.open();
    this.syncPads();
  }
  public close(): void { this.releaseAll(); this.shell.close(); }
  public toggle(partIdx = this.opts.state.focusedPart): void { this.isOpen() ? this.close() : this.open(partIdx); }
  public getPolyRouter(): McxPolyChordRouter { return this.polyRouter; }
  public expandNoteOn(partIdx: number, note: number): number[] { return this.polyRouter.expandNoteOn(partIdx, note); }
  public expandNoteOff(partIdx: number, note: number): number[] { return this.polyRouter.expandNoteOff(partIdx, note); }

  private switchMode(mode: 'pads' | 'poly'): void {
    const isPoly = mode === 'poly';
    this.shell.body.querySelector<HTMLElement>('.mcx-chord-pads-view')?.toggleAttribute('hidden', isPoly);
    this.shell.body.querySelector<HTMLElement>('.mcx-chord-poly-host')?.toggleAttribute('hidden', !isPoly);
    this.shell.footer.hidden = isPoly;
    this.shell.subbar.querySelectorAll<HTMLButtonElement>('[data-mcx-chord-tab]').forEach((b) => {
      const on = b.dataset.mcxChordTab === mode;
      b.setAttribute('aria-selected', String(on));
      b.tabIndex = on ? 0 : -1;
    });
  }

  private triggerPad(padIdx: number, padEl: HTMLElement): void {
    const slot = this.memory.getSlot(padIdx); if (!slot || slot.notes.length === 0) return;
    this.releaseAll();
    void this.opts.bridge.enableAudio();
    padEl.classList.add('is-active');
    const dirCode = this.strumDir === 'Up' ? 1 : (this.strumDir === 'Alternate' && this.altUp ? 1 : 0);
    this.opts.bridge.sendCommand?.(
      { type: 'triggerChordPads', part: this.partIdx, notes: slot.notes, strumMs: this.strumMs, direction: dirCode, vel: 100 },
      { type: 'TRIGGER_CHORD_PADS', part: this.partIdx, notes: slot.notes, strumMs: this.strumMs, direction: dirCode, vel: 100 },
    );
    const strummed = strumChord(slot.notes, {
      direction: this.strumDir, spacingMs: this.strumMs, humanizeMs: 0,
      velocitySpread: 0.1, bpm: this.opts.state.globalSettings.standaloneBpm || 120,
    }, 100, this.altUp);
    this.altUp = !this.altUp;
    strummed.forEach((sn) => {
      const t = window.setTimeout(() => {
        this.opts.bridge.noteOn(this.partIdx, sn.note, sn.velocity / 127);
        this.activeNotes.add(sn.note);
      }, sn.delayMs);
      this.activeTimers.push(t);
    });
    this.opts.state.setLcdLine2(`CHORD: ${slot.label} [P${String(this.partIdx + 1).padStart(2, '0')}]`);
  }

  private releaseAll(): void {
    this.activeTimers.forEach((t) => clearTimeout(t)); this.activeTimers = [];
    this.activeNotes.forEach((n) => this.opts.bridge.noteOff(this.partIdx, n));
    this.activeNotes.clear();
    this.shell.body.querySelectorAll('.mcx-chord-pad-btn.is-active').forEach((b) => b.classList.remove('is-active'));
  }

  private printToSeq(): void {
    const ps = this.opts.state.partsState[this.partIdx]; if (!ps) return;
    const ppq = ps.sequence?.ppq ?? 96, bars = ps.sequence?.bars ?? 2;
    const activeSlots = Array.from({ length: 4 }, (_, i) => this.memory.getSlot(i)?.notes).filter((n): n is number[] => Boolean(n?.length));
    if (activeSlots.length === 0) return;
    const stepDiv = (bars * 4 * ppq) / activeSlots.length;
    const printed = printChordProgressionToPattern({
      bars, ppq, stepDivisionTicks: stepDiv,
      events: activeSlots.map((notes, i) => ({ tick: Math.round(i * stepDiv), notes, velocity: 100 })),
    });
    const seq = buildPartSequence(printed, bars, ppq);
    dumpPrintedToPart(this.partIdx, seq, this.opts.state, this.opts.bridge);
  }

  private syncPads(): void {
    const grid = this.shell.body.querySelector('.mcx-chord-pads-grid'); if (!grid) return;
    grid.innerHTML = Array.from({ length: 16 }, (_, i) => {
      const s = this.memory.getSlot(i);
      const notesStr = s?.notes.map((n) => noteName(n)).join(' ') || '--';
      return `<button type="button" class="mcx-chord-pad-btn" data-pad="${i}">
        <div class="mcx-chord-pad-top"><span>PAD ${String(i + 1).padStart(2, '0')}</span></div>
        <div class="mcx-chord-pad-name">${s?.label || 'Empty'}</div>
        <div class="mcx-chord-pad-notes">${notesStr}</div>
      </button>`;
    }).join('');
    grid.querySelectorAll<HTMLElement>('.mcx-chord-pad-btn').forEach((b) => {
      const idx = Number(b.dataset.pad);
      b.addEventListener('pointerdown', (e) => { e.preventDefault(); this.triggerPad(idx, b); });
      b.addEventListener('pointerup', () => this.releaseAll());
      b.addEventListener('pointerleave', () => this.releaseAll());
    });
  }

  private bindEvents(): void {
    this.shell.subbar.querySelectorAll<HTMLElement>('[data-mcx-chord-tab]').forEach((b) =>
      b.addEventListener('click', () => this.switchMode(b.dataset.mcxChordTab === 'poly' ? 'poly' : 'pads')));
    this.shell.footer.querySelector('[data-act="diatonic"]')?.addEventListener('click', () => { this.memory.initDiatonic(this.scale, this.rootMidi); this.syncPads(); });
    this.shell.footer.querySelector('[data-act="print-seq"]')?.addEventListener('click', () => this.printToSeq());
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-chord-root')?.addEventListener('change', (e) => { this.rootMidi = Number((e.target as HTMLSelectElement).value); this.memory.initDiatonic(this.scale, this.rootMidi); this.syncPads(); });
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-chord-scale')?.addEventListener('change', (e) => { this.scale = (e.target as HTMLSelectElement).value as McxScaleType; this.memory.initDiatonic(this.scale, this.rootMidi); this.syncPads(); });
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-chord-voicing')?.addEventListener('change', (e) => { this.voicing = (e.target as HTMLSelectElement).value as McxChordVoicing; });
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-chord-strum-dir')?.addEventListener('change', (e) => { this.strumDir = (e.target as HTMLSelectElement).value as McxStrumDirection; });
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-chord-strum-ms')?.addEventListener('change', (e) => { this.strumMs = Number((e.target as HTMLSelectElement).value); });
  }

  private buildSubbarHtml(): string {
    return `<div class="abd-kit-tablist" role="tablist" aria-label="Modo Acordes"><button type="button" role="tab" class="abd-kit-tab" data-mcx-chord-tab="pads" aria-selected="true" tabindex="0">16 Pads</button><button type="button" role="tab" class="abd-kit-tab" data-mcx-chord-tab="poly" aria-selected="false" tabindex="-1">Chord / PolyChord</button></div>`;
  }

  private buildFooterHtml(): string {
    return `<button type="button" class="abd-kit-btn" data-act="diatonic">Diatonizar Escala</button><button type="button" class="abd-kit-btn is-primary" data-act="print-seq">Print Chords -> SEQ</button>`;
  }

  private buildBodyHtml(): string {
    const rootOpts = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'].map((n, i) => `<option value="${60 + i}">${n}</option>`).join('');
    const scaleOpts = SCALE_NAMES.map((s) => `<option value="${s}">${s}</option>`).join('');
    return `
      <div class="mcx-chord-pads-view">
        <div class="mcx-chord-controls-row">
          <div class="mcx-chord-ctrl-cell"><span class="mcx-chord-ctrl-label">Root</span><select id="mcx-chord-root" class="mcx-chord-select">${rootOpts}</select></div>
          <div class="mcx-chord-ctrl-cell"><span class="mcx-chord-ctrl-label">Scale</span><select id="mcx-chord-scale" class="mcx-chord-select">${scaleOpts}</select></div>
          <div class="mcx-chord-ctrl-cell"><span class="mcx-chord-ctrl-label">Voicing</span><select id="mcx-chord-voicing" class="mcx-chord-select"><option value="Close">Close</option><option value="Open">Open</option><option value="Inversion1">Inv 1</option><option value="Inversion2">Inv 2</option></select></div>
          <div class="mcx-chord-ctrl-cell"><span class="mcx-chord-ctrl-label">Strum</span><select id="mcx-chord-strum-dir" class="mcx-chord-select"><option value="Down">Down ↓</option><option value="Up">Up ↑</option><option value="Alternate">Alt ⇅</option></select></div>
          <div class="mcx-chord-ctrl-cell"><span class="mcx-chord-ctrl-label">Delay (ms)</span><select id="mcx-chord-strum-ms" class="mcx-chord-select"><option value="0">0 ms</option><option value="20">20 ms</option><option value="40" selected>40 ms</option><option value="80">80 ms</option><option value="120">120 ms</option></select></div>
        </div>
        <div class="mcx-chord-pads-grid"></div>
      </div>
      <div class="mcx-chord-poly-host" hidden></div>`;
  }

  public destroy(): void { this.releaseAll(); this.sharedChordModal?.destroy(); this.sharedChordModal = null; this.shell.destroy(); }
}
