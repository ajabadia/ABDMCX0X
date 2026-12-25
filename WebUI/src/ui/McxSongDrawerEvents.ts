/**
 * ABDMCX0X -- McxSongDrawerEvents.ts
 * DOM event bindings for McxSongDrawer (scenes, inspector, song blocks).
 */

import type { McxSceneSlotDto, McxSongBridge, McxSongScenesStateDto } from '../bridge/McxSongBridge';
import { createDefaultBankLayout, type McxBankLayoutData } from './McxBankLayout';
import type { McxPartUiState } from './McxPartState';
import { applySongBlockListAction, toggleBankMutedInMask64, togglePartMutedInMask64 } from './McxSongDrawerViews';

export interface SongDrawerEventContext {
  el: HTMLElement;
  songBridge: McxSongBridge;
  getState: () => McxSongScenesStateDto;
  getBankLayout?: () => McxBankLayoutData;
  getPartsState?: () => McxPartUiState[];
  setLcdLine2?: (msg: string) => void;
  onOpenExport?: () => void;
  isOpened: () => boolean;
  getSelectedScene: () => number;
  setSelectedScene: (idx: number) => void;
  getSelectedBlock: () => number;
  setSelectedBlock: (idx: number) => void;
  close: () => void;
  renderAll: () => void;
  syncLiveStatus: () => void;
  commitSceneEdit: (sc: McxSceneSlotDto) => void;
  commitArrangement: (renderNow?: boolean) => void;
  onStateMutated: () => void;
}

