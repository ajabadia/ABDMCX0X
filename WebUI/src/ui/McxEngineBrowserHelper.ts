/**
 * ABDMCX0X -- McxEngineBrowserHelper.ts
 * View modes, sorting, category chips, and live search for the instrument picker.
 * Strict line limit: < 200 lines.
 */

import { ENGINE_CATEGORIES, getEngineMetadata } from '@abdsynths/shared/components/synth-engines';
import type { McxEngineDescriptorDto } from '../bridge/McxHostBridge';

export type EngineViewMode = 'cards' | 'grid-compact' | 'list';
export type EngineSortMode = 'category' | 'alpha' | 'id';

export interface EngineBrowserState {
  category: string;
  query: string;
  viewMode: EngineViewMode;
  sortMode: EngineSortMode;
}

const esc = (s: any): string => String(s ?? '').replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');
const norm = (s: string): string => s.normalize('NFD').replace(/[\u0300-\u036f]/g, '').toLowerCase();

const ICO_CARDS = '<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.5"><rect x="1.5" y="2" width="5.5" height="5" rx="1"/><rect x="9" y="2" width="5.5" height="5" rx="1"/><rect x="1.5" y="9" width="5.5" height="5" rx="1"/><rect x="9" y="9" width="5.5" height="5" rx="1"/></svg>';
const ICO_GRID = '<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.5"><rect x="1.5" y="2" width="3.2" height="3.2" rx="0.6"/><rect x="6.4" y="2" width="3.2" height="3.2" rx="0.6"/><rect x="11.3" y="2" width="3.2" height="3.2" rx="0.6"/><rect x="1.5" y="6.4" width="3.2" height="3.2" rx="0.6"/><rect x="6.4" y="6.4" width="3.2" height="3.2" rx="0.6"/><rect x="11.3" y="6.4" width="3.2" height="3.2" rx="0.6"/><rect x="1.5" y="10.8" width="3.2" height="3.2" rx="0.6"/><rect x="6.4" y="10.8" width="3.2" height="3.2" rx="0.6"/><rect x="11.3" y="10.8" width="3.2" height="3.2" rx="0.6"/></svg>';
const ICO_LIST = '<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.5"><path d="M2 3.5h12M2 8h12M2 12.5h12"/></svg>';
const ICO_SEARCH = '<svg viewBox="0 0 16 16" width="13" height="13" fill="none" stroke="currentColor" stroke-width="1.6"><circle cx="7" cy="7" r="4.5"/><path d="M10.5 10.5L14 14"/></svg>';

const FALLBACK_CAT = { id: 'other', label: 'Otros', shortLabel: 'OTROS', accentToken: 'var(--color-accent)' };
const SYX_BANK_IDS = new Set(['abyssmind_synth', 'mikrovius_synth', 'pro800_synth', 'la50_synth', 'd110_synth', 'cm32_synth', 'jv880_synth', 'matrix6k_synth']);
const ABDBANK_IDS = new Set(['structured_rompler', 'u220_synth', 'd70_synth', 'emulator1_synth', 'emax_synth', 'eos_synth', 'akai_s950_synth', 'akai_s3k_synth', 'akai_s56_synth', 'akai_z48_synth', 'roland_s7xx_synth', 'mc303_synth', 'sys1m_synth']);

function getBankFormatTag(e: McxEngineDescriptorDto): 'BNK' | 'SYX' | 'FAC' {
  if (SYX_BANK_IDS.has(e.typeId)) return 'SYX';
  if (ABDBANK_IDS.has(e.typeId) || e.supportsBankArchives) return 'BNK';
  return 'FAC';
}

export function resolveEngineCategory(typeId: string) {
  const cid = getEngineMetadata(typeId).category || 'other';
  return ENGINE_CATEGORIES.find((c) => c.id === cid) || FALLBACK_CAT;
}

export function matchesEngineQuery(e: McxEngineDescriptorDto, rawQuery: string): boolean {
  const q = norm(rawQuery.trim());
  if (!q) return true;
  const m = getEngineMetadata(e.typeId);
  const cat = resolveEngineCategory(e.typeId);
  const idStr = `#${String(e.index).padStart(2, '0')} ${e.index}`;
  const bankTag = getBankFormatTag(e);
  const bankWords = bankTag === 'SYX' ? 'syx sysex bank banco' : bankTag === 'BNK' ? 'bnk bank abdbank banco' : 'fac factory fabrica';
  const caps = `${e.supportsDrumMode !== false ? 'chr drm drum' : 'chr chromatic'} ${bankWords}`;
  const haystack = norm([
    m.displayName, e.displayName, m.shortBadge, e.typeId,
    cat.label, cat.shortLabel, m.description || '', idStr, caps,
  ].join(' '));
  return q.split(/\s+/).every((tok) => haystack.includes(tok));
}

