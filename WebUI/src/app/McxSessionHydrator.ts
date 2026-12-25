/**
 * ABDMCX0X -- McxSessionHydrator.ts
 * Session state hydration (DAW <-> WebUI) and disk/local preset persistence.
 */

import { userPresetsStore } from '@abdsynths/shared/components/synthEngines/index.js';
import type { McxHostBridge, McxParamKey, McxSessionStateDto } from '../bridge/McxHostBridge';
import type { McxCatalogItem } from '../ui/McxBankDrawer';
import { findPartLocation } from '../ui/McxBankLayout';
import { deserializeBankLayoutJson } from '../ui/McxBankLayoutJson';
import type { McxPartUiState } from '../ui/McxMixerConsole';
import type { McxAppState } from './McxAppState';
import { ensureBankLoaded, ensureEngineWaveDependencies, loadInstrumentIntoPart, soundBankRegistry } from './McxSoundBankManager';

export { createFxRackBridge } from './McxFxRackBridge';

const USER_PRESETS_KEY = 'abdmcx0x.userPresets.v1';
const SNAP_PARAMS: McxParamKey[] = [
  'partLevel', 'partPan', 'reverbSend', 'chorusSend', 'delaySend', 'auxSend',
  'filterCutoff', 'filterResonance', 'filterModel', 'structureMode', 'pitchCoarse', 'pitchFine',
  'driveType', 'driveAmount', 'eqLowGain', 'eqMidGain', 'eqHighGain', 'lfo1Depth', 'lfo2Depth',
];

export interface McxSavePresetPayload {
  type: 'part' | 'multi'; partIndex?: number; name: string; sublibrary: string;
  categoryId: number; author: string; isSelfContained: boolean;
}

export function loadUserPresetsLocal(): McxCatalogItem[] {
  try {
    const raw = localStorage.getItem(USER_PRESETS_KEY);
    const parsed = raw ? JSON.parse(raw) : [];
    return Array.isArray(parsed) ? parsed : [];
  } catch { return []; }
}

export function saveUserPresetLocal(item: McxCatalogItem): McxCatalogItem[] {
  const list = [item, ...loadUserPresetsLocal().filter((x) => x.id !== item.id)].slice(0, 128);
  try { localStorage.setItem(USER_PRESETS_KEY, JSON.stringify(list)); } catch { /* ignore */ }
  return list;
}

export function parseLibraryCatalogJson(catalogJson: string): McxCatalogItem[] {
  if (!catalogJson) return [];
  try {
    const parsed = JSON.parse(catalogJson);
    if (!Array.isArray(parsed?.items)) return [];
    const items: McxCatalogItem[] = parsed.items.map((it: any) => ({
      id: String(it.id ?? ''), name: String(it.name ?? 'Unnamed'),
      sublibrary: String(it.sublibrary ?? 'Library'), categoryName: String(it.categoryName ?? 'General'),
      categoryId: Number(it.categoryId ?? 0), engineKind: String(it.engineKind ?? 'rompler_chromatic'),
      itemType: Number(it.itemType ?? 1), filePath: it.filePath ? String(it.filePath) : undefined,
      isFavorite: Boolean(it.isFavorite), bankId: it.bankId ? String(it.bankId) : undefined,
      bankSlotKind: it.bankSlotKind ? String(it.bankSlotKind) : undefined,
      bankItemIndex: typeof it.bankItemIndex === 'number' ? it.bankItemIndex : undefined,
      bankSlotIndex: typeof it.bankSlotIndex === 'number' ? it.bankSlotIndex : undefined,
    }));
    soundBankRegistry.ingestLibraryItems(items);
    return items;
  } catch { return []; }
}

