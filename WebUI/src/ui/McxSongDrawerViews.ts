/**
 * ABDMCX0X -- McxSongDrawerViews.ts
 * Stateless HTML template builders for Song Mode & Bar-Quantized Live Scenes Drawer.
 */

import type { McxSceneSlotDto, McxSongScenesStateDto } from '../bridge/McxSongBridge';
import { t } from '../i18n/mcxI18n';
import {
  BANK_COLOR_VARS,
  BANK_LETTERS,
  createDefaultBankLayout,
  formatSlotLabel,
  SLOTS_PER_BANK,
  type McxBankLayoutData,
} from './McxBankLayout';
import { ICON_CLOSE, ICON_PLAY } from './mcxIcons';
import type { McxPartUiState } from './McxPartState';
import {
  countLayoutMutes,
  ensureMuteMask64,
  escHtml,
  fmtSigned,
  isPartMutedInMask64,
} from './McxSongMaskHelpers';

export {
  countLayoutMutes,
  ensureMuteMask64,
  escHtml,
  isPartMutedInMask64,
  toggleBankMutedInMask64,
  togglePartMutedInMask64,
} from './McxSongMaskHelpers';
export { applySongBlockListAction, buildSongBlocksHtml } from './McxSongBlockViews';

export function buildSongDrawerShellHtml(): string {
  return `
    <div class="mcx-drawer-head mcx-song-head">
      <div class="mcx-drawer-title-row">
        <span class="mcx-drawer-title-accent">SONG / SCENES</span>
        <h3 class="mcx-drawer-title" id="mcx-song-title">${t('mcx.songDrawerTitle')}</h3>
        <span class="mcx-song-live-pill" id="mcx-song-live-status">S1 · LIVE</span>
      </div>
      <div class="mcx-song-head-actions">
        <div class="mcx-song-mode-seg" role="group" aria-label="Mode">
          <button type="button" class="mcx-seg-btn is-active" id="mcx-song-mode-live">${t('mcx.liveModeLabel')}</button>
          <button type="button" class="mcx-seg-btn" id="mcx-song-mode-song">${t('mcx.songModeLabel')}</button>
        </div>
        <button type="button" class="mcx-song-pill-btn is-active" id="mcx-song-loop-btn" aria-pressed="true">${t('mcx.songLoopLabel')}</button>
        <button type="button" class="mcx-song-pill-btn" id="mcx-song-export-btn" title="Export MIDI / WAV">EXPORT</button>
        <button type="button" class="mcx-drawer-close-btn" id="mcx-song-close-btn" title="Cerrar y volver al Mezclador (Esc / M)" aria-label="Cerrar">${ICON_CLOSE}</button>
      </div>
    </div>
    <div class="mcx-drawer-body mcx-song-body">
      <section class="mcx-song-pane" aria-label="Live Scenes">
        <div class="mcx-song-pane-title">${t('mcx.liveScenes')}</div>
        <div class="mcx-scenes-grid" id="mcx-scenes-grid"></div>
        <div class="mcx-scene-inspector" id="mcx-scene-inspector"></div>
      </section>
      <section class="mcx-song-pane" aria-label="Song Blocks">
        <div class="mcx-song-pane-bar">
          <span class="mcx-song-pane-title">${t('mcx.songBlocksTitle')}</span>
          <span class="mcx-song-total-pill" id="mcx-song-total-bars">${t('mcx.totalBars')}: 8</span>
        </div>
        <div class="mcx-song-toolbar">
          <button type="button" class="mcx-song-tool-btn is-accent" id="mcx-song-add-blk">${t('mcx.addBlock')}</button>
          <button type="button" class="mcx-song-tool-btn" id="mcx-song-dup-blk">${t('mcx.duplicateBlock')}</button>
          <button type="button" class="mcx-song-tool-btn is-danger" id="mcx-song-clear-blks">${t('mcx.clearSong')}</button>
        </div>
        <div class="mcx-song-blocks-list" id="mcx-song-blocks-list"></div>
      </section>
    </div>
  `;
}

