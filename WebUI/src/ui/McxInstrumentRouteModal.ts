/**
 * ABDMCX0X -- McxInstrumentRouteModal.ts
 * Modal to configure per-part format (CHR/DRM), route (INT/EXT/A+B),
 * synthesis engine slot, factory preset, and external MIDI port/channel.
 */

import { hideCoverHoverPopover, createModalDialog, type ModalDialogInstance } from '@abdsynths/shared/components';
import type { McxEngineDescriptorDto, McxHostBridge, McxMidiDevicesDto, McxPartPresetsDto } from '../bridge/McxHostBridge';
import { DEFAULT_ENGINE_CATALOG, mergeEngineCatalog } from './McxEngineCatalogDefaults';
import { buildRouteModalHtml, wireRouteCoverPopups } from './McxInstrumentRouteModalView';
import { bindRouteModalEvents } from './McxInstrumentRouteModalEvents';
import type { EngineBrowserState, EngineSortMode, EngineViewMode } from './McxEngineBrowserHelper';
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
  private browserState: EngineBrowserState = {
    category: 'all',
    query: '',
    viewMode: (typeof localStorage !== 'undefined' && (localStorage.getItem('mcx.routeModal.view') as EngineViewMode)) || 'cards',
    sortMode: (typeof localStorage !== 'undefined' && (localStorage.getItem('mcx.routeModal.sort') as EngineSortMode)) || 'category',
  };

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

    const prevSearch = this.shell.body.querySelector<HTMLInputElement>('#mcx-route-search');
    const keepFocus = prevSearch && document.activeElement === prevSearch;
    const selStart = prevSearch?.selectionStart ?? null;
    this.shell.body.innerHTML = buildRouteModalHtml(p, ps, this.catalog, [], this.getDevices(), this.browserState);
    wireRouteCoverPopups(this.shell.body, this.catalog);
    this.bindEvents();
    if (keepFocus) {
      const nextSearch = this.shell.body.querySelector<HTMLInputElement>('#mcx-route-search');
      if (nextSearch) { nextSearch.focus(); if (selStart !== null) nextSearch.setSelectionRange(selStart, selStart); }
    }
  }

  private bindEvents(): void {
    const p = this.currentPart;
    bindRouteModalEvents({
      body: this.shell.body,
      part: p,
      partState: this.opts.getPartState(p),
      bridge: this.opts.bridge,
      catalog: this.catalog,
      browserState: this.browserState,
      getDevices: () => this.getDevices(),
      getPartState: this.opts.getPartState,
      onPartUpdated: this.opts.onPartUpdated,
      onOpenToneDrawer: this.opts.onOpenToneDrawer,
      setLcdLine2: this.opts.setLcdLine2,
      close: () => this.close(),
      render: () => this.render(),
    });
  }
}
