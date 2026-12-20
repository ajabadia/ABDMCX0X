/**
 * ABDMCX0X -- McxNativeSysexBankHydrator.test.ts
 * Tests automatic readBankFile requests and registration into shared SysEx bank stores.
 * Strictly < 120 lines.
 */

import { describe, it, expect, vi, beforeEach } from 'vitest';
import {
  encodeDeepMindSingleSyx,
  createAbyssMindBrowserBridge,
  clearImportedAbyssMindBanks,
  encodeMikroViusSingleSyx,
  createMikroViusBrowserBridge,
  clearImportedMikroViusBanks,
  buildPro008Syx,
  createPro008BrowserBridge,
  clearImportedPro008Banks,
} from '@abdsynths/shared/components/synthEngines/index.js';
import { arrayBufferToBase64, routeNativeBridgeEvent } from '../bridge/McxHostBridgeHelpers';
import {
  bindNativeSysexBankHydrator,
  requestMissingNativeSysexBanks,
  resetHydratedSysexBanksForTest,
} from './McxNativeSysexBankHydrator';
import type { McxCatalogItem } from '../ui/McxBankDrawer';

function makeDm12SyxBytes(name: string): ArrayBuffer {
  const bytes = encodeDeepMindSingleSyx(name, { cutoffHz: 2400 });
  return bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
}

