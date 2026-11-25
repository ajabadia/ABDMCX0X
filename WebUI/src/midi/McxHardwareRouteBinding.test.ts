import { beforeEach, describe, expect, it, vi } from 'vitest';
import { bindHardwareRouteControls } from './McxHardwareRouteBinding';
import { nativeHardwareEvents } from './McxHardwareNativeBus';
import { createDefaultPartState } from '../ui/McxPartState';

describe('McxHardwareRouteBinding native detection', () => {
  beforeEach(() => { document.body.innerHTML = ''; });

  it('assigns profile, verified badge, ports and channel from a scan result', () => {
    const bridge = {
      isNative: true,
      sendCommand: vi.fn(),
      setParam: vi.fn(),
      setPartMidiDevice: vi.fn(),
    } as any;
    const part = createDefaultPartState(3);
    const root = document.createElement('div');
    root.innerHTML = '<select id="mcx-route-hardware"><option value=""></option><option value="roland_tb303">TB-303</option></select>'
      + '<button type="button" data-act="detect-hardware">Detect</button>';
    document.body.appendChild(root);
    const render = vi.fn();
    const setLcdLine2 = vi.fn();

    bindHardwareRouteControls({
      bridge, part: 3, root, getPartState: () => part,
      onPartUpdated: vi.fn(), setLcdLine2, render,
    });
    root.querySelector<HTMLElement>('[data-act="detect-hardware"]')!.click();
    nativeHardwareEvents.emit({
      type: 'hardwareScanResult', timeoutMs: 250, identityInquiryEnabled: false,
      devices: [{
        hardwareId: 'roland_tb303', displayName: 'TB-303', manufacturer: 'Roland', model: 'TB-303',
        portIndex: 4, inPortIndex: 2, midiChannel: 7, deviceId: 0, identityState: 3,
        isSysExVerified: true, endpointKind: 'PhysicalUsb',
      }],
    });

    expect(part.hardwareProfileId).toBe('roland_tb303');
    expect(part.hardwareDeviceName).toBe('TB-303');
    expect(part.hardwareVerified).toBe(true);
    expect(part.midiChannel).toBe(7);
    expect(part.midiInPortIndex).toBe(2);
    expect(part.midiPortIndex).toBe(4);
    expect(bridge.setPartMidiDevice).toHaveBeenCalledWith(3, 'input', 2, 'TB-303');
    expect(bridge.setPartMidiDevice).toHaveBeenCalledWith(3, 'output', 4, 'TB-303');
    expect(bridge.sendCommand).toHaveBeenCalledWith(
      expect.objectContaining({ type: 'probeHardwareMidiPort', part: 3, portIndex: 4, hardwareProfileId: 'roland_tb303' }),
      { type: 'NOOP' }
    );
    expect(setLcdLine2).toHaveBeenCalledWith('VERIFIED: TB-303');

    nativeHardwareEvents.emit({ type: 'hardwareProfileChanged', part: 3, hardwareProfileId: 'roland_tb303', assigned: true });
    expect(part.hardwareVerified).toBe(true);
    expect(render).toHaveBeenCalled();
  });
});