export function persistAndNotifyPresetSave(bridge: McxHostBridge, state: McxAppState, payload: McxSavePresetPayload): void {
  const idx = payload.partIndex ?? state.focusedPart;
  const slug = payload.name.toLowerCase().replace(/[^a-z0-9]+/g, '_').replace(/^_|_$/g, '') || 'preset';
  if (payload.type === 'part') {
    const ps = state.partsState[idx];
    ps.name = payload.name; ps.categoryId = payload.categoryId; ps.factoryPresetIndex = undefined;
    const snapshot: Partial<McxPartUiState> = { kind: ps.kind, engineTypeIndex: ps.engineTypeIndex, engineTypeId: ps.engineTypeId };
    SNAP_PARAMS.forEach((k) => { (snapshot as any)[k] = (ps as any)[k]; });
    bridge.savePartPreset(idx, payload.name, payload.sublibrary, payload.categoryId);
    const engTypeId = ps.engineTypeId || 'structured_rompler';
    userPresetsStore.saveUserPreset(engTypeId, {
      name: payload.name, author: payload.author || '', subBank: payload.sublibrary || 'User',
      categoryId: payload.categoryId, playMode: ps.kind === 'drum_map' ? 'drum_map' : 'chromatic',
      params: { ...(snapshot as any) },
    });
    saveUserPresetLocal({
      id: `user_part_${slug}`, name: payload.name, sublibrary: payload.sublibrary || 'User',
      categoryName: payload.sublibrary || 'User', categoryId: payload.categoryId, itemType: 1,
      engineKind: ps.kind === 'drum_map' ? 'rompler_drum_map' : 'rompler_chromatic', snapshot,
    });
    state.notifyPartMetadataChanged(idx);
  } else {
    bridge.saveMultiPreset(payload.name, payload.sublibrary, payload.categoryId);
    saveUserPresetLocal({
      id: `user_multi_${slug}`, name: payload.name, sublibrary: payload.sublibrary || 'User',
      categoryName: payload.sublibrary || 'User', categoryId: payload.categoryId, itemType: 2, engineKind: 'multi_setup',
    });
  }
  state.setLcdLine2(`SAVED ${payload.name} [${payload.sublibrary}]`);
}

export function loadBankDrawerItem(bridge: McxHostBridge, state: McxAppState, partIdx: number, item: McxCatalogItem): void {
  const p = `P${String(partIdx + 1).padStart(2, '0')}`;
  if (item.itemType === 2) {
    if (bridge.isNative && (item.filePath || item.id)) { bridge.loadCatalogItem(0, item.id, item.filePath ?? ''); bridge.requestSessionState(); }
    state.setLcdLine2(`LOADED MULTI: ${item.name}`); return;
  }
  if (item.itemType === 3 || (!item.bankSlotKind && item.bankId && typeof item.factoryPresetIndex !== 'number')) {
    if (bridge.isNative && (item.filePath || item.id)) { bridge.loadCatalogItem(0, item.id, item.filePath ?? ''); bridge.requestSessionState(); }
    else if (typeof fetch === 'function' && item.filePath) {
      const url = item.filePath.startsWith('/') || item.filePath.startsWith('http') ? item.filePath : `/banks/${item.filePath}`;
      fetch(url).then(async (r) => { if (r.ok) bridge.loadBankBuffer(await r.arrayBuffer()); }).catch((e) => console.warn('[ABDMCX0X] Bank fetch error:', e));
    }
    state.setLcdLine2(`LOADED BANK: ${item.name}`); return;
  }
  const ps = state.partsState[partIdx];
  if (!item.snapshot && ps.engineTypeId !== 'structured_rompler') {
    ps.engineTypeId = 'structured_rompler'; ps.engineTypeIndex = 0; bridge.selectPartEngineType(partIdx, 0);
  }
  if (item.bankSlotKind && typeof item.bankItemIndex === 'number') {
    if (!bridge.isNative && (item.bankId || item.sublibrary)) {
      void ensureBankLoaded(item.bankId || item.sublibrary || '', bridge, state).then((bank) => {
        if (!bank?.isLoaded) return; item.bankSlotIndex = bank.slotIndex; loadInstrumentIntoPart(bridge, state, partIdx, item);
      });
      return;
    }
    loadInstrumentIntoPart(bridge, state, partIdx, item); return;
  }
  if (bridge.isNative && (item.filePath || item.bankId)) bridge.loadCatalogItem(partIdx, item.id, item.filePath ?? '');
  else if (typeof item.factoryPresetIndex === 'number') {
    ps.factoryPresetIndex = item.factoryPresetIndex; bridge.loadFactoryPreset(partIdx, item.factoryPresetIndex); bridge.setPartPresetName(partIdx, item.name);
  } else if (item.snapshot) {
    ps.factoryPresetIndex = undefined; Object.assign(ps, item.snapshot);
    if (typeof item.snapshot.engineTypeIndex === 'number') bridge.selectPartEngineType(partIdx, item.snapshot.engineTypeIndex);
    ensureEngineWaveDependencies(item.snapshot.engineTypeId || (item.snapshot.engineTypeIndex === 3 ? 'la50_synth' : (item.snapshot.engineTypeIndex === 4 ? 'cm32_synth' : (item.snapshot.engineTypeIndex === 5 ? 'jv880_synth' : (item.snapshot.engineTypeIndex === 24 ? 'u220_synth' : (item.snapshot.engineTypeIndex === 25 ? 'd70_synth' : undefined))))), bridge, state);
    SNAP_PARAMS.forEach((k) => { const v = (ps as any)[k]; if (typeof v === 'number') bridge.setParam(partIdx, k, v); });
    bridge.setPartPresetName(partIdx, item.name);
  } else bridge.setPartPresetName(partIdx, item.name);
  ps.name = item.name;
  if (typeof item.categoryId === 'number') ps.categoryId = item.categoryId;
  if (item.engineKind?.includes('drum')) { ps.kind = 'drum_map'; bridge.setParam(partIdx, 'partKind', 1); }
  else if (item.engineKind?.includes('chromatic')) { ps.kind = 'chromatic'; bridge.setParam(partIdx, 'partKind', 0); }
  state.notifyPartMetadataChanged(partIdx); state.setLcdLine2(`${p} PRESET: ${item.name}`);
}

