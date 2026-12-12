/**
 * ABDMCX0X -- McxAbyssMindFxSync.ts
 * Decodes FX slots from AbyssMind presets (SysEx/JSON) into MultiBusFxRack bays 4..7 with Lock Part FX guard.
 * Strictly < 115 lines. 0 #hex/rgb literals. Zero emojis.
 */

import { decodeDeepMindFxFromState } from '@abdsynths/shared/components/synthEngines/index.js';
import type { McxAppState } from './McxAppState';
import type { McxHostBridge } from '../bridge/McxHostBridge';

export const ABYSSMIND_FX_BASE_BAY = 4;

export interface AbyssMindFxSyncResult {
  applied: boolean;
  reason?: 'locked' | 'no_fx';
  activeCount: number;
  routing?: number;
  baseBay?: number;
}

function clearBaysRange(
  hostBridge: Pick<McxHostBridge, 'removeRackSlot' | 'setSlotChainTarget'>,
  rack: any,
  startBay: number,
  count: number,
): void {
  for (let i = 0; i < count; i++) {
    const bay = startBay + i;
    if (typeof rack?.mountSlotEffect === 'function') rack.mountSlotEffect(bay, { id: 'bypass', fxId: 0, name: '' });
    else hostBridge.removeRackSlot?.(bay);
    hostBridge.setSlotChainTarget?.(bay, -1);
  }
}

export function syncAbyssMindPresetFxToRack(
  partIndex: number,
  stateJson: string | Record<string, unknown>,
  hostBridge: Partial<McxHostBridge>,
  appState?: McxAppState,
): AbyssMindFxSyncResult {
  const tag = `P${String(partIndex + 1).padStart(2, '0')}`;
  const ps = appState?.partsState?.[partIndex];
  if (ps?.lockPartFx) {
    appState?.setLcdLine2?.(`${tag} FX LOCKED - PRESET FX SKIPPED`);
    return { applied: false, reason: 'locked', activeCount: 0 };
  }

  const plan = decodeDeepMindFxFromState(stateJson);
  if (!plan) return { applied: false, reason: 'no_fx', activeCount: 0 };

  const active = plan.mode === 2
    ? []
    : (plan.slots || []).filter((s: any) => !s.bypass && s.fxId > 0 && s.algoId).slice(0, 4);
  const rack: any = appState?.refs?.rackColumn;

  if (active.length === 0) {
    if (ps && (ps.insertSlot ?? -1) >= ABYSSMIND_FX_BASE_BAY) {
      clearBaysRange(hostBridge as any, rack, ABYSSMIND_FX_BASE_BAY, 4);
      ps.insertSlot = -1;
      hostBridge.setPartInsertSlot?.(partIndex, -1);
    }
    appState?.refs?.toneDrawer?.updateInsertOptions?.();
    return { applied: true, activeCount: 0, routing: plan.routing };
  }

  for (let i = 0; i < 4; i++) {
    const bay = ABYSSMIND_FX_BASE_BAY + i;
    if (i < active.length) {
      const s = active[i];
      const nextBay = i + 1 < active.length ? bay + 1 : -1;
      if (typeof rack?.mountSlotEffect === 'function') {
        rack.mountSlotEffect(bay, { id: s.algoId, fxId: s.fxId, rackEngine: s.rackEngine, name: s.name });
        rack.updateSlotState?.(bay, { p1: s.p1, p2: s.p2, mix: s.mix, chainTarget: nextBay, bypass: false });
      } else {
        hostBridge.setRackSlotEngine?.(bay, s.rackEngine, s.name);
        hostBridge.setRackSlotBypass?.(bay, false);
      }
      hostBridge.setRackSlotParams?.(bay, s.p1, s.p2, s.mix);
      hostBridge.setSlotChainTarget?.(bay, nextBay);
    } else {
      clearBaysRange(hostBridge as any, rack, bay, 1);
    }
  }

  if (ps) ps.insertSlot = ABYSSMIND_FX_BASE_BAY;
  hostBridge.setPartInsertSlot?.(partIndex, ABYSSMIND_FX_BASE_BAY);
  appState?.refs?.toneDrawer?.updateInsertOptions?.();
  appState?.setLcdLine2?.(`${tag} ABYSSMIND FX: ${active.map((a: any) => a.name).join(' -> ')}`);
  return { applied: true, activeCount: active.length, routing: plan.routing, baseBay: ABYSSMIND_FX_BASE_BAY };
}
