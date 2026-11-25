/**
 * ABDMCX0X -- McxHardwareNativeBus.ts
 * Compact in-process bus for native hardware discovery, profile assignment and SysEx traces.
 * Strict limit: < 140 lines. 0 #hex colors.
 */

export interface McxHardwareDeviceDto {
  hardwareId: string;
  displayName: string;
  manufacturer: string;
  model: string;
  portIndex: number;
  inPortIndex: number;
  midiChannel: number;
  deviceId: number;
  identityState: number;
  isSysExVerified: boolean;
  endpointKind: string;
}

export interface McxHardwareContractDto {
  hardwareId: string;
  displayName: string;
  manufacturer: string;
  model: string;
  manufacturerIdHex: string;
  familyIdHex: string;
  modelIdHex: string;
  sysexHeaderHex: string;
  autoDetectSysEx: string;
  portNameMatches: string[];
}

export type McxHardwareNativeEvent =
  | { type: 'hardwareScanResult'; timeoutMs: number; identityInquiryEnabled: boolean; devices: McxHardwareDeviceDto[] }
  | { type: 'hardwareContractsCatalog'; contracts: McxHardwareContractDto[] }
  | { type: 'hardwareProfileChanged'; part: number; hardwareProfileId: string; assigned: boolean }
  | { type: 'midiSysExTrace'; direction: 'in' | 'out'; portIndex: number; bytesHex: string };

let knownContracts: McxHardwareContractDto[] = [];
let lastScanDevices: McxHardwareDeviceDto[] = [];

export function getKnownHardwareContracts(): McxHardwareContractDto[] { return knownContracts; }
export function getLastHardwareScanDevices(): McxHardwareDeviceDto[] { return lastScanDevices; }

export const nativeHardwareEvents = {
  listeners: new Set<(ev: McxHardwareNativeEvent) => void>(),
  on(cb: (ev: McxHardwareNativeEvent) => void): () => void {
    this.listeners.add(cb);
    return () => { this.listeners.delete(cb); };
  },
  emit(ev: McxHardwareNativeEvent): void {
    if (ev.type === 'hardwareContractsCatalog') knownContracts = ev.contracts ?? [];
    if (ev.type === 'hardwareScanResult') lastScanDevices = ev.devices ?? [];
    this.listeners.forEach((cb) => cb(ev));
  },
};