describe('McxNativeSysexBankHydrator', () => {
  beforeEach(() => {
    resetHydratedSysexBanksForTest();
    clearImportedAbyssMindBanks?.();
    clearImportedMikroViusBanks?.();
    clearImportedPro008Banks?.();
  });

  it('requests readBankFile once per supported SysEx itemType=3 catalog entry in native mode', () => {
    const req = vi.fn();
    const items: McxCatalogItem[] = [
      { id: 'bank_dm12', name: 'DM User', sublibrary: 'User', categoryName: 'Bank', categoryId: 0, itemType: 3, engineKind: 'abyssmind_synth', filePath: 'C:/Banks/AbyssMind/dm_user.syx' },
      { id: 'bank_d50', name: 'D50 Bank', sublibrary: 'User', categoryName: 'Bank', categoryId: 0, itemType: 3, engineKind: 'la50_synth', filePath: 'C:/Banks/LA50/d50.syx' },
      { id: 'bank_cm32', name: 'CM32 Bank', sublibrary: 'User', categoryName: 'Bank', categoryId: 0, itemType: 3, engineKind: 'cm32_synth', filePath: 'C:/Banks/CM32L/cm.syx' },
      { id: 'bank_jv', name: 'JV Bank', sublibrary: 'User', categoryName: 'Bank', categoryId: 0, itemType: 3, engineKind: 'jv880_synth', filePath: 'C:/Banks/JV880/jv.syx' },
      { id: 'bank_rompler', name: 'Rompler', sublibrary: 'Factory', categoryName: 'Bank', categoryId: 0, itemType: 3, engineKind: 'rompler_chromatic', filePath: 'C:/Banks/sc55.abdbank' },
      { id: 'preset_dm12', name: 'Lead', sublibrary: 'User', categoryName: 'Lead', categoryId: 1, itemType: 1, engineKind: 'abyssmind_synth' },
    ];

    requestMissingNativeSysexBanks({ isNative: false, requestWorkingDirBankFile: req }, items);
    expect(req).not.toHaveBeenCalled();

    requestMissingNativeSysexBanks({ isNative: true, requestWorkingDirBankFile: req }, items);
    expect(req.mock.calls.map((c) => c[0])).toEqual(['bank_dm12', 'bank_d50', 'bank_cm32', 'bank_jv']);

    requestMissingNativeSysexBanks({ isNative: true, requestWorkingDirBankFile: req }, items);
    expect(req).toHaveBeenCalledTimes(4);
  });

  it('hydrates bankFileData into AbyssMind store without triggering saveWorkingDirBankFile', async () => {
    const onUpdated = vi.fn();
    const unsub = bindNativeSysexBankHydrator(onUpdated);
    const buf = makeDm12SyxBytes('Nordic Pad');
    const b64 = arrayBufferToBase64(buf);

    routeNativeBridgeEvent({
      type: 'bankFileData',
      ok: true,
      itemId: 'bank_dm12',
      engineKind: 'abyssmind_synth',
      name: 'Nordic_Bank',
      filePath: 'D:/Audio/Banks/AbyssMind/Nordic_Bank.syx',
      dataBase64: b64,
    }, { dispatchTelemetry: () => {} });

    expect(onUpdated).toHaveBeenCalledTimes(1);

    const saveSpy = vi.fn();
    const browser = createAbyssMindBrowserBridge({
      getDescriptor: () => ({ typeId: 'abyssmind_synth', displayName: 'AbyssMind' }),
      saveWorkingDirBankFile: saveSpy,
    });
    const sources = await browser.listBrowserSources();
    const hydrated = sources.find((s) => s.label.includes('Nordic_Bank'));
    expect(hydrated).toBeTruthy();
    const presets = await browser.listBrowserItems(hydrated!.id);
    expect(presets.some((p) => p.name.includes('Nordic Pad'))).toBe(true);
    expect(saveSpy).not.toHaveBeenCalled();

    unsub();
  });

  it('hydrates bankFileData into MikroVius store for mikrovius_synth', async () => {
    const onUpdated = vi.fn();
    const unsub = bindNativeSysexBankHydrator(onUpdated);
    const bytes = encodeMikroViusSingleSyx('VirusLead', { cutoff1: 92 });
    const buf = bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
    const b64 = arrayBufferToBase64(buf);

    routeNativeBridgeEvent({
      type: 'bankFileData',
      ok: true,
      itemId: 'bank_virus',
      engineKind: 'mikrovius_synth',
      name: 'Virus_Bank',
      filePath: 'D:/Audio/Banks/MikroVius/Virus_Bank.syx',
      dataBase64: b64,
    }, { dispatchTelemetry: () => {} });

    expect(onUpdated).toHaveBeenCalledTimes(1);
    const browser = createMikroViusBrowserBridge({
      getDescriptor: () => ({ typeId: 'mikrovius_synth', displayName: 'ABDMikroVius VA' }),
    });
    const sources = await browser.listBrowserSources();
    const hydrated = sources.find((s) => s.label.includes('Virus_Bank'));
    expect(hydrated).toBeTruthy();
    const presets = await browser.listBrowserItems(hydrated!.id);
    expect(presets.some((p) => p.name.includes('VirusLead'))).toBe(true);
    unsub();
  });

  it('hydrates bankFileData into Pro008 store for pro800_synth', async () => {
    const onUpdated = vi.fn();
    const unsub = bindNativeSysexBankHydrator(onUpdated);
    const bytes = buildPro008Syx({ filterCutoff: 88 }, 'ProphetLead', 0);
    const buf = bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
    const b64 = arrayBufferToBase64(buf);

    routeNativeBridgeEvent({
      type: 'bankFileData',
      ok: true,
      itemId: 'bank_pro800',
      engineKind: 'pro800_synth',
      name: 'Pro800_Bank',
      filePath: 'D:/Audio/Banks/Pro008/Pro800_Bank.syx',
      dataBase64: b64,
    }, { dispatchTelemetry: () => {} });

    expect(onUpdated).toHaveBeenCalledTimes(1);
    const browser = createPro008BrowserBridge({
      getDescriptor: () => ({ typeId: 'pro800_synth', displayName: 'Behringer Pro-800' }),
    });
    const sources = await browser.listBrowserSources();
    const hydrated = sources.find((s) => s.label.includes('Pro800_Bank'));
    expect(hydrated).toBeTruthy();
    const presets = await browser.listBrowserItems(hydrated!.id);
    expect(presets.some((p) => p.name.includes('ProphetLead'))).toBe(true);
    unsub();
  });
});
