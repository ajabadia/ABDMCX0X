/**
 * ABDMCX0X -- McxInstrumentRouteModal.ts
 * Modal to configure per-part format (CHR/DRM), route (INT/EXT/A+B),
 * synthesis engine slot, factory preset, and external MIDI port/channel.
 * Canonical WebFrame createModalDialog implementation (< 190 lines).
 */

import { hideCoverHoverPopover, createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import { ensureEngineWaveDependencies } from '../app/McxSoundBankManager';
import type { McxEngineDescriptorDto, McxHostBridge, McxMidiDevicesDto, McxPartPresetsDto } from '../bridge/McxHostBridge';
import { DEFAULT_ENGINE_CATALOG, mergeEngineCatalog } from './McxEngineCatalogDefaults';
import { bindHardwareRouteControls } from '../midi/McxHardwareRouteBinding';
import { buildRouteModalHtml, wireRouteCoverPopups } from './McxInstrumentRouteModalView';
import type { McxPartUiState } from './McxMixerConsole';
import { t } from '../i18n/mcxI18n';

export interface McxInstrumentRouteModalOptions {
  bridge: McxHostBridge;
  getPartState: (idx: number) => McxPartUiState;
  getMidiDevices?: () => McxMidiDevicesDto;
  onPartUpdated: (idx: number) => void;
  onOpenToneDrawer: (idx: number) => void;
  setLcdLine2: (text: string) => void;
}

export class McxInstrumentRouteModal {
  private readonly shell: ModalDialogInstance;
  private readonly opts: McxInstrumentRouteModalOptions;
  private currentPart = 0;
  private catalog: McxEngineDescriptorDto[] = [...DEFAULT_ENGINE_CATALOG];
  private presetsByPart = new Map<number, McxPartPresetsDto>();
  private cachedDevices?: McxMidiDevicesDto;

  constructor(opts: McxInstrumentRouteModalOptions) {
    this.opts = opts;
    this.shell = createModalDialog({
      id: 'mcx-route-dialog',
      badge: 'P01',
      title: t('mcx.routeHeading'),
      className: 'mcx-route-dialog',
      closeLabel: t('mcx.closeDrawer'),
    });

    this.shell.dialog.addEventListener('close', () => {
      this.opts.onPartUpdated(this.currentPart);
    });
  }

  public syncTheme(): void {
    const theme = document.documentElement.getAttribute('data-theme');
    if (theme) this.shell.dialog.setAttribute('data-theme', theme);
    if (this.isOpen()) this.render();
  }

  public open(partIdx: number): void {
    this.currentPart = partIdx;
    this.syncTheme();
    this.opts.bridge.requestPartPresets(partIdx);
    this.opts.bridge.refreshMidiDevices();
    this.opts.bridge.sendCommand?.({ type: 'getHardwareContractsCatalog' }, { type: 'NOOP' });
    this.render();
    this.shell.open();
  }

  public setMidiDevices(dto: McxMidiDevicesDto): void {
    this.cachedDevices = dto;
    if (this.isOpen()) this.render();
  }

  public close(): void {
    hideCoverHoverPopover();
    this.shell.close();
  }

  public isOpen(): boolean { return this.shell.isOpen(); }
  public setLocale(): void { if (this.isOpen()) this.render(); }
  public destroy(): void { hideCoverHoverPopover(); this.shell.destroy(); }
  public getEngineCatalog(): McxEngineDescriptorDto[] { return this.catalog; }
  public setEngineCatalog(engines: McxEngineDescriptorDto[]): void {
    if (engines.length > 0) this.catalog = mergeEngineCatalog(engines);
    if (this.isOpen()) this.render();
  }

  public setPartPresets(dto: McxPartPresetsDto): void {
    this.presetsByPart.set(dto.part, dto);
    const ps = this.opts.getPartState(dto.part);
    if (ps) {
      ps.engineTypeIndex = dto.engineTypeIndex; ps.engineTypeId = dto.engineTypeId;
      if (dto.currentPreset) ps.name = dto.currentPreset;
    }
    if (this.isOpen() && dto.part === this.currentPart) this.render();
  }

  private getDevices(): McxMidiDevicesDto {
    return this.opts.getMidiDevices?.() ?? this.cachedDevices ?? { isStandalone: !this.opts.bridge.isNative, inputs: [], outputs: [] };
  }

  private render(): void {
    const p = this.currentPart, ps = this.opts.getPartState(p);
    const activeSound = ps.name || `${t('mcx.routeTrackName')} ${p + 1}`;
    this.shell.badgeEl.textContent = `P${String(p + 1).padStart(2, '0')}`;
    this.shell.titleEl.textContent = t('mcx.routeHeading');
    this.shell.subEl.textContent = activeSound;
    this.shell.subEl.hidden = false;

    this.shell.body.innerHTML = buildRouteModalHtml(p, ps, this.catalog, [], this.getDevices());
    wireRouteCoverPopups(this.shell.body, this.catalog);
    this.bindEvents();
  }

  private bindEvents(): void {
    const p = this.currentPart, ps = this.opts.getPartState(p), b = this.opts.bridge;
    const tag = `P${String(p + 1).padStart(2, '0')}`;
    this.shell.body.querySelectorAll<HTMLElement>('[data-act="close"]').forEach((el) => el.addEventListener('click', () => this.close()));
    this.shell.body.querySelectorAll<HTMLButtonElement>('[data-kind]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const next = btn.dataset.kind === 'drum_map' ? 'drum_map' : 'chromatic';
        ps.kind = next; b.setParam(p, 'partKind', next === 'drum_map' ? 1 : 0);
        b.requestPartEngineState(p);
        this.opts.setLcdLine2(`${tag} FORMAT: ${next === 'drum_map' ? 'DRUM' : 'CHROMATIC'}`);
        this.opts.onPartUpdated(p); this.render();
      });
    });
    this.shell.body.querySelectorAll<HTMLButtonElement>('[data-route]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const mode = parseInt(btn.dataset.route ?? '0', 10);
        ps.routeMode = mode; b.setParam(p, 'routeMode', mode);
        if (mode === 1) {
          ps.engineTypeIndex = 1; ps.engineTypeId = 'external_midi';
          ps.name = 'External MIDI'; ps.coverUrl = undefined; ps.soundBankId = undefined; ps.soundBankName = undefined; ps.factoryPresetIndex = undefined;
          b.selectPartEngineType(p, 1);
        } else if (ps.engineTypeIndex === 1 || ps.engineTypeId === 'external_midi') {
          ps.engineTypeIndex = 0; ps.engineTypeId = 'structured_rompler';
          ps.name = ''; ps.coverUrl = undefined; ps.soundBankId = undefined; ps.soundBankName = undefined; ps.factoryPresetIndex = undefined;
          b.selectPartEngineType(p, 0); b.requestPartEngineState(p);
        }
        b.requestPartPresets(p);
        this.opts.setLcdLine2(`${tag} DESTINO: ${mode === 1 ? 'EXT MIDI' : mode === 2 ? 'A+B LAYER' : 'INTERNAL'}`);
        this.opts.onPartUpdated(p); this.render();
      });
    });
    const selectEngine = (idx: number): void => {
      const desc = this.catalog.find((e) => e.index === idx);
      ps.engineTypeIndex = idx; ps.engineTypeId = desc?.typeId || ps.engineTypeId;
      ps.name = ''; ps.coverUrl = undefined; ps.soundBankId = undefined; ps.soundBankName = undefined; ps.factoryPresetIndex = 0;
      b.selectPartEngineType(p, idx, desc?.typeId); ensureEngineWaveDependencies(desc?.typeId, b);
      if (desc?.supportsDrumMode === false) { ps.kind = 'chromatic'; b.setParam(p, 'partKind', 0); }
      else if (desc?.supportsChromaticMode === false) { ps.kind = 'drum_map'; b.setParam(p, 'partKind', 1); }
      b.requestPartPresets(p); b.requestPartEngineState(p);
      this.opts.setLcdLine2(`${tag} MOTOR: ${desc?.displayName ?? idx}`);
      this.opts.onPartUpdated(p); this.render();
    };
    this.shell.body.querySelectorAll<HTMLButtonElement>('[data-engine-idx]').forEach((btn) => btn.addEventListener('click', () => {
      const idx = parseInt(btn.dataset.engineIdx ?? '', 10); if (!Number.isNaN(idx)) selectEngine(idx);
    }));
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-route-engine')?.addEventListener('change', (ev) => {
      selectEngine(parseInt((ev.target as HTMLSelectElement).value, 10));
    });
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-route-in-port')?.addEventListener('change', (ev) => {
      const portIdx = parseInt((ev.target as HTMLSelectElement).value, 10);
      const dev = portIdx > 0 ? this.getDevices().inputs.find((d) => d.portIndex === portIdx) : undefined;
      ps.midiInPortIndex = portIdx; ps.midiInDeviceName = dev?.name ?? '';
      if (dev && !dev.enabled && b.isNative) b.setMidiDeviceEnabled('input', dev.id, true);
      b.setPartMidiDevice(p, 'input', portIdx, dev?.name ?? '');
      this.opts.setLcdLine2(`${tag} MIDI IN: ${dev ? dev.name : portIdx === 0 ? 'DAW' : 'SEQ'}`); this.opts.onPartUpdated(p); this.render();
    });
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-route-port')?.addEventListener('change', (ev) => {
      const portIdx = parseInt((ev.target as HTMLSelectElement).value, 10);
      const dev = portIdx > 0 ? this.getDevices().outputs.find((d) => d.portIndex === portIdx) : undefined;
      ps.midiPortIndex = portIdx; ps.midiOutDeviceName = dev?.name ?? '';
      if (dev && !dev.enabled && b.isNative) b.setMidiDeviceEnabled('output', dev.id, true);
      b.setPartMidiDevice(p, 'output', portIdx, dev?.name ?? '');
      this.opts.setLcdLine2(`${tag} MIDI OUT: ${dev ? dev.name : 'DAW'}`);
      this.opts.onPartUpdated(p); this.render();
    });
    this.shell.body.querySelector('[data-act="refresh-midi"]')?.addEventListener('click', () => b.refreshMidiDevices());
    this.shell.body.querySelector<HTMLSelectElement>('#mcx-route-ch')?.addEventListener('change', (ev) => {
      const ch = parseInt((ev.target as HTMLSelectElement).value, 10);
      ps.midiChannel = ch; b.setParam(p, 'partMidiChannel', ch);
      this.opts.setLcdLine2(`${tag} MIDI CH ${ch}`); this.opts.onPartUpdated(p); this.render();
    });
    this.shell.body.querySelector('[data-act="toggle-tr"]')?.addEventListener('click', () => {
      const next = ps.followTranspose === false; ps.followTranspose = next; b.setParam(p, 'partFollowTranspose', next ? 1 : 0); this.render();
    });
    this.shell.body.querySelector('[data-act="audition"]')?.addEventListener('click', () => {
      void b.enableAudio(); const note = ps.kind === 'drum_map' ? 36 : 60;
      b.noteOn(p, note, 0.85); setTimeout(() => b.noteOff(p, note), 280);
    });
    this.shell.body.querySelectorAll<HTMLElement>('[data-act="open-tone"]').forEach((el) => el.addEventListener('click', () => {
      this.close(); this.opts.onOpenToneDrawer(p);
    }));
    bindHardwareRouteControls({ bridge: b, part: p, root: this.shell.body, getPartState: this.opts.getPartState, onPartUpdated: this.opts.onPartUpdated, setLcdLine2: this.opts.setLcdLine2, render: () => this.render() });
  }
}