export function hydrateSessionState(state: McxAppState, dto: McxSessionStateDto): void {
  if (!dto || !Array.isArray(dto.parts)) return;
  for (const p of dto.parts) {
    const ps = state.partsState[p.index];
    if (!ps) continue;
    Object.assign(ps, {
      enabled: p.enabled !== undefined ? Boolean(p.enabled) : ps.enabled, name: p.name || ps.name,
      kind: p.kind === 'drum_map' ? 'drum_map' : 'chromatic', midiChannel: p.midiChannel, midiPortIndex: p.midiPortIndex,
      midiInPortIndex: p.midiInPortIndex !== undefined ? p.midiInPortIndex : ps.midiInPortIndex,
      midiOutDeviceName: p.midiOutDeviceName ?? ps.midiOutDeviceName, midiInDeviceName: p.midiInDeviceName ?? ps.midiInDeviceName,
      routeMode: p.routeMode, mute: p.mute, solo: p.solo, followTranspose: p.followTranspose,
      engineTypeIndex: p.engineTypeIndex, engineTypeId: p.engineTypeId, partLevel: p.partLevel, partPan: p.partPan,
      reverbSend: p.reverbSend, chorusSend: p.chorusSend, delaySend: p.delaySend, auxSend: p.auxSend,
      sendAPre: p.sendAPre, sendBPre: p.sendBPre, sendCPre: p.sendCPre, sendDPre: p.sendDPre, insertSlot: p.insertSlot,
      driveType: p.driveType, driveAmount: p.driveAmount, eqLowGain: p.eqLowGain, eqMidGain: p.eqMidGain, eqHighGain: p.eqHighGain,
      filterCutoff: p.filterCutoff, filterResonance: p.filterResonance, filterModel: p.filterModel, structureMode: p.structureMode,
      pitchCoarse: p.pitchCoarse, pitchFine: p.pitchFine, lfo1Shape: p.lfo1Shape, lfo1Sync: p.lfo1Sync, lfo1Rate: p.lfo1Rate,
      lfo1Depth: p.lfo1Depth, lfo1Target: p.lfo1Target, lfo2Shape: p.lfo2Shape, lfo2Sync: p.lfo2Sync, lfo2Rate: p.lfo2Rate,
      lfo2Depth: p.lfo2Depth, lfo2Target: p.lfo2Target,
    });
  }
  if (dto.bankLayoutJson) state.bankLayout = deserializeBankLayoutJson(dto.bankLayoutJson);
  state.clearPreSoloMemory();
  if (!findPartLocation(state.bankLayout, state.focusedPart)) state.focusedPart = state.findFirstPlacedPart(state.bankLayout.activeBank);
  state.refs.rackColumn?.hydrateFromHost(dto.rackJson, dto.sendTargets);
  state.refs.masterPanel?.setVolume(dto.masterGain); state.refs.masterPanel?.setLimiterEnabled(dto.limiterEnabled);
  state.refs.globalDrawer?.syncFromSession(dto); state.refs.settingsModal?.syncGlobalTranspose(dto.globalTranspose);
  state.refs.liveTranspose?.setGlobalTranspose(dto.globalTranspose ?? 0);
  state.refs.fxRackModal?.hydrateFromHost?.({
    fxTopology: dto.fxTopology, limiterEnabled: dto.limiterEnabled, limiterCeilingDb: dto.limiterCeilingDb,
    sendTargets: dto.sendTargets, audioDuckEnabled: dto.audioDuckEnabled, midiDuckEnabled: dto.midiDuckEnabled,
    sidechainConfig: dto.sidechainConfig,
  } as any);
  state.notifyPartMetadataChanged(state.focusedPart);
}
