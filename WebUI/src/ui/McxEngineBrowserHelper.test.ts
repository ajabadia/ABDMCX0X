import { describe, expect, it } from 'vitest';
import { getEngineMetadata, registerEngineMetadata } from '@abdsynths/shared/components/synth-engines';
import { DEFAULT_ENGINE_CATALOG } from './McxEngineCatalogDefaults';
import { matchesEngineQuery, renderEngineBrowserHtml } from './McxEngineBrowserHelper';

const INTERNAL = DEFAULT_ENGINE_CATALOG.filter((e) => e.typeId !== 'external_midi');

describe('McxEngineBrowserHelper', () => {
  it('matches by name, badge, category tag, description, and numeric ID (accent-insensitive)', () => {
    const d50 = INTERNAL.find((e) => e.typeId === 'la50_synth')!;
    const tr808 = INTERNAL.find((e) => e.typeId === 'tr808_synth')!;
    const mc303 = INTERNAL.find((e) => e.typeId === 'mc303_synth')!;
    expect(matchesEngineQuery(d50, 'd-50')).toBe(true);
    expect(matchesEngineQuery(d50, 'D50')).toBe(true);
    expect(matchesEngineQuery(d50, 'sintesis linear')).toBe(true);
    expect(matchesEngineQuery(d50, '#20')).toBe(true);
    expect(matchesEngineQuery(tr808, 'drums')).toBe(true);
    expect(matchesEngineQuery(tr808, 'acento')).toBe(true);
    expect(matchesEngineQuery(mc303, 'groovebox')).toBe(true);
    expect(matchesEngineQuery(mc303, 'tb3')).toBe(false);
  });

  it('renders all 25 internal engines in category mode without dropping any', () => {
    const html = renderEngineBrowserHtml(INTERNAL, 0, { category: 'all', query: '', viewMode: 'cards', sortMode: 'category' }, 'Motores');
    const cardCount = (html.match(/data-engine-idx="/g) || []).length;
    expect(cardCount).toBe(INTERNAL.length);
  });

  it('supports compact grid, compact list, and alphabetical sorting', () => {
    const gridHtml = renderEngineBrowserHtml(INTERNAL, 0, { category: 'all', query: '', viewMode: 'grid-compact', sortMode: 'id' }, 'Motores');
    expect(gridHtml).toContain('mcx-route-engine-grid is-compact');
    expect(gridHtml).toContain('is-view-grid-compact');

    const listHtml = renderEngineBrowserHtml(INTERNAL, 0, { category: 'all', query: '', viewMode: 'list', sortMode: 'alpha' }, 'Motores');
    expect(listHtml).toContain('mcx-route-engine-list');
    expect(listHtml).toContain('is-view-list');
    const posAbyss = listHtml.indexOf('AbyssMind Poly');
    const posTr909 = listHtml.indexOf('Roland TR-909');
    expect(posAbyss).toBeGreaterThan(-1);
    expect(posTr909).toBeGreaterThan(posAbyss);
  });

  it('shows empty state when search has no matches', () => {
    const html = renderEngineBrowserHtml(INTERNAL, 0, { category: 'all', query: 'zzzznoexiste', viewMode: 'cards', sortMode: 'category' }, 'Motores');
    expect(html).toContain('data-act="reset-filters"');
  });

  it('distinguishes BNK, SYX, and FAC bank format tags and makes them searchable', () => {
    const d50 = INTERNAL.find((e) => e.typeId === 'la50_synth')!;
    const s950 = INTERNAL.find((e) => e.typeId === 'akai_s950_synth')!;
    const tb303 = INTERNAL.find((e) => e.typeId === 'tb303_synth')!;
    expect(matchesEngineQuery(d50, 'syx')).toBe(true);
    expect(matchesEngineQuery(s950, 'bnk')).toBe(true);
    expect(matchesEngineQuery(tb303, 'fac')).toBe(true);
    const html = renderEngineBrowserHtml([d50, s950, tb303], 0, { category: 'all', query: '', viewMode: 'cards', sortMode: 'id' }, 'Motores');
    expect(html).toContain('SYX');
    expect(html).toContain('BNK');
    expect(html).toContain('FAC');
  });

  it('preserves canonical SSOT metadata when panel files call registerEngineMetadata', () => {
    registerEngineMetadata('la50_synth', { typeId: 'la50_synth', displayName: 'OLD', shortBadge: 'OLD', category: 'synth' });
    const m = getEngineMetadata('la50_synth');
    expect(m.category).toBe('hybrid_la');
    expect(m.shortBadge).toBe('D50');
    expect(m.displayName).toBe('Roland D-50');
  });
});
