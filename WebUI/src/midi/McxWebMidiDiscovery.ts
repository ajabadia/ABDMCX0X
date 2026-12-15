/**
 * ABDMCX0X -- McxWebMidiDiscovery.ts
 * Thin adapter over @abdsynths/shared/utils/midi WebMidiDiscovery (Universal Identity Inquiry).
 * Strict line limit: < 200 lines. 0 #hex colors.
 */

import {
  createWebMidiDiscovery as createSharedWebMidiDiscovery,
  type WebMidiDiscovery as SharedWebMidiDiscovery,
  IDENTITY_INQUIRY_HEX,
} from '@abdsynths/shared/utils/midi';

export { IDENTITY_INQUIRY_HEX };

export interface McxWebHardwareResult {
  hardwareId: string;
  displayName: string;
  portName: string;
  inPortIndex: number;
  outPortIndex: number;
  deviceId: number;
  midiChannel: number;
  confidence: number;
  isSysExVerified: boolean;
  bytesHex: string;
}

export interface McxWebMidiDiscoveryOptions {
  preferredIds?: string[];
  onResult?: (result: McxWebHardwareResult) => void;
  onTrace?: (direction: 'in' | 'out', portIndex: number, bytesHex: string) => void;
  requestAccess?: () => Promise<any>;
}

export class McxWebMidiDiscovery {
  private readonly mgr: SharedWebMidiDiscovery;

  constructor(private readonly opts: McxWebMidiDiscoveryOptions = {}) {
    this.mgr = createSharedWebMidiDiscovery({
      preferredIds: opts.preferredIds,
      onResult: opts.onResult,
      onTrace: opts.onTrace,
      requestAccess: opts.requestAccess,
    });
  }

  public getResults(): McxWebHardwareResult[] { return this.mgr.getResults() as McxWebHardwareResult[]; }

  public async ensureAccess(): Promise<boolean> { return this.mgr.ensureAccess(); }

  public async scan(timeoutMs = 320): Promise<McxWebHardwareResult[]> {
    return this.mgr.scan(timeoutMs) as Promise<McxWebHardwareResult[]>;
  }

  public sendRaw(portIndex: number, bytes: number[] | Uint8Array): boolean {
    return this.mgr.sendRaw(portIndex, bytes);
  }

  public sendIdentityRequest(portIndex = 1): boolean {
    return this.mgr.sendIdentityRequest(portIndex);
  }

  public destroy(): void { this.mgr.dispose(); }
}

export function createWebMidiDiscovery(opts: McxWebMidiDiscoveryOptions = {}): McxWebMidiDiscovery {
  return new McxWebMidiDiscovery(opts);
}
