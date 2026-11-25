import { describe, expect, it, vi } from 'vitest';
import {
  buildHardwareParamFrames, decodeHex, formatHex, sendHardwareParamFrames, validateSysExFrame,
} from './McxHardwareMidiOutput';

const spec = {
  id: 'test_hardware',
  parameters: [
    { id: 'cutoff', min: 0, max: 127, cc: 71 },
    { id: 'resonance', min: 0, max: 127, nrpnMsb: 2, nrpnLsb: 5 },
  ],
} as any;

describe('McxHardwareMidiOutput', () => {
  it('builds CC and NRPN frames from declared wire fields', () => {
    expect(buildHardwareParamFrames(spec, '', 'cutoff', 0.5, 2)).toEqual([[0xb1, 71, 64]]);
    expect(buildHardwareParamFrames(spec, '', 'resonance', 0.25, 1)).toEqual([
      [0xb0, 99, 2], [0xb0, 98, 5], [0xb0, 6, 32],
    ]);
  });

  it('formats and decodes SysEx frames without clamping boundary bytes', () => {
    expect(formatHex([0xf0, 0x18, 0x04, 0xf7])).toBe('F0 18 04 F7');
    expect(decodeHex('F0 18 04 F7')).toEqual([0xf0, 0x18, 0x04, 0xf7]);
    expect(validateSysExFrame([0xf0, 0x18, 0x04, 0xf7])).toBe(true);
    expect(validateSysExFrame([0xf0, 0x80, 0xf7])).toBe(false);
    expect(validateSysExFrame([0xb0, 71, 64])).toBe(false);
  });

  it('sends declarative frames through the native host bridge', () => {
    const sendCommand = vi.fn();
    const bridge = { isNative: true, sendCommand } as any;
    const part = { midiPortIndex: 3, midiChannel: 1, hardwareProfileId: '' } as any;
    sendHardwareParamFrames(bridge, part, spec, 'cutoff', 0.5);
    expect(sendCommand).toHaveBeenCalledWith(
      { type: 'sendHardwareMidiFrame', portIndex: 3, bytesHex: 'B0 47 40' },
      { type: 'NOOP' }
    );
  });
});