function compareEngines(a: McxEngineDescriptorDto, b: McxEngineDescriptorDto, sortMode: EngineSortMode): number {
  if (sortMode === 'alpha') {
    const na = getEngineMetadata(a.typeId).displayName || a.displayName || '';
    const nb = getEngineMetadata(b.typeId).displayName || b.displayName || '';
    return na.localeCompare(nb, 'es', { sensitivity: 'base' });
  }
  return a.index - b.index;
}

function renderEngineCard(e: McxEngineDescriptorDto, engIdx: number, viewMode: EngineViewMode): string {
  const m = getEngineMetadata(e.typeId);
  const cat = resolveEngineCategory(e.typeId);
  const name = m.displayName || e.displayName;
  const isAct = e.index === engIdx;
  const thumb = m.defaultImage
    ? `<img class="mcx-route-engine-thumb" src="${esc(m.defaultImage)}" alt="${esc(name)}" />`
    : `<span class="mcx-route-engine-ico">${m.iconSvg}</span>`;
  const idTag = `#${String(e.index).padStart(2, '0')}`;
  const capParts = [e.supportsDrumMode !== false ? 'CHR+DRM' : 'CHR', getBankFormatTag(e)];
  if (e.maxRecommendedInstances) capParts.push(`${e.maxRecommendedInstances}V`);
  const capStr = capParts.join(' · ');
  const catPill = `<span class="mcx-route-engine-tag">${esc(cat.shortLabel)}</span>`;
  const cls = `mcx-route-engine-card is-view-${viewMode}${isAct ? ' is-active' : ''}`;

  if (viewMode === 'list') {
    return `<button type="button" class="${cls}" data-engine-idx="${e.index}" style="--cat-accent:${cat.accentToken}" aria-pressed="${isAct}" title="${esc(m.description || name)}">
      <span class="mcx-route-engine-thumb-wrap" data-cover-engine="${esc(e.typeId)}">${thumb}</span>
      <span class="mcx-route-engine-badge">${esc(m.shortBadge)}</span>
      <span class="mcx-route-engine-id">${idTag}</span>
      <span class="mcx-route-engine-name">${esc(name)}</span>
      ${catPill}
      <span class="mcx-route-engine-mode">${capStr}</span>
      <span class="mcx-route-engine-desc">${esc(m.description || '')}</span>
    </button>`;
  }

  if (viewMode === 'grid-compact') {
    return `<button type="button" class="${cls}" data-engine-idx="${e.index}" style="--cat-accent:${cat.accentToken}" aria-pressed="${isAct}" title="${esc(m.description || name)}">
      <span class="mcx-route-engine-thumb-wrap" data-cover-engine="${esc(e.typeId)}">${thumb}</span>
      <span class="mcx-route-engine-meta">
        <span class="mcx-route-engine-head"><span class="mcx-route-engine-badge">${esc(m.shortBadge)}</span><span class="mcx-route-engine-mode">${idTag}</span></span>
        <span class="mcx-route-engine-name">${esc(name)}</span>
        <span class="mcx-route-engine-sub">${catPill}</span>
      </span>
    </button>`;
  }

  return `<button type="button" class="${cls}" data-engine-idx="${e.index}" style="--cat-accent:${cat.accentToken}" aria-pressed="${isAct}" title="${esc(m.description || name)}">
    <span class="mcx-route-engine-thumb-wrap" data-cover-engine="${esc(e.typeId)}">${thumb}</span>
    <span class="mcx-route-engine-meta">
      <span class="mcx-route-engine-head"><span class="mcx-route-engine-badge">${esc(m.shortBadge)}</span><span class="mcx-route-engine-mode">${idTag} · ${capStr}</span></span>
      <span class="mcx-route-engine-name">${esc(name)}</span>
      <span class="mcx-route-engine-desc">${catPill} ${esc(m.description || '')}</span>
    </span>
  </button>`;
}

