/**
 * ABDMCX0X -- McxSongDrawer.ts
 * Bottom-up sliding Song Mode & Live Scenes Manager (mutually exclusive with Tone/Pads drawers).
 */

import type { McxSceneSlotDto, McxSongBridge, McxSongScenesStateDto } from '../bridge/McxSongBridge';
import { t } from '../i18n/mcxI18n';
import { createDefaultBankLayout, type McxBankLayoutData } from './McxBankLayout';
import type { McxPartUiState } from './McxPartState';
import { bindSongDrawerEvents } from './McxSongDrawerEvents';
import {
  buildSceneCardsHtml,
  buildSceneInspectorHtml,
  buildSongBlocksHtml,
  buildSongDrawerShellHtml,
  ensureMuteMask64,
} from './McxSongDrawerViews';

export interface McxSongDrawerOptions {
  hostEl: HTMLElement;
  songBridge: McxSongBridge;
  getState: () => McxSongScenesStateDto;
  getBankLayout?: () => McxBankLayoutData;
  getPartsState?: () => McxPartUiState[];
  setLcdLine2?: (msg: string) => void;
  onStateMutated: () => void;
  onOpenExport?: () => void;
  onClose?: () => void;
}

export class McxSongDrawer {
  private readonly el: HTMLElement;
  private readonly opts: McxSongDrawerOptions;
  private opened = false;
  private selectedScene = 0;
  private selectedBlock = 0;

  constructor(opts: McxSongDrawerOptions) {
    this.opts = opts;
    this.el = document.createElement('div');
    this.el.className = 'mcx-bottom-drawer mcx-song-drawer';
    this.el.id = 'mcx-song-drawer';
    this.el.setAttribute('role', 'region');
    this.el.setAttribute('aria-label', 'Song Mode & Live Scenes');
    this.el.innerHTML = buildSongDrawerShellHtml();
    opts.hostEl.appendChild(this.el);
    this.bindEvents();
  }

  public isOpen(): boolean { return this.opened; }
  public toggle(focusScene?: number): void { if (this.opened) this.close(); else this.open(focusScene); }

  public open(focusScene?: number): void {
    if (typeof focusScene === 'number' && focusScene >= 0 && focusScene < 8) this.selectedScene = focusScene;
    this.opened = true;
    this.el.classList.add('is-open');
    this.opts.songBridge.requestState();
    this.renderAll();
  }

  public close(): void { this.opened = false; this.el.classList.remove('is-open'); this.opts.onClose?.(); }

  public refreshLocale(): void {
    if (document.activeElement?.id === 'mcx-sc-name-input') return;
    this.el.innerHTML = buildSongDrawerShellHtml();
    this.bindEvents();
    this.renderAll();
  }

  public renderAll(): void {
    if (!this.opened) return;
    const st = this.opts.getState();
    const layout = this.opts.getBankLayout?.() ?? createDefaultBankLayout();
    const parts = this.opts.getPartsState?.() ?? [];
    this.selectedScene = Math.max(0, Math.min(7, this.selectedScene));
    this.selectedBlock = st.blocks.length > 0 ? Math.max(0, Math.min(st.blocks.length - 1, this.selectedBlock)) : 0;

    const grid = this.el.querySelector('#mcx-scenes-grid');
    if (grid) grid.innerHTML = buildSceneCardsHtml(st, this.selectedScene, layout);
    const insp = this.el.querySelector('#mcx-scene-inspector');
    const sc: McxSceneSlotDto = st.scenes[this.selectedScene] ?? {
      index: this.selectedScene, name: `S${this.selectedScene + 1}`, muteMask: 0, muteMask64: [0, 0, 0, 0], transpose: 0,
    };
    if (insp && document.activeElement?.id !== 'mcx-sc-name-input') {
      insp.innerHTML = buildSceneInspectorHtml(sc, this.selectedScene, layout, parts);
    }
    const list = this.el.querySelector('#mcx-song-blocks-list');
    if (list) list.innerHTML = buildSongBlocksHtml(st.blocks, st.scenes, st.songBlockIdx, st.songBarInBlock, st.songMode, this.selectedBlock);
    this.syncLiveStatus();
  }

