/**
 * ABDMCX0X -- McxSongBlockViews.ts
 * Song arrangement block list HTML builder and list action reducer.
 */

import type { McxSceneSlotDto, McxSongBlockDto } from '../bridge/McxSongBridge';
import { t } from '../i18n/mcxI18n';
import { ICON_CLOSE, ICON_DOWN, ICON_PLAY, ICON_UP } from './mcxIcons';
import { escHtml, fmtSigned } from './McxSongMaskHelpers';

export function buildSongBlocksHtml(blocks: McxSongBlockDto[], scenes: McxSceneSlotDto[], activeBlock: number, barInBlock: number, songMode: boolean, selectedBlock: number): string {
  return blocks.map((blk, i) => {
    const isPlayingBlk = songMode && i === activeBlock;
    const isSel = i === selectedBlock;
    const cls = ['mcx-song-blk-row', isPlayingBlk ? 'is-playing' : '', isSel ? 'is-selected' : ''].filter(Boolean).join(' ');
    const opts = Array.from({ length: 8 }, (_, sIdx) => {
      const sName = scenes[sIdx]?.name ?? `Scene ${sIdx + 1}`;
      return `<option value="${sIdx}"${blk.sceneIndex === sIdx ? ' selected' : ''}>S${sIdx + 1}: ${escHtml(sName)}</option>`;
    }).join('');
    return `
      <div class="${cls}" data-blk-row="${i}">
        <button type="button" class="mcx-blk-jump" data-blk-jump="${i}" title="${t('mcx.queueAtBar')}">${String(i + 1).padStart(2, '0')} ${isPlayingBlk ? ICON_PLAY : ''}</button>
        <select class="mcx-blk-scene-sel" data-blk-scene="${i}" aria-label="Scene">${opts}</select>
        <div class="mcx-blk-step" title="Bars">
          <button type="button" class="mcx-sc-step-btn" data-blk-bars-dec="${i}">-</button>
          <span class="mcx-blk-val">${blk.bars}b</span>
          <button type="button" class="mcx-sc-step-btn" data-blk-bars-inc="${i}">+</button>
        </div>
        <div class="mcx-blk-step" title="Transpose Offset">
          <button type="button" class="mcx-sc-step-btn" data-blk-tr-dec="${i}">-</button>
          <span class="mcx-blk-val">${fmtSigned(blk.transposeOffset)}</span>
          <button type="button" class="mcx-sc-step-btn" data-blk-tr-inc="${i}">+</button>
        </div>
        <span class="mcx-blk-progress" data-blk-prog="${i}">${isPlayingBlk ? `${barInBlock + 1}/${blk.bars}` : ''}</span>
        <div class="mcx-blk-ops">
          <button type="button" class="mcx-sc-step-btn" data-blk-up="${i}" title="Up">${ICON_UP}</button>
          <button type="button" class="mcx-sc-step-btn" data-blk-dn="${i}" title="Down">${ICON_DOWN}</button>
          <button type="button" class="mcx-sc-step-btn is-danger" data-blk-del="${i}" title="Delete">${ICON_CLOSE}</button>
        </div>
      </div>
    `;
  }).join('');
}

export function applySongBlockListAction(tgt: HTMLElement, blocks: McxSongBlockDto[], selectedBlock: number): { changed: boolean; jumpIdx: number; selectedBlock: number } {
  const row = tgt.closest<HTMLElement>('[data-blk-row]');
  let nextSel = row ? Number(row.dataset.blkRow) : selectedBlock;
  const num = (attr: string) => Number(tgt.closest<HTMLElement>(`[${attr}]`)?.getAttribute(attr));
  if (tgt.closest('[data-blk-jump]')) return { changed: false, jumpIdx: num('data-blk-jump'), selectedBlock: nextSel };
  if (tgt.closest('[data-blk-bars-dec]')) { const b = blocks[num('data-blk-bars-dec')]; if (b) { b.bars = Math.max(1, b.bars - 1); return { changed: true, jumpIdx: -1, selectedBlock: nextSel }; } }
  if (tgt.closest('[data-blk-bars-inc]')) { const b = blocks[num('data-blk-bars-inc')]; if (b) { b.bars = Math.min(32, b.bars + 1); return { changed: true, jumpIdx: -1, selectedBlock: nextSel }; } }
  if (tgt.closest('[data-blk-tr-dec]')) { const b = blocks[num('data-blk-tr-dec')]; if (b) { b.transposeOffset = Math.max(-12, b.transposeOffset - 1); return { changed: true, jumpIdx: -1, selectedBlock: nextSel }; } }
  if (tgt.closest('[data-blk-tr-inc]')) { const b = blocks[num('data-blk-tr-inc')]; if (b) { b.transposeOffset = Math.min(12, b.transposeOffset + 1); return { changed: true, jumpIdx: -1, selectedBlock: nextSel }; } }
  if (tgt.closest('[data-blk-up]')) { const idx = num('data-blk-up'); if (idx > 0) { [blocks[idx - 1], blocks[idx]] = [blocks[idx], blocks[idx - 1]]; nextSel = idx - 1; return { changed: true, jumpIdx: -1, selectedBlock: nextSel }; } }
  if (tgt.closest('[data-blk-dn]')) { const idx = num('data-blk-dn'); if (idx < blocks.length - 1) { [blocks[idx], blocks[idx + 1]] = [blocks[idx + 1], blocks[idx]]; nextSel = idx + 1; return { changed: true, jumpIdx: -1, selectedBlock: nextSel }; } }
  if (tgt.closest('[data-blk-del]')) { const idx = num('data-blk-del'); if (blocks.length > 1) { blocks.splice(idx, 1); nextSel = Math.max(0, Math.min(nextSel, blocks.length - 1)); return { changed: true, jumpIdx: -1, selectedBlock: nextSel }; } }
  return { changed: false, jumpIdx: -1, selectedBlock: nextSel };
}