export function bindSongDrawerEvents(ctx: SongDrawerEventContext): void {
  const { el, songBridge: b } = ctx;
  el.querySelector('#mcx-song-close-btn')?.addEventListener('click', () => ctx.close());
  window.addEventListener('keydown', (ev) => {
    if (ev.key === 'Escape' && ctx.isOpened()) { ctx.close(); ev.stopPropagation(); }
  });
  el.querySelector('#mcx-song-mode-live')?.addEventListener('click', () => { b.setSongMode(false); ctx.getState().songMode = false; ctx.syncLiveStatus(); ctx.onStateMutated(); });
  el.querySelector('#mcx-song-mode-song')?.addEventListener('click', () => { b.setSongMode(true); ctx.getState().songMode = true; ctx.syncLiveStatus(); ctx.onStateMutated(); });
  el.querySelector('#mcx-song-loop-btn')?.addEventListener('click', () => { const st = ctx.getState(); st.songLoop = !st.songLoop; b.setSongLoop(st.songLoop); ctx.syncLiveStatus(); ctx.onStateMutated(); });
  el.querySelector('#mcx-song-export-btn')?.addEventListener('click', () => ctx.onOpenExport?.());

  el.querySelector('#mcx-song-add-blk')?.addEventListener('click', () => {
    const st = ctx.getState();
    if (st.blocks.length >= 64) return;
    st.blocks.push({ sceneIndex: ctx.getSelectedScene(), bars: 4, transposeOffset: 0 });
    ctx.setSelectedBlock(st.blocks.length - 1);
    ctx.commitArrangement();
  });
  el.querySelector('#mcx-song-dup-blk')?.addEventListener('click', () => {
    const st = ctx.getState();
    if (st.blocks.length >= 64 || st.blocks.length === 0) return;
    const sel = ctx.getSelectedBlock();
    st.blocks.splice(sel + 1, 0, { ...(st.blocks[sel] ?? st.blocks[st.blocks.length - 1]) });
    ctx.setSelectedBlock(Math.min(st.blocks.length - 1, sel + 1));
    ctx.commitArrangement();
  });
  el.querySelector('#mcx-song-clear-blks')?.addEventListener('click', () => {
    ctx.getState().blocks = [{ sceneIndex: 0, bars: 4, transposeOffset: 0 }];
    ctx.setSelectedBlock(0);
    ctx.commitArrangement();
  });

  el.querySelector('#mcx-scenes-grid')?.addEventListener('click', (ev) => {
    const launch = (ev.target as HTMLElement).closest<HTMLElement>('[data-scene-launch]');
    if (launch) { b.triggerScene(Number(launch.dataset.sceneLaunch), false); return; }
    const card = (ev.target as HTMLElement).closest<HTMLElement>('[data-scene-card]');
    if (!card) return;
    const nextScene = Number(card.dataset.sceneCard);
    ctx.setSelectedScene(nextScene);
    if ((ev as MouseEvent).shiftKey) b.captureScene(nextScene);
    ctx.renderAll();
  });
  el.querySelector('#mcx-scenes-grid')?.addEventListener('dblclick', (ev) => {
    const card = (ev.target as HTMLElement).closest<HTMLElement>('[data-scene-card]');
    if (card) b.triggerScene(Number(card.dataset.sceneCard), false);
  });

  el.querySelector('#mcx-scene-inspector')?.addEventListener('click', (ev) => {
    const tgt = ev.target as HTMLElement, selScene = ctx.getSelectedScene();
    const sc = ctx.getState().scenes[selScene];
    if (!sc) return;
    const bankMuteBtn = tgt.closest<HTMLElement>('[data-sc-bank-mute]');
    if (bankMuteBtn) {
      const layout = ctx.getBankLayout?.() ?? createDefaultBankLayout();
      toggleBankMutedInMask64(sc, layout, Number(bankMuteBtn.dataset.scBankMute));
      ctx.commitSceneEdit(sc);
      return;
    }
    const muteBtn = tgt.closest<HTMLElement>('[data-sc-part-mute]');
    if (muteBtn) { togglePartMutedInMask64(sc, Number(muteBtn.dataset.scPartMute)); ctx.commitSceneEdit(sc); return; }
    if (tgt.closest('#mcx-sc-tr-dec')) { sc.transpose = Math.max(-24, sc.transpose - 1); ctx.commitSceneEdit(sc); }
    else if (tgt.closest('#mcx-sc-tr-inc')) { sc.transpose = Math.min(24, sc.transpose + 1); ctx.commitSceneEdit(sc); }
    else if (tgt.closest('#mcx-sc-capture')) {
      b.captureScene(selScene);
      const parts = ctx.getPartsState?.() ?? [];
      const m64: [number, number, number, number] = [0, 0, 0, 0];
      parts.forEach((p, idx) => { if (idx < 64 && p.mute) m64[Math.floor(idx / 16)] |= (1 << (idx % 16)); });
      sc.muteMask64 = m64; sc.muteMask = m64[0];
      ctx.commitSceneEdit(sc);
      ctx.setLcdLine2?.(`SCENE S${selScene + 1} (${sc.name}): MEZCLA CAPTURADA`);
    }
    else if (tgt.closest('#mcx-sc-queue')) {
      b.triggerScene(selScene, false);
      ctx.syncLiveStatus();
      ctx.setLcdLine2?.(`SCENE S${selScene + 1} (${sc.name}): ENCOLADA AL COMPÁS`);
    }
    else if (tgt.closest('#mcx-sc-now')) {
      b.triggerScene(selScene, true);
      ctx.syncLiveStatus();
      ctx.setLcdLine2?.(`SCENE S${selScene + 1} (${sc.name}): APLICADA AHORA`);
    }
  });
  el.querySelector('#mcx-scene-inspector')?.addEventListener('change', (ev) => {
    if ((ev.target as HTMLElement).id !== 'mcx-sc-name-input') return;
    const selScene = ctx.getSelectedScene(), sc = ctx.getState().scenes[selScene];
    if (sc) { sc.name = (ev.target as HTMLInputElement).value.trim().slice(0, 18) || `Scene ${selScene + 1}`; ctx.commitSceneEdit(sc); }
  });

  el.querySelector('#mcx-song-blocks-list')?.addEventListener('click', (ev) => {
    const res = applySongBlockListAction(ev.target as HTMLElement, ctx.getState().blocks, ctx.getSelectedBlock());
    ctx.setSelectedBlock(res.selectedBlock);
    if (res.jumpIdx >= 0) b.jumpSongBlock(res.jumpIdx, false);
    else if (res.changed) ctx.commitArrangement();
  });
  el.querySelector('#mcx-song-blocks-list')?.addEventListener('change', (ev) => {
    const sel = (ev.target as HTMLElement).closest<HTMLSelectElement>('[data-blk-scene]');
    const blk = sel ? ctx.getState().blocks[Number(sel.dataset.blkScene)] : undefined;
    if (blk && sel) { blk.sceneIndex = Number(sel.value); ctx.commitArrangement(false); }
  });
}