  public syncLiveStatus(): void {
    if (!this.opened) return;
    const st = this.opts.getState();
    this.el.querySelector('#mcx-song-mode-live')?.classList.toggle('is-active', !st.songMode);
    this.el.querySelector('#mcx-song-mode-song')?.classList.toggle('is-active', st.songMode);
    const loopBtn = this.el.querySelector('#mcx-song-loop-btn');
    loopBtn?.classList.toggle('is-active', st.songLoop);
    loopBtn?.setAttribute('aria-pressed', st.songLoop ? 'true' : 'false');

    const totalEl = this.el.querySelector('#mcx-song-total-bars');
    if (totalEl) totalEl.textContent = `${t('mcx.totalBars')}: ${st.blocks.reduce((sum, b) => sum + b.bars, 0)}`;

    const pill = this.el.querySelector('#mcx-song-live-status');
    if (pill) {
      const qTxt = st.queuedScene >= 0 ? ` -> S${st.queuedScene + 1} (${t('mcx.queuedLabel')})` : '';
      pill.textContent = st.songMode && st.blocks.length > 0
        ? `BLK ${st.songBlockIdx + 1}/${st.blocks.length} · ${t('mcx.barWord')} ${st.songBarInBlock + 1} · S${st.activeScene + 1}`
        : `S${st.activeScene + 1} · ${st.scenes[st.activeScene]?.name ?? ''}${qTxt}`;
    }

    this.el.querySelectorAll<HTMLElement>('[data-scene-card]').forEach((c, i) => {
      c.classList.toggle('is-active', i === st.activeScene);
      c.classList.toggle('is-queued', i === st.queuedScene);
    });
    this.el.querySelectorAll<HTMLElement>('[data-blk-row]').forEach((row, i) => {
      const playingBlk = st.songMode && i === st.songBlockIdx;
      row.classList.toggle('is-playing', playingBlk);
      const prog = row.querySelector<HTMLElement>('[data-blk-prog]');
      if (prog && st.blocks[i]) prog.textContent = playingBlk ? `${st.songBarInBlock + 1}/${st.blocks[i].bars}` : '';
    });
  }

  private commitSceneEdit(sc: McxSceneSlotDto): void {
    const mask64 = ensureMuteMask64(sc);
    this.opts.songBridge.updateScene(this.selectedScene, sc.muteMask, sc.transpose, sc.name, mask64);
    this.opts.onStateMutated();
    this.renderAll();
  }

  private commitArrangement(renderNow = true): void {
    const st = this.opts.getState();
    this.opts.songBridge.setSongArrangement(st.blocks, st.songLoop);
    this.opts.onStateMutated();
    if (renderNow) this.renderAll();
  }

  private bindEvents(): void {
    bindSongDrawerEvents({
      el: this.el,
      songBridge: this.opts.songBridge,
      getState: this.opts.getState,
      getBankLayout: this.opts.getBankLayout,
      getPartsState: this.opts.getPartsState,
      setLcdLine2: this.opts.setLcdLine2,
      onOpenExport: this.opts.onOpenExport,
      isOpened: () => this.opened,
      getSelectedScene: () => this.selectedScene,
      setSelectedScene: (idx) => { this.selectedScene = idx; },
      getSelectedBlock: () => this.selectedBlock,
      setSelectedBlock: (idx) => { this.selectedBlock = idx; },
      close: () => this.close(),
      renderAll: () => this.renderAll(),
      syncLiveStatus: () => this.syncLiveStatus(),
      commitSceneEdit: (sc) => this.commitSceneEdit(sc),
      commitArrangement: (r) => this.commitArrangement(r),
      onStateMutated: this.opts.onStateMutated,
    });
  }
}