export function renderEngineBrowserHtml(
  internalEngines: McxEngineDescriptorDto[],
  engIdx: number,
  state: EngineBrowserState,
  ariaLabel: string
): string {
  const searched = internalEngines.filter((e) => matchesEngineQuery(e, state.query));
  const byCatAll = new Map<string, number>();
  for (const e of searched) {
    const cid = resolveEngineCategory(e.typeId).id;
    byCatAll.set(cid, (byCatAll.get(cid) ?? 0) + 1);
  }
  const orderedCats = [...ENGINE_CATEGORIES, FALLBACK_CAT].filter((c) => {
    // Keep category chips visible when they have matches in the base list.
    return internalEngines.some((e) => resolveEngineCategory(e.typeId).id === c.id);
  });

  const chip = (id: string, lbl: string, n: number, accent?: string) => (
    `<button type="button" class="mcx-route-cat-chip${state.category === id ? ' is-active' : ''}${n === 0 && id !== 'all' ? ' is-empty' : ''}" data-cat-filter="${esc(id)}"${accent ? ` style="--cat-accent:${accent}"` : ''}>${accent ? '<span class="mcx-route-cat-dot"></span>' : ''}<span>${esc(lbl)}</span><span class="mcx-route-cat-count">${n}</span></button>`
  );
  const chips = [chip('all', 'TODOS', searched.length), ...orderedCats.map((c) => chip(c.id, c.shortLabel, byCatAll.get(c.id) ?? 0, c.accentToken))].join('');

  const filtered = (state.category === 'all' ? searched : searched.filter((e) => resolveEngineCategory(e.typeId).id === state.category))
    .slice()
    .sort((a, b) => compareEngines(a, b, state.sortMode));

  const viewBtn = (mode: EngineViewMode, icon: string, label: string) => (
    `<button type="button" class="mcx-route-view-btn${state.viewMode === mode ? ' is-active' : ''}" data-view-mode="${mode}" title="${esc(label)}" aria-label="${esc(label)}" aria-pressed="${state.viewMode === mode}">${icon}</button>`
  );

  const toolbar = `<div class="mcx-route-toolbar">
    <div class="mcx-route-search-wrap">
      <span class="mcx-route-search-ico">${ICO_SEARCH}</span>
      <input type="search" class="mcx-route-search" id="mcx-route-search" placeholder="Buscar nombre, etiqueta, ID o descripción..." value="${esc(state.query)}" autocomplete="off" />
      ${state.query ? '<button type="button" class="mcx-route-search-clear" data-act="clear-search" aria-label="Limpiar búsqueda">&times;</button>' : ''}
    </div>
    <div class="mcx-route-toolbar-controls">
      <label class="mcx-route-sort-wrap">
        <span class="mcx-route-sort-lbl">Orden</span>
        <select class="mcx-route-sort-select" id="mcx-route-sort">
          <option value="category"${state.sortMode === 'category' ? ' selected' : ''}>Categoría</option>
          <option value="alpha"${state.sortMode === 'alpha' ? ' selected' : ''}>A–Z</option>
          <option value="id"${state.sortMode === 'id' ? ' selected' : ''}>ID #</option>
        </select>
      </label>
      <div class="mcx-route-view-group" role="group" aria-label="Modo de vista">
        ${viewBtn('cards', ICO_CARDS, 'Tarjetas')}
        ${viewBtn('grid-compact', ICO_GRID, 'Cuadrícula compacta')}
        ${viewBtn('list', ICO_LIST, 'Lista compacta')}
      </div>
    </div>
  </div>`;

  const gridCls = state.viewMode === 'list'
    ? 'mcx-route-engine-list'
    : state.viewMode === 'grid-compact'
      ? 'mcx-route-engine-grid is-compact'
      : 'mcx-route-engine-grid';

  let bodyHtml = '';
  if (filtered.length === 0) {
    bodyHtml = `<div class="mcx-route-empty"><span>No hay motores que coincidan con "${esc(state.query)}".</span><button type="button" class="mcx-route-refresh-btn" data-act="reset-filters">Limpiar filtros</button></div>`;
  } else if (state.sortMode === 'category') {
    const byCat = new Map<string, McxEngineDescriptorDto[]>();
    for (const e of filtered) {
      const cid = resolveEngineCategory(e.typeId).id;
      (byCat.get(cid) ?? byCat.set(cid, []).get(cid)!).push(e);
    }
    bodyHtml = orderedCats
      .filter((c) => byCat.has(c.id))
      .map((c) => {
        const list = byCat.get(c.id)!;
        return `<section class="mcx-route-cat-group" data-cat-group="${esc(c.id)}" style="--cat-accent:${c.accentToken}"><div class="mcx-route-cat-heading"><span class="mcx-route-cat-dot"></span><span>${esc(c.label)}</span><span class="mcx-route-cat-heading-count">${list.length}</span></div><div class="${gridCls}">${list.map((e) => renderEngineCard(e, engIdx, state.viewMode)).join('')}</div></section>`;
      }).join('');
  } else {
    bodyHtml = `<div class="${gridCls}">${filtered.map((e) => renderEngineCard(e, engIdx, state.viewMode)).join('')}</div>`;
  }

  return `${toolbar}<div class="mcx-route-cat-bar" role="tablist" aria-label="Categorías de motores">${chips}</div><div class="mcx-route-cat-groups" role="group" aria-label="${esc(ariaLabel)}">${bodyHtml}</div>`;
}