export function buildSceneCardsHtml(
  state: McxSongScenesStateDto,
  selectedScene: number,
  layout: McxBankLayoutData = createDefaultBankLayout(),
): string {
  return state.scenes.map((sc, i) => {
    const isAct = i === state.activeScene;
    const isQ = i === state.queuedScene;
    const isSel = i === selectedScene;
    const { total, muted } = countLayoutMutes(sc, layout);
    const cls = ['mcx-scene-card', isAct ? 'is-active' : '', isQ ? 'is-queued' : '', isSel ? 'is-selected' : ''].filter(Boolean).join(' ');
    return `
      <div class="${cls}" data-scene-card="${i}" tabindex="0" role="button" aria-label="Scene ${i + 1}: ${escHtml(sc.name)}">
        <div class="mcx-sc-card-top">
          <span class="mcx-sc-idx">S${i + 1}</span>
          <span class="mcx-sc-tr">${fmtSigned(sc.transpose)} st</span>
          <button type="button" class="mcx-sc-play-mini" data-scene-launch="${i}" title="${t('mcx.queueAtBar')}">${ICON_PLAY}</button>
        </div>
        <div class="mcx-sc-name">${escHtml(sc.name)}</div>
        <div class="mcx-sc-meta">${muted === 0 ? `${total}/${total} ON` : `${total - muted}/${total} · ${muted} ${t('mcx.mutedCountUnit')}`}</div>
      </div>
    `;
  }).join('');
}

export function buildSceneInspectorHtml(
  sc: McxSceneSlotDto,
  idx: number,
  layout: McxBankLayoutData = createDefaultBankLayout(),
  parts: McxPartUiState[] = [],
): string {
  const mask64 = ensureMuteMask64(sc);
  const banksHtml = Array.from({ length: layout.bankCount }, (_, b) => {
    const letter = BANK_LETTERS[b];
    const placed = (layout.banks[b] ?? []).filter((pid): pid is number => pid !== null);
    const mutedCount = placed.filter((pid) => isPartMutedInMask64(mask64, pid)).length;
    const allMuted = placed.length > 0 && mutedCount === placed.length;
    const anyMuted = mutedCount > 0;
    const slotsHtml = Array.from({ length: SLOTS_PER_BANK }, (_, s) => {
      const slotLbl = formatSlotLabel(b, s);
      const pid = layout.banks[b]?.[s] ?? null;
      if (pid === null) {
        return `<span class="mcx-sc-mute-empty" aria-hidden="true">${slotLbl}</span>`;
      }
      const isMuted = isPartMutedInMask64(mask64, pid);
      const pName = parts[pid]?.name || `P${String(pid + 1).padStart(2, '0')}`;
      return `<button type="button" class="mcx-sc-mute-btn ${isMuted ? 'is-muted' : 'is-audible'}"
        data-sc-part-mute="${pid}" aria-pressed="${isMuted ? 'true' : 'false'}"
        aria-label="${slotLbl} ${escHtml(pName)}" title="${slotLbl} · P${String(pid + 1).padStart(2, '0')} · ${escHtml(pName)}">${slotLbl}</button>`;
    }).join('');
    return `
      <div class="mcx-sc-bank-row" style="--bank-color:${BANK_COLOR_VARS[b]}">
        <button type="button" class="mcx-sc-bank-mute-btn${allMuted ? ' is-muted' : anyMuted ? ' is-partial' : ''}"
          data-sc-bank-mute="${b}" aria-pressed="${allMuted ? 'true' : 'false'}"
          ${placed.length === 0 ? 'disabled' : ''}
          aria-label="${escHtml(t('mcx.sceneMuteBank'))} ${letter}"
          title="${escHtml(t('mcx.sceneMuteBankHint'))} (${letter})">${letter}</button>
        <div class="mcx-sc-bank-slots">${slotsHtml}</div>
      </div>`;
  }).join('');

  return `
    <div class="mcx-sc-insp-head">
      <span class="mcx-sc-insp-badge">S${idx + 1}</span>
      <input type="text" class="mcx-sc-name-input" id="mcx-sc-name-input" maxlength="18" value="${escHtml(sc.name)}" aria-label="${t('mcx.sceneName')}" />
      <div class="mcx-sc-tr-ctrl" title="${t('mcx.sceneTranspose')}">
        <button type="button" class="mcx-sc-step-btn" id="mcx-sc-tr-dec">-</button>
        <span class="mcx-sc-tr-val" id="mcx-sc-tr-val">${fmtSigned(sc.transpose)} st</span>
        <button type="button" class="mcx-sc-step-btn" id="mcx-sc-tr-inc">+</button>
      </div>
    </div>
    <div class="mcx-sc-insp-actions">
      <button type="button" class="mcx-song-tool-btn is-accent" id="mcx-sc-capture">${t('mcx.captureMixer')}</button>
      <button type="button" class="mcx-song-tool-btn" id="mcx-sc-queue">${t('mcx.queueAtBar')}</button>
      <button type="button" class="mcx-song-tool-btn" id="mcx-sc-now">${t('mcx.launchNow')}</button>
    </div>
    <div class="mcx-sc-mutes-label">${t('mcx.sceneMutes')}</div>
    <div class="mcx-sc-banks-matrix">${banksHtml}</div>
  `;
}
