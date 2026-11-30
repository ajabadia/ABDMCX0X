import { beforeEach, describe, expect, it, vi } from 'vitest';
import { BankCatalogState } from '@abdsynths/shared/components/bank/bankCatalogState.js';
import { McxBankDrawer, type McxCatalogItem } from './McxBankDrawer';
import { renderCatalogGrid, renderCatalogTable } from './McxBankDrawerViews';
import { McxBankFavoritesStorage } from '../app/McxBankFavoritesStorage';
import { isAlgorithmicEngine, requiresPcmWavePool } from '../app/McxEngineKindHelper';
import type { McxHostBridge } from '../bridge/McxHostBridge';

describe('McxBankDrawer & BankManager Slice 2', () => {
  let items: McxCatalogItem[];

  beforeEach(() => {
    localStorage.clear();
    items = [
      { id: 'item_1', name: 'Acid Lead', categoryId: 1, categoryName: 'Bass', sublibrary: 'Factory', engineKind: 'rompler_chromatic', itemType: 1 },
      { id: 'item_2', name: 'TB-303 Acid Line', categoryId: 1, categoryName: 'Bass', sublibrary: 'Roland X0X', engineKind: 'tb303_synth', itemType: 1 },
      { id: 'item_3', name: 'Acoustic Kick', categoryId: 8, categoryName: 'Drums', sublibrary: 'Acoustic Kit', engineKind: 'rompler_drum_map', itemType: 1 },
      { id: 'item_4', name: 'Dream Pad', categoryId: 5, categoryName: 'Pad', sublibrary: 'User', engineKind: 'rompler_chromatic', itemType: 1 },
    ];
  });

  it('filters items by query text across name, category, and sublibrary', () => {
    const state = new BankCatalogState();
    state.setQuery('acoustic');
    const filtered = state.filterItems(items);
    expect(filtered.length).toBe(1);
    expect(filtered[0].id).toBe('item_3');

    state.setQuery('x0x');
    const filteredSub = state.filterItems(items);
    expect(filteredSub.length).toBe(1);
    expect(filteredSub[0].id).toBe('item_2');
  });

  it('filters items by category and sublibrary', () => {
    const state = new BankCatalogState();
    state.setCategory(1);
    expect(state.filterItems(items).length).toBe(2);

    state.setSublibrary('Roland X0X');
    const filtered = state.filterItems(items);
    expect(filtered.length).toBe(1);
    expect(filtered[0].id).toBe('item_2');
  });

  it('handles favorites toggle and favorites.json export/import', () => {
    const state = new BankCatalogState();
    expect(state.isFavorite('item_1')).toBe(false);

    state.toggleFavorite('item_1');
    expect(state.isFavorite('item_1')).toBe(true);

    const json = McxBankFavoritesStorage.exportFavoritesJson(state);
    expect(json).toContain('"item_1"');

    localStorage.clear();
    const newState = new BankCatalogState();
    expect(newState.isFavorite('item_1')).toBe(false);

    const imported = McxBankFavoritesStorage.importFavoritesJson(newState, json);
    expect(imported).toBe(true);
    expect(newState.isFavorite('item_1')).toBe(true);

    newState.setFavoritesOnly(true);
    const favItems = newState.filterItems(items);
    expect(favItems.length).toBe(1);
    expect(favItems[0].id).toBe('item_1');
  });

  it('invokes onAudition callback on audition button click and autoAudition', () => {
    const onAudition = vi.fn();
    const onSelectPartPreset = vi.fn();
    const cb = {
      getTargetPart: () => 2,
      setTargetPart: vi.fn(),
      onSelectModel: vi.fn(),
      onSelectPartPreset,
      onSelectMultiPreset: vi.fn(),
      onAudition,
      onOpenSaveModal: vi.fn(),
    };

    const container = document.createElement('div');
    const state = new BankCatalogState();
    state.setAutoAudition(false);

    renderCatalogGrid(container, items, state, cb, vi.fn());

    const audBtn = container.querySelector('.btn-audition, [data-action="audition"]') as HTMLElement | null;
    expect(audBtn).not.toBeNull();
    audBtn?.click();

    expect(onAudition).toHaveBeenCalledWith(2, items[0]);
    expect(onSelectPartPreset).not.toHaveBeenCalled();

    onAudition.mockClear();
    state.setAutoAudition(true);

    const card = container.querySelector('.ndb-card') as HTMLElement | null;
    expect(card).not.toBeNull();
    card?.click();

    expect(onAudition).toHaveBeenCalledWith(2, items[0]);
  });

  it('renders table view and triggers audition button', () => {
    const onAudition = vi.fn();
    const cb = {
      getTargetPart: () => 0,
      setTargetPart: vi.fn(),
      onSelectModel: vi.fn(),
      onSelectPartPreset: vi.fn(),
      onSelectMultiPreset: vi.fn(),
      onAudition,
      onOpenSaveModal: vi.fn(),
    };

    const container = document.createElement('div');
    const state = new BankCatalogState();

    renderCatalogTable(container, items, cb, state);

    const audBtn = container.querySelector('.btn-audition, [data-action="audition"]') as HTMLElement | null;
    expect(audBtn).not.toBeNull();
    audBtn?.click();

    expect(onAudition).toHaveBeenCalledWith(0, items[0]);
  });

  it('classifies algorithmic engines vs PCM wave pool requirements correctly', () => {
    expect(isAlgorithmicEngine('tb303_synth')).toBe(true);
    expect(isAlgorithmicEngine('tr808_synth')).toBe(true);
    expect(isAlgorithmicEngine('tr909_synth')).toBe(true);
    expect(isAlgorithmicEngine('tr_digital_synth')).toBe(true);
    expect(isAlgorithmicEngine('external_midi')).toBe(true);
    expect(isAlgorithmicEngine('structured_rompler')).toBe(false);

    expect(requiresPcmWavePool('tb303_synth')).toBe(false);
    expect(requiresPcmWavePool('tr808_synth')).toBe(false);
    expect(requiresPcmWavePool('tr909_synth')).toBe(false);
    expect(requiresPcmWavePool('tr_digital_synth')).toBe(false);
    expect(requiresPcmWavePool('external_midi')).toBe(false);
    expect(requiresPcmWavePool('structured_rompler')).toBe(true);
    expect(requiresPcmWavePool('structured_rompler', 'va_synth')).toBe(false);
  });
});
