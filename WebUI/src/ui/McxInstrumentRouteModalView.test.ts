/**
 * ABDMCX0X -- McxInstrumentRouteModalView.test.ts
 * Route-modal MIDI ports: only real OS devices across INT, EXT and A+B, with no invented ports.
 */

import { describe, expect, it } from 'vitest';
import { DEFAULT_ENGINE_CATALOG } from './McxEngineCatalogDefaults';
import { buildRouteModalHtml } from './McxInstrumentRouteModalView';
import { createDefaultPartState } from './McxPartState';

describe('McxInstrumentRouteModalView MIDI ports', () => {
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
});
