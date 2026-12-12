/**
 * ABDMCX0X -- McxUnifiedBankBridge.ts
 * Puente puro entre los callbacks de UnifiedBankModal (selección de preset,
 * carga en parte 1..16, asignación de dependencias wave) y McxSoundBankManager / McxPartBankAdapter.
 * Strictly < 200 lines.
 */

import type { McxHostBridge, McxPartPresetsDto } from '../bridge/McxHostBridge';
import type { McxPartUiState } from '../ui/McxMixerConsole';
import type { McxAppState } from '../app/McxAppState';
import type { McxCatalogItem } from '../ui/McxBankDrawer';
import { loadInstrumentIntoPart, assignWaveIntoPart, ensureBankLoaded } from '../app/McxSoundBankManager';

export interface McxUnifiedBankBridgeContext {
  partIndex: number;
  hostBridge: McxHostBridge;
  appState: McxAppState;
  getPartState: () => McxPartUiState;
  getPartPresets: () => McxPartPresetsDto | undefined;
  onHostStateChanged?: () => void;
}

export interface McxUnifiedBankBridge {
  onLoadSlot: (preset: unknown, slotIdx: number, bank: unknown) => Promise<void>;
  onLoadBank: (bank: unknown) => Promise<void>;
  onAssignWave: (bankIdOrName: string, waveIdx: number, kind: 'partial_wave' | 'drum_wave', targetIdx: number) => Promise<boolean>;
  onLoadBankIntoPart: (bank: unknown, itemIndex?: number) => Promise<void>;
}

export function createMcxUnifiedBankBridge(ctx: McxUnifiedBankBridgeContext): McxUnifiedBankBridge {
  const { partIndex, hostBridge, appState, getPartState, getPartPresets, onHostStateChanged } = ctx;

  async function onLoadSlot(preset: unknown, slotIdx: number, bank: unknown): Promise<void> {
    const p = preset as Record<string, unknown> | null;
    const b = bank as Record<string, unknown> | null;
    const item: McxCatalogItem = {
      id: String(p?.id || p?.name || `slot-${slotIdx}`),
      name: String(p?.name || 'Untitled'),
      sublibrary: String(p?.sublibrary || b?.modelName || ''),
      subBank: p?.subBank ? String(p.subBank) : undefined,
      categoryName: p?.categoryName ? String(p.categoryName) : undefined,
      categoryId: typeof p?.categoryId === 'number' ? p.categoryId : undefined,
      engineKind: String(p?.engineKind || 'structured_rompler'),
      itemType: typeof p?.itemType === 'number' ? p.itemType : 1,
      bankId: String(p?.bankId || b?.modelId || ''),
      bankSlotIndex: typeof p?.bankSlotIndex === 'number' ? p.bankSlotIndex : 0,
      bankSlotKind: String(p?.bankSlotKind || 'tone') as 'tone' | 'drum_kit',
      bankItemIndex: typeof p?.bankItemIndex === 'number' ? p.bankItemIndex : slotIdx,
      thumbnailUrl: String(p?.thumbnailUrl || b?.coverUrl || b?.coverDataUrl || ''),
    };
    loadInstrumentIntoPart(hostBridge, appState, partIndex, item);
    onHostStateChanged?.();
  }

  async function onLoadBank(bank: unknown): Promise<void> {
    const b = bank as Record<string, unknown> | null;
    const id = String(b?.relPath || b?.name || b?.id || '');
    if (id) await ensureBankLoaded(id, hostBridge, appState);
  }

  async function onAssignWave(bankIdOrName: string, waveIdx: number, kind: 'partial_wave' | 'drum_wave', targetIdx: number): Promise<boolean> {
    return assignWaveIntoPart(hostBridge, appState, partIndex, bankIdOrName, waveIdx, kind, targetIdx);
  }

  async function onLoadBankIntoPart(bank: unknown, itemIndex = 0): Promise<void> {
    const b = bank as Record<string, unknown> | null;
    const id = String(b?.relPath || b?.name || b?.id || '');
    if (!id) return;
    const loaded = await ensureBankLoaded(id, hostBridge, appState);
    if (!loaded?.isLoaded) return;
    const instruments = loaded.items.filter((it) => it.itemType === 1);
    const target = instruments[itemIndex] || instruments[0] || loaded.items[0];
    if (target) loadInstrumentIntoPart(hostBridge, appState, partIndex, target);
  }

  return { onLoadSlot, onLoadBank, onAssignWave, onLoadBankIntoPart };
}
