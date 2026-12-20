/**
 * ABDMCX0X -- McxSynthModal.ts
 * Dedicated Modeless Instrument Modal hosting the active part's embeddable synth engine.
 * Canonical WebFrame createModalDialog implementation (< 160 lines).
 */

import { EnginePanelHost, resolveEngineThemeId } from '@abdsynths/shared/components/synth-engines';
import { createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import type { McxEngineDescriptorDto, McxHostBridge, McxPartEngineStateDto, McxPartPresetsDto } from '../bridge/McxHostBridge';
import { McxPartEngineBridge } from '../bridge/McxPartEngineBridge';
import { DEFAULT_ENGINE_CATALOG, mergeEngineCatalog } from './McxEngineCatalogDefaults';
import type { McxPartUiState } from './McxMixerConsole';
import type { McxAppState } from '../app/McxAppState';
import { loadBankSequenceIntoPart } from '../app/McxBankSeqActions';
import { getLocale, t } from '../i18n/mcxI18n';

export interface McxSynthModalOptions {
  bridge: McxHostBridge; getPartState: (idx: number) => McxPartUiState;
  getCatalog?: () => McxEngineDescriptorDto[]; getPartPresets?: (idx: number) => McxPartPresetsDto | undefined;
  onPartUpdated: (idx: number) => void; onOpenRouteModal: (idx: number) => void;
  onOpenBank?: (idx: number) => void; setLcdLine2: (text: string) => void; state?: McxAppState;
  onOpenPerformance?: () => void; onOpenSysExInspector?: (idx: number) => void;
  getPolarity?: () => 'light' | 'dark';
}

export class McxSynthModal {
  private readonly shell: ModalDialogInstance;
  private readonly opts: McxSynthModalOptions;
  private currentPart = 0;
  private catalog: McxEngineDescriptorDto[] = [...DEFAULT_ENGINE_CATALOG];
  private presetsByPart = new Map<number, McxPartPresetsDto>();
  private partBridges = new Map<number, McxPartEngineBridge>();
  private mountedPart = -1;
  private mountedEngineTypeId = '';
  private enginePanelHost: EnginePanelHost | null = null;
  private slotEl: HTMLElement | null = null;

  constructor(opts: McxSynthModalOptions) {
    this.opts = opts;
    this.shell = createModalDialog({
      id: 'mcx-synth-dialog',
      badge: 'P01',
      title: 'SOUND ENGINE',
      className: 'mcx-synth-dialog',
      closeLabel: t('mcx.closeDrawer'),
    });
    this.shell.head.classList.add('mcx-synth-head');

    this.shell.actionsWrap.innerHTML = `
      <button type="button" class="mcx-synth-route-btn" data-act="open-route" title="${t('mcx.synthChangeRouteTitle')}">
        <svg viewBox="0 0 24 24" width="13" height="13" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="M17 3a2.85 2.83 0 1 1 4 4L7.5 20.5 2 22l1.5-5.5Z"/><path d="m15 5 4 4"/></svg>
        <span>${t('mcx.synthChangeRoute')}</span>
      </button>
    `;
    this.shell.actionsWrap.appendChild(this.shell.closeBtn);

    const slot = document.createElement('div');
    slot.className = 'mcx-synth-slot';
    slot.id = 'mcx-synth-slot';
    this.shell.body.appendChild(slot);
    this.slotEl = slot;
    this.enginePanelHost = new EnginePanelHost(this.slotEl, { locale: getLocale() === 'es' ? 'es' : 'en' });

    this.shell.dialog.addEventListener('close', () => {
      this.opts.onPartUpdated(this.currentPart);
    });

    this.shell.dialog.addEventListener('click', (ev) => {
      const act = (ev.target as HTMLElement | null)?.closest<HTMLElement>('[data-act]')?.dataset.act;
      if (act === 'open-route') { ev.stopPropagation(); this.close(); this.opts.onOpenRouteModal(this.currentPart); }
      else if (act === 'open-hw-performance') { ev.stopPropagation(); this.close(); this.opts.onOpenPerformance?.(); }
      else if (act === 'open-hw-sysex') { ev.stopPropagation(); this.close(); this.opts.onOpenSysExInspector?.(this.currentPart); }
    });
  }

  private getOrCreatePartBridge(partIdx: number): McxPartEngineBridge {
    let pb = this.partBridges.get(partIdx);
    if (!pb) {
      pb = new McxPartEngineBridge({
        partIndex: partIdx, hostBridge: this.opts.bridge, getPartState: () => this.opts.getPartState(partIdx),
        getCatalog: () => this.catalog, getPartPresets: () => this.presetsByPart.get(partIdx),
        appState: this.opts.state, onRequestBank: this.opts.onOpenBank ? () => this.opts.onOpenBank?.(partIdx) : undefined,
        onHostStateChanged: () => { this.opts.onPartUpdated(partIdx); this.syncHeader(); },
        onLoadBankSequence: (seq) => { if (this.opts.state) { this.close(); loadBankSequenceIntoPart(seq, partIdx, this.opts.state, this.opts.bridge); } },
      });
      this.partBridges.set(partIdx, pb);
    }
    return pb;
  }

  public setEngineCatalog(engines: McxEngineDescriptorDto[]): void {
    if (engines.length > 0) this.catalog = mergeEngineCatalog(engines);
    if (this.isOpen()) this.syncHeader();
  }

  public refreshBrowser(): void { if (this.isOpen()) this.enginePanelHost?.refreshBrowser?.(); }
  public setPartPresets(dto: McxPartPresetsDto): void {
    this.presetsByPart.set(dto.part, dto);
    if (this.isOpen() && dto.part === this.currentPart) this.syncEnginePanel();
  }

  public applyPartEngineState(dto: McxPartEngineStateDto): void {
    this.getOrCreatePartBridge(dto.part).applyRemoteState(dto.engineTypeId, dto.stateJson, dto.presetName, dto.coverDataUrl);
    if (this.isOpen() && dto.part === this.currentPart) this.syncEnginePanel();
  }

  public setLocale(locale: 'en' | 'es'): void {
    this.enginePanelHost?.setLocale(locale);
    const rBtn = this.shell.actionsWrap.querySelector<HTMLElement>('[data-act="open-route"]');
    if (rBtn) { rBtn.title = t('mcx.synthChangeRouteTitle'); const sp = rBtn.querySelector('span'); if (sp) sp.textContent = t('mcx.synthChangeRoute'); }
    this.shell.closeBtn.setAttribute('aria-label', t('mcx.closeDrawer')); this.shell.closeBtn.title = t('mcx.closeDrawer');
    if (this.isOpen()) { this.syncHeader(); this.syncEnginePanel(); }
  }

  public getCurrentPart(): number { return this.currentPart; }
  public getPartBridge(partIdx: number): McxPartEngineBridge { return this.getOrCreatePartBridge(partIdx); }

  public getPlayableNotesForPart(partIdx: number): number[] | null {
    const ps = this.opts.getPartState(partIdx), pb = this.partBridges.get(partIdx);
    if (!ps) return null;
    if (ps.engineTypeId === 'tr808_synth') return [35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 56, 70, 75];
    if (ps.engineTypeId === 'tr909_synth') return [35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51];
    if (ps.engineTypeId === 'tr_digital_synth') {
      const is727 = (ps.name || '').includes('727');
      return is727
        ? [35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73, 74, 75]
        : [35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 54, 56];
    }
    if (ps.engineTypeId === 'minimoog_synth') return null;
    if (!pb || !pb.hasRemoteEngineState()) return null;
    const meta = pb.getPatchMeta();
    const notes = (ps.kind === 'drum_map' || meta.isDrumKit) ? meta.populatedDrumNotes.map((s) => s.note) : null;
    return (notes && notes.length > 0) ? notes : null;
  }

  public open(partIdx: number): void {
    this.currentPart = partIdx;
    this.syncTheme();
    this.opts.bridge.requestPartPresets(partIdx);
    this.opts.bridge.requestPartEngineState(partIdx);
    this.syncHeader();
    this.shell.open();
    this.syncEnginePanel();
    const ps = this.opts.getPartState(partIdx);
    this.opts.setLcdLine2(`INSTRUMENT [P${String(partIdx + 1).padStart(2, '0')}] ${ps.name || 'Tone'}`);
  }

  public close(): void { this.shell.close(); }
  public toggle(partIdx: number): void { if (this.isOpen() && this.currentPart === partIdx) this.close(); else this.open(partIdx); }
  public isOpen(): boolean { return this.shell.isOpen(); }

  public updateTelemetry(tel: { partPeaks?: number[]; partMidiPeaks?: number[] }): void {
    if (!this.isOpen()) return;
    this.partBridges.get(this.currentPart)?.updateTelemetry(tel.partPeaks?.[this.currentPart] ?? 0, tel.partMidiPeaks?.[this.currentPart] ?? 0);
  }

  public syncTheme(): void {
    const ps = this.opts.getPartState(this.currentPart);
    const desc = this.catalog.find((e) => e.index === ps?.engineTypeIndex);
    const typeId = (!ps || ps.routeMode === 1 || ps.engineTypeIndex === 1)
      ? 'external_midi'
      : (desc?.typeId || ps.engineTypeId || 'structured_rompler');
    const domTheme = document.documentElement.getAttribute('data-theme') || '';
    const polarity = this.opts.getPolarity?.() ?? (domTheme.endsWith('-light') ? 'light' : 'dark');
    this.shell.dialog.setAttribute('data-theme', resolveEngineThemeId(typeId, polarity));
  }

  private syncHeader(): void {
    const p = this.currentPart, ps = this.opts.getPartState(p), isExt = ps.routeMode === 1;
    const desc = this.catalog.find((e) => e.index === ps.engineTypeIndex);
    const engineTitle = isExt ? t('mcx.synthExtTitle') : (desc?.displayName || ps.engineTypeId || 'Sound Engine');
    this.shell.badgeEl.textContent = `P${String(p + 1).padStart(2, '0')}`;
    this.shell.titleEl.textContent = engineTitle;
  }

  private syncEnginePanel(): void {
    const ps = this.opts.getPartState(this.currentPart);
    if (ps.routeMode === 1 || ps.engineTypeIndex === 1 || ps.engineTypeId === 'external_midi') {
      delete this.shell.dialog.dataset.engine;
      this.syncTheme();
      this.enginePanelHost?.clear(); this.mountedPart = -1; this.mountedEngineTypeId = '';
      if (this.slotEl) {
        this.slotEl.innerHTML = `<div class="mcx-motor-external"><div class="mcx-ext-head"><span class="mcx-ext-title">${t('mcx.synthExtUpper')} (${t('mcx.routePort').toUpperCase()} ${(ps.midiPortIndex ?? 0) + 1} &middot; ${t('mcx.routeCh').toUpperCase()} ${ps.midiChannel || 1})</span><button type="button" class="mcx-synth-route-btn" data-act="open-route">${t('mcx.synthChangePortCh')}</button></div><div class="mcx-ext-hw-actions"><button type="button" class="mcx-synth-route-btn" data-act="open-hw-performance">PerformanceDeck</button><button type="button" class="mcx-synth-route-btn" data-act="open-hw-sysex">SysEx Inspector</button></div><p class="mcx-ext-hint">${t('mcx.synthExtHint')}</p></div>`;
      }
      return;
    }
    const pb = this.getOrCreatePartBridge(this.currentPart), typeId = pb.getDescriptor().typeId;
    this.shell.dialog.dataset.engine = typeId;
    this.syncTheme();
    if (this.mountedPart !== this.currentPart || this.mountedEngineTypeId !== typeId) {
      this.enginePanelHost?.mount(pb); this.mountedPart = this.currentPart; this.mountedEngineTypeId = typeId;
      this.opts.bridge.requestPartEngineState(this.currentPart);
    } else this.enginePanelHost?.sync();
  }

  public destroy(): void { this.enginePanelHost?.destroy(); this.shell.destroy(); }
}
