/* ABDMCX0X -- McxBankLayoutPortsJson.test.ts: route-modal MIDI-port render and bank-metadata JSON,
 * split from McxBankLayout.test.ts on 2026-11-29 (engine/pins stay there). See
 * DOCS/AUDITORIA_LIMITES_LINEAS.md */

import { describe, expect, it } from 'vitest';
import { DEFAULT_ENGINE_CATALOG } from './McxEngineCatalogDefaults';
import { buildRouteModalHtml } from './McxInstrumentRouteModalView';
import { createDefaultPartState } from './McxPartState';
import {
  createDefaultBankLayout,
  getBankName,
  isBankMuted,
  isBankSoloed,
  setBankMuted,
  setBankName,
  setBankSoloed,
} from './McxBankLayout';
import { deserializeBankLayoutJson, serializeBankLayoutJson } from './McxBankLayoutJson';
import { addBank, deletePart, unpinBank } from './McxBankLayoutOps';

describe('McxBankLayout ports render and bank JSON', () => {
  it('renders only real OS MIDI ports across INT, EXT, and A+B modes with zero fake ports', () => {
    const ps = createDefaultPartState(0);
    const emptyDevices = { isStandalone: true, inputs: [], outputs: [] };

    // INT mode shows MIDI In & Channel without fake outputs
    ps.routeMode = 0;
    const htmlInt = buildRouteModalHtml(0, ps, DEFAULT_ENGINE_CATALOG, [], emptyDevices);
    expect(htmlInt).toContain('id="mcx-route-in-port"');
    expect(htmlInt).toContain('id="mcx-route-ch"');
    expect(htmlInt).not.toContain('id="mcx-route-port"');
    expect(htmlInt).not.toMatch(/Puerto 2|Port 2|Puerto 8|Port 8/);

    // EXT & A+B modes render exact real OS device names without invented ports
    const realDevices = {
      isStandalone: true,
      inputs: [{ portIndex: 1, id: 'in-um1', name: 'Roland UM-ONE IN', enabled: true }],
      outputs: [{ portIndex: 1, id: 'out-p6', name: 'Sequential Prophet-6', enabled: true }],
    };
    ps.routeMode = 1;
    ps.midiInPortIndex = 1;
    ps.midiPortIndex = 1;
    const htmlExt = buildRouteModalHtml(0, ps, DEFAULT_ENGINE_CATALOG, [], realDevices);
    expect(htmlExt).toContain('Roland UM-ONE IN');
    expect(htmlExt).toContain('Sequential Prophet-6');
    expect(htmlExt).not.toContain('Puerto 2');

    ps.routeMode = 2;
    const htmlDual = buildRouteModalHtml(0, ps, DEFAULT_ENGINE_CATALOG, [], realDevices);
    expect(htmlDual).toContain('id="mcx-route-in-port"');
    expect(htmlDual).toContain('id="mcx-route-port"');
    expect(htmlDual).toContain('Sequential Prophet-6');
  });

  it('serializes and compacts bankNames, bankMuteMask, and bankSoloMask across JSON and bank removal', () => {
    const layout = createDefaultBankLayout();
    addBank(layout); // A, B, C
    setBankName(layout, 0, ' Drums "TR" ');
    setBankName(layout, 2, 'Leads');
    setBankMuted(layout, 1, true);
    setBankSoloed(layout, 2, true);

    const json = serializeBankLayoutJson(layout);
    const restored = deserializeBankLayoutJson(json);
    expect(getBankName(restored, 0)).toBe('Drums "TR"');
    expect(getBankName(restored, 1)).toBe('');
    expect(getBankName(restored, 2)).toBe('Leads');
    expect(isBankMuted(restored, 1)).toBe(true);
    expect(isBankSoloed(restored, 2)).toBe(true);

    // Compact Bank B out -> Bank C shifts down to index 1 with its name and solo bit preserved
    unpinBank(restored, 1);
    for (let s = 0; s < 8; ++s) deletePart(restored, 1, s);
    expect(restored.bankCount).toBe(2);
    expect(getBankName(restored, 1)).toBe('Leads');
    expect(isBankMuted(restored, 1)).toBe(false);
    expect(isBankSoloed(restored, 1)).toBe(true);

    // Legacy JSON without masks/names defaults safely
    const legacy = deserializeBankLayoutJson('{"bankCount":2,"activeBank":0,"banks":[[0,1,2,3,4,5,6,7],[8,9,10,11,12,13,14,15]]}');
    expect(legacy.bankMuteMask).toBe(0);
    expect(legacy.bankSoloMask).toBe(0);
    expect(getBankName(legacy, 0)).toBe('');
  });
});
