/**
 * ABDMCX0X -- McxHardwareMidiOutput.ts
 * Declarative PerformanceDeck -> external MIDI CC / NRPN / SysEx translation.
 * Strict limit: < 180 lines. 0 #hex colors.
 */
import { getHardwareIdentity } from '@abdsynths/shared/contracts/hardware-identity-catalog';
import { findParameterById, type ParameterSpecDocument } from '@abdsynths/shared/contracts/parameter-catalog';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import type { McxPartUiState } from '../ui/McxPartState';
import { nativeHardwareEvents } from './McxHardwareNativeBus';
import { createWebMidiDiscovery, type McxWebMidiDiscovery } from './McxWebMidiDiscovery';
import { webMidiService } from './McxWebMidiService';

interface WireParameter {
  id: string;
  min: number;
  max: number;
  cc?: number;
  nrpnMsb?: number;
  nrpnLsb?: number;
  wire?: string;
  sysex?: boolean;
}

const clamp7 = (v: number): number => Math.max(0, Math.min(127, Math.round(Number(v) || 0)));
const isStatusByte = (byte: number, index: number): boolean => index === 0 && byte >= 0x80 && byte <= 0xff;
const isSysExBoundary = (byte: number, index: number, length: number): boolean =>
  (index === 0 && byte === 0xf0) || (index === length - 1 && byte === 0xf7);
const sanitizeByte = (byte: number, index: number, length: number): number =>
  isStatusByte(byte, index) || isSysExBoundary(byte, index, length) ? byte & 0xff : clamp7(byte);
export const formatHex = (bytes: number[]): string =>
  bytes.map((b, i) => sanitizeByte(b, i, bytes.length).toString(16).toUpperCase().padStart(2, '0')).join(' ');

export function validateSysExFrame(bytes: ArrayLike<number>): boolean {
  const raw = Array.from(bytes, Number);
  if (raw.length < 3 || raw[0] !== 0xf0 || raw[raw.length - 1] !== 0xf7) return false;
  return raw.slice(1, -1).every((b) => Number.isInteger(b) && b >= 0 && b <= 0x7f);
}

export function decodeHex(hex: string): number[] {
  const clean = String(hex ?? '').replace(/0x/gi, '');
  const pairs = clean.match(/[0-9a-f]{2}/gi) ?? [];
  return pairs.map((h) => parseInt(h, 16) & 0xff);
}

export function parameterValue7(spec: ParameterSpecDocument | null, paramId: string, norm01: number): number {
  const p = findParameterById(spec, paramId) as WireParameter | null;
  const min = p?.min ?? 0;
  const span = Math.max(0, (p?.max ?? 1) - min);
  return clamp7(min + Math.max(0, Math.min(1, norm01)) * span);
}

/** Builds short MIDI frames from the parameter spec's declared wire fields. */
export function buildHardwareParamFrames(
  spec: ParameterSpecDocument | null,
  profileId: string,
  paramId: string,
  norm01: number,
  channel1to16: number
): number[][] {
  const specAny = spec as unknown as { parameters?: WireParameter[] } | null;
  const p = findParameterById(spec, paramId) as WireParameter | null;
  if (!p || !specAny?.parameters) return [];
  const value = parameterValue7(spec, paramId, norm01);
  const status = 0xb0 | (Math.max(1, Math.min(16, channel1to16)) - 1 & 0x0f);
  const wire = String(p.wire ?? '').toLowerCase();
  if (wire === 'nrpn' || (Number.isInteger(p.nrpnMsb) && Number.isInteger(p.nrpnLsb))) {
    return [[status, 99, clamp7(p.nrpnMsb ?? 0)], [status, 98, clamp7(p.nrpnLsb ?? 0)], [status, 6, value]];
  }
  if (wire === 'sysex' || p.sysex) {
    const identity = getHardwareIdentity(profileId);
    const prefix = identity
      ? [...(identity.headerBytes.length ? identity.headerBytes : identity.manufacturerBytes),
         ...identity.familyBytes, ...identity.modelBytes]
      : [];
    const idx = specAny.parameters.findIndex((item) => item.id === paramId);
    return [[0xf0, ...prefix.map(clamp7).slice(0, 8), 0x00, clamp7(idx), value, 0xf7]];
  }
  if (Number.isInteger(p.cc)) return [[status, clamp7(p.cc ?? 0), value]];
  return [];
}

let sysexDiscovery: McxWebMidiDiscovery | null = null;
function getSysexDiscovery(): McxWebMidiDiscovery {
  if (!sysexDiscovery) {
    sysexDiscovery = createWebMidiDiscovery({
      onTrace: (direction, portIndex, bytesHex) => nativeHardwareEvents.emit({
        type: 'midiSysExTrace', direction, portIndex, bytesHex,
      }),
    });
  }
  return sysexDiscovery;
}

export function sendHardwareParamFrames(
  bridge: McxHostBridge,
  ps: McxPartUiState,
  spec: ParameterSpecDocument | null,
  paramId: string,
  norm01: number
): void {
  const frames = buildHardwareParamFrames(spec, ps.hardwareProfileId ?? '', paramId, norm01, ps.midiChannel || 1);
  const port = ps.midiPortIndex ?? 0;
  for (const frame of frames) {
    if (bridge.isNative) {
      bridge.sendCommand?.({ type: 'sendHardwareMidiFrame', portIndex: port, bytesHex: formatHex(frame) }, { type: 'NOOP' });
      continue;
    }
    if (frame[0] === 0xf0) {
      void getSysexDiscovery().ensureAccess().then(() => getSysexDiscovery().sendRaw(Math.max(1, port), frame));
    } else if (frame[0] >= 0xb0 && frame[0] <= 0xbf && frame.length === 3) {
      void webMidiService.init().then(() => webMidiService.sendCc(port, ps.midiChannel || 1, frame[1], frame[2]));
    }
  }
}
