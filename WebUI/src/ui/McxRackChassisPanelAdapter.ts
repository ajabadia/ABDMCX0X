/**
 * ABDMCX0X -- McxRackChassisPanelAdapter.ts
 * Clean adapter to mount the shared FxRackChassisPanel (vertical, 8 bays) on ABDMCX0X.
 * The existing McxRackColumn UI stays as the low-risk vertical rack adapter.
 */

import { FxRackChassisPanel } from '@abdsynths/shared/components';
import type { McxHostBridge } from '../bridge/McxHostBridge';

type RackHostExtras = {
  getRackState?: () => string;
  getRackSlots?: () => unknown[];
};

export interface McxRackChassisAdapterOptions {
  locale?: 'es' | 'en';
  collapsedLabel?: string;
  onOpenTopology?: () => void;
  onOpenEffectDetail?: (slotIdx: number, algoId?: string, name?: string) => void;
  onSlotsChanged?: () => void;
}

export function createMcxRackChassisAdapter(
  hostEl: HTMLElement,
  bridge: McxHostBridge,
  options: McxRackChassisAdapterOptions = {},
) {
  const extras = bridge as unknown as RackHostExtras;
  const readSlots = (): unknown[] => {
    try {
      if (typeof extras.getRackSlots === 'function') return extras.getRackSlots() || [];
      if (typeof extras.getRackState === 'function') {
        const parsed = JSON.parse(extras.getRackState() || '{}');
        return Array.isArray(parsed?.slots) ? parsed.slots : [];
      }
    } catch { /* ignore malformed host rack state */ }
    return [];
  };

  const panel = new FxRackChassisPanel(hostEl, {
    orientation: 'vertical',
    slotCount: 8,
    collapsible: true,
    initialCollapsed: false,
    collapsedLabel: options.collapsedLabel || "RACK 19''",
    locale: options.locale || 'es',
    getSlots: readSlots,
    onOpenTopology: () => options.onOpenTopology?.(),
    onOpenFaceplate: (bayIdx: number) => options.onOpenEffectDetail?.(bayIdx),
    onPickEffect: (bayIdx: number, chosen: { id?: string; fxId?: number; eng?: number; rackEngine?: number; name?: string }) => {
      const eng = Number(chosen?.rackEngine ?? chosen?.fxId ?? chosen?.eng ?? 0) || 0;
      if (!eng || chosen?.id === 'bypass') {
        bridge.removeRackSlot(bayIdx);
      } else {
        bridge.setRackSlotEngine(bayIdx, eng, chosen?.name || chosen?.id || '');
        bridge.setRackSlotParams(bayIdx, 0.5, 0.5, 1.0);
      }
      options.onSlotsChanged?.();
    },
    onRemoveEffect: (bayIdx: number) => {
      bridge.removeRackSlot(bayIdx);
      options.onSlotsChanged?.();
    },
    onToggleBypass: (bayIdx: number, bypass: boolean) => {
      bridge.setRackSlotBypass(bayIdx, bypass);
      options.onSlotsChanged?.();
    },
    onChangeSendTarget: (bayIdx: number, target: number) => {
      bridge.setSlotChainTarget(bayIdx, target);
      options.onSlotsChanged?.();
    },
  });

  return {
    panel,
    hydrateFromHost: () => panel.syncFromHost(),
    destroy: () => panel.destroy(),
  };
}
