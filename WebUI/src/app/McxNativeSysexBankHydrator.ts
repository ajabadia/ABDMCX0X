/**
 * ABDMCX0X -- McxNativeSysexBankHydrator.ts
 * Requests and hydrates native <workingDirectory>/Banks/ SysEx bank files into @abdsynths/shared stores.
 * Strictly < 90 lines.
 */

import {
  registerImportedAbyssMindBank,
  registerImportedD50Bank,
  registerImportedJv880Bank,
  registerImportedMikroViusBank,
  registerImportedPro008Bank,
  registerImportedMatrix6kBank,
  parseMatrix6kSyxBuffer,
} from '@abdsynths/shared/components/synth-engines';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { base64ToArrayBuffer, nativeBankFileEvents } from '../bridge/McxHostBridgeHelpers';
import type { McxCatalogItem } from '../ui/McxBankDrawer';

const SUPPORTED_SYSEX_ENGINES = new Set([
  'abyssmind_synth',
  'la50_synth',
  'cm32_synth',
  'd110_synth',
  'jv880_synth',
  'mikrovius_synth',
  'pro800_synth',
  'matrix6k_synth',
]);

const requestedBankIds = new Set<string>();

export function resetHydratedSysexBanksForTest(): void {
  requestedBankIds.clear();
}

function deriveFileName(filePath?: string, name?: string, itemId?: string): string {
  const base = (filePath || '').split(/[\\/]/).filter(Boolean).pop();
  if (base) return base;
  return `${(name || itemId || 'bank').replace(/[^a-zA-Z0-9._-]+/g, '_')}.syx`;
}

export function bindNativeSysexBankHydrator(onUpdated: () => void): () => void {
  return nativeBankFileEvents.on((ev) => {
    if (!ev.ok || !ev.dataBase64 || !ev.engineKind || !SUPPORTED_SYSEX_ENGINES.has(ev.engineKind)) {
      return;
    }
    try {
      const buf = base64ToArrayBuffer(ev.dataBase64);
      const fileName = deriveFileName(ev.filePath, ev.name, ev.itemId);
      if (ev.engineKind === 'abyssmind_synth') {
        registerImportedAbyssMindBank(fileName, buf);
      } else if (ev.engineKind === 'la50_synth' || ev.engineKind === 'cm32_synth' || ev.engineKind === 'd110_synth') {
        registerImportedD50Bank(fileName, buf, undefined, ev.engineKind);
      } else if (ev.engineKind === 'jv880_synth') {
        registerImportedJv880Bank(fileName, buf);
      } else if (ev.engineKind === 'mikrovius_synth') {
        registerImportedMikroViusBank(fileName, buf);
      } else if (ev.engineKind === 'pro800_synth') {
        registerImportedPro008Bank(fileName, buf);
      } else if (ev.engineKind === 'matrix6k_synth') {
        registerImportedMatrix6kBank(fileName, { name: fileName, patches: parseMatrix6kSyxBuffer(buf) });
      }
      onUpdated();
    } catch (err) {
      console.warn('[McxNativeSysexBankHydrator] Failed to hydrate bank:', ev.itemId, err);
    }
  });
}

export function requestMissingNativeSysexBanks(
  bridge: Pick<McxHostBridge, 'isNative' | 'requestWorkingDirBankFile'>,
  items: McxCatalogItem[],
): void {
  if (!bridge.isNative || !Array.isArray(items)) return;
  for (const item of items) {
    if (
      item.itemType !== 3 ||
      !item.id ||
      !item.engineKind ||
      !SUPPORTED_SYSEX_ENGINES.has(item.engineKind) ||
      requestedBankIds.has(item.id)
    ) {
      continue;
    }
    requestedBankIds.add(item.id);
    bridge.requestWorkingDirBankFile(item.id);
  }
}
