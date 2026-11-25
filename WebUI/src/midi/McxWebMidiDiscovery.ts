/**
 * ABDMCX0X -- McxWebMidiDiscovery.ts
 * Browser-side WebMIDI hardware discovery using Universal Identity Inquiry.
 * Identity matching is declarative via ABDShared hardwareIdentityCatalog.
 * Strict limit: < 180 lines. 0 #hex colors.
 */
import {
  getHardwareIdentity, hexBytes, listHardwareIdentityIds, matchHardwareIdentityReply,
} from '@abdsynths/shared/contracts/hardware-identity-catalog';

export const IDENTITY_INQUIRY_HEX = 'F0 7E 7F 06 01 F7';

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

const asHex = (bytes: ArrayLike<number>): string =>
  Array.from(bytes, (b) => Number(b).toString(16).toUpperCase().padStart(2, '0')).join(' ');

/** Port-name-only fallback, using contract `portNameMatches` declaratively. */
function matchPortName(name: string, preferredIds: string[]): string | null {
  const key = name.toLowerCase();
  const ids = [...new Set([...preferredIds, ...listHardwareIdentityIds()])];
  for (const id of ids) {
    const entry = getHardwareIdentity(id);
    if (!entry) continue;
    if (entry.portNameMatches.some((hint) => key.includes(String(hint).toLowerCase()))) return entry.hardwareId;
  }
  return null;
}

export class McxWebMidiDiscovery {
  private access: any = null;
  private inputs: any[] = [];
  private outputs: any[] = [];
  private pendingOut = 0;
  private results = new Map<string, McxWebHardwareResult>();
  private disposed = false;

  constructor(private readonly opts: McxWebMidiDiscoveryOptions = {}) {}

  public getResults(): McxWebHardwareResult[] {
    return [...this.results.values()];
  }

  public async ensureAccess(): Promise<boolean> {
    if (this.access) return true;
    try {
      this.access = this.opts.requestAccess
        ? await this.opts.requestAccess()
        : await (navigator as any).requestMIDIAccess({ sysex: true });
      this.inputs = Array.from(this.access.inputs?.values?.() ?? []);
      this.outputs = Array.from(this.access.outputs?.values?.() ?? []);
      return true;
    } catch {
      return false;
    }
  }

  /** Sends only the universal inquiry frame; contract frames remain available via the catalog. */
  public async scan(timeoutMs = 320): Promise<McxWebHardwareResult[]> {
    if (!await this.ensureAccess()) return [];
    this.results.clear();
    this.inputs.forEach((input, idx) => {
      input.onmidimessage = (ev: any) => this.onInput(idx + 1, ev?.data);
    });
    const frame = hexBytes(IDENTITY_INQUIRY_HEX);
    for (let i = 0; i < this.outputs.length; i++) {
      this.pendingOut = i + 1;
      this.sendRaw(i + 1, frame);
      await new Promise((resolve) => setTimeout(resolve, Math.max(4, Math.floor(timeoutMs / Math.max(1, this.outputs.length)))));
    }
    const byName = this.portNameFallbacks();
    for (const r of byName) if (!this.results.has(r.hardwareId)) this.add(r);
    return this.getResults();
  }

  public sendRaw(portIndex: number, bytes: number[] | Uint8Array): boolean {
    const out = this.outputs[portIndex - 1];
    if (!out) return false;
    const src = Array.from(bytes, Number);
    const raw = src.map((b, i) =>
      (i === 0 && b >= 0x80 && b <= 0xff) || (i === src.length - 1 && b === 0xf7)
        ? b & 0xff
        : Math.max(0, Math.min(0x7f, Math.round(b))));
    try {
      out.send(new Uint8Array(raw));
      this.opts.onTrace?.('out', portIndex, asHex(raw));
      return true;
    } catch {
      return false;
    }
  }

  public sendIdentityRequest(portIndex = this.pendingOut || 1): boolean {
    return this.sendRaw(portIndex, hexBytes(IDENTITY_INQUIRY_HEX));
  }

  private onInput(portIndex: number, data: Uint8Array | undefined): void {
    if (!data || this.disposed || data[0] !== 0xf0) return;
    const bytes = Array.from(data, Number);
    this.opts.onTrace?.('in', portIndex, asHex(bytes));
    const match = matchHardwareIdentityReply(bytes, this.opts.preferredIds ?? []);
    if (!match) return;
    this.add({
      hardwareId: match.hardwareId, displayName: match.displayName,
      portName: String(this.inputs[portIndex - 1]?.name ?? ''), inPortIndex: portIndex,
      outPortIndex: this.pendingOut || portIndex, deviceId: match.deviceId,
      midiChannel: match.midiChannel || 0, confidence: match.confidence,
      isSysExVerified: match.isSysExVerified, bytesHex: asHex(bytes),
    });
  }

  private portNameFallbacks(): McxWebHardwareResult[] {
    const ids = this.opts.preferredIds ?? [];
    const found: McxWebHardwareResult[] = [];
    this.inputs.forEach((input, idx) => {
      const hardwareId = matchPortName(String(input.name ?? ''), ids);
      const entry = hardwareId ? getHardwareIdentity(hardwareId) : null;
      if (hardwareId && entry) found.push({
        hardwareId, displayName: entry.displayName, portName: String(input.name ?? ''),
        inPortIndex: idx + 1, outPortIndex: idx + 1, deviceId: 0, midiChannel: 0, confidence: 1,
        isSysExVerified: false, bytesHex: '',
      });
    });
    return found;
  }

  private add(result: McxWebHardwareResult): void {
    const previous = this.results.get(result.hardwareId);
    if (previous && previous.isSysExVerified && !result.isSysExVerified) return;
    this.results.set(result.hardwareId, result);
    this.opts.onResult?.(result);
  }

  public destroy(): void {
    this.disposed = true;
    this.inputs.forEach((input) => { input.onmidimessage = null; });
    this.results.clear();
  }
}

export function createWebMidiDiscovery(opts: McxWebMidiDiscoveryOptions = {}): McxWebMidiDiscovery {
  return new McxWebMidiDiscovery(opts);
}
