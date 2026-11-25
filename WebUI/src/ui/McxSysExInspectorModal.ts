/**
 * ABDMCX0X -- McxSysExInspectorModal.ts
 * Modeless SysEx workbench wrapping the ABDShared LiveSysExInspector component.
 * Strict limit: < 180 lines. 0 #hex colors.
 */
import '@abdsynths/shared/components/live-sysex-inspector/LiveSysExInspector.css';
import '../styles/mcx-sysex-inspector.css';
import { createLiveSysExInspector, type LiveSysExInspector } from '@abdsynths/shared/components/live-sysex-inspector';
import { attachDialogDrag, bringToFront } from '@abdsynths/shared/diagnostic-probe';
import type { McxHostBridge } from '../bridge/McxHostBridge';
import { decodeHex, formatHex, validateSysExFrame } from '../midi/McxHardwareMidiOutput';
import { nativeHardwareEvents } from '../midi/McxHardwareNativeBus';

const IDENTITY_REQUEST = [0xf0, 0x7e, 0x7f, 0x06, 0x01, 0xf7];

export interface McxSysExInspectorOptions {
  bridge: McxHostBridge;
  getPartState: (idx: number) => { midiPortIndex?: number };
  setLcdLine2?: (text: string) => void;
}

export class McxSysExInspectorModal {
  private readonly dialog: HTMLDialogElement;
  private readonly inspector: LiveSysExInspector;
  private readonly opts: McxSysExInspectorOptions;
  private readonly offTrace: () => void;
  private readonly bindings: Array<[any, (ev: any) => void]> = [];
  private access: any = null;
  private outputs: any[] = [];
  private currentPart = 0;
  private lastKey = '';
  private lastAt = 0;

  constructor(opts: McxSysExInspectorOptions) {
    this.opts = opts;
    this.dialog = document.createElement('dialog');
    this.dialog.className = 'mcx-sysex-inspector-dialog';
    this.dialog.setAttribute('aria-label', 'SysEx Inspector');
    this.dialog.innerHTML = '<div class="mcx-sysex-inspector-head"><span class="mcx-sysex-inspector-title">SYSEX INSPECTOR</span></div>'
      + '<div class="mcx-sysex-toolbar"><button type="button" data-act="identity">Identity Req</button>'
      + '<button type="button" data-act="send">Send Edited</button>'
      + '<button type="button" data-act="close">Close</button></div><div class="mcx-sysex-mount"></div>';
    document.body.appendChild(this.dialog);
    const mount = this.dialog.querySelector<HTMLElement>('.mcx-sysex-mount')!;
    this.inspector = createLiveSysExInspector({
      container: mount, title: 'SysEx Inspector', bytesPerRow: 16,
      onByteEdited: () => this.opts.setLcdLine2?.('SYSEX EDIT READY'),
    });
    const head = this.dialog.querySelector<HTMLElement>('.mcx-sysex-inspector-head')!;
    attachDialogDrag(this.dialog, head);
    this.dialog.addEventListener('click', (ev) => {
      const act = (ev.target as HTMLElement | null)?.closest<HTMLElement>('[data-act]')?.dataset.act;
      if (act === 'identity') this.sendIdentity();
      else if (act === 'send') this.sendEdited();
      else if (act === 'close') this.close();
    });
    this.offTrace = nativeHardwareEvents.on((ev) => {
      if (ev.type === 'midiSysExTrace') this.applyTrace(ev.direction, ev.portIndex, ev.bytesHex);
    });
  }

  public open(partIdx: number): void {
    this.currentPart = partIdx;
    if (this.opts.bridge.isNative) {
      this.opts.bridge.sendCommand?.({ type: 'openSysExMonitor' }, { type: 'NOOP' });
    } else void this.ensureWebMidi();
    if (!this.dialog.open) {
      if (typeof (this.dialog as any).show === 'function') (this.dialog as any).show();
      else this.dialog.setAttribute('open', '');
    }
    bringToFront(this.dialog);
    this.inspector.show();
  }

  public close(): void {
    if (this.opts.bridge.isNative) this.opts.bridge.sendCommand?.({ type: 'closeSysExMonitor' }, { type: 'NOOP' });
    this.inspector.hide();
    if (typeof (this.dialog as any).close === 'function') (this.dialog as any).close();
    else this.dialog.removeAttribute('open');
  }

  public destroy(): void {
    if (this.opts.bridge.isNative) this.opts.bridge.sendCommand?.({ type: 'closeSysExMonitor' }, { type: 'NOOP' });
    this.offTrace();
    this.bindings.forEach(([input, cb]) => input.removeEventListener?.('midimessage', cb));
    this.bindings.length = 0;
    this.inspector.destroy();
    this.dialog.remove();
  }

  private async ensureWebMidi(): Promise<boolean> {
    if (this.access || typeof navigator === 'undefined' || !('requestMIDIAccess' in navigator)) return this.access !== null;
    try {
      this.access = await (navigator as any).requestMIDIAccess({ sysex: true });
      this.outputs = Array.from(this.access.outputs?.values?.() ?? []);
      let port = 1;
      for (const input of Array.from(this.access.inputs?.values?.() ?? []) as any[]) {
        const cb = (ev: any): void => this.inputMessage(port, ev?.data);
        input.addEventListener?.('midimessage', cb);
        this.bindings.push([input, cb]);
        ++port;
      }
      return true;
    } catch { return false; }
  }

  private inputMessage(portIndex: number, data: Uint8Array | undefined): void {
    if (!data || data[0] !== 0xf0) return;
    const bytes = Array.from(data, Number);
    this.inspector.setBuffer(bytes);
    this.emitTrace('in', portIndex, bytes);
  }

  private emitTrace(direction: 'in' | 'out', portIndex: number, bytes: number[]): void {
    nativeHardwareEvents.emit({ type: 'midiSysExTrace', direction, portIndex, bytesHex: formatHex(bytes) });
  }

  private applyTrace(direction: 'in' | 'out', portIndex: number, bytesHex: string): void {
    const key = `${direction}:${portIndex}:${bytesHex}`;
    const now = Date.now();
    if (key === this.lastKey && now - this.lastAt < 120) return;
    this.lastKey = key; this.lastAt = now;
    this.inspector.setBuffer(decodeHex(bytesHex));
  }

  private getPort(): number {
    return Math.max(0, Math.round(this.opts.getPartState(this.currentPart)?.midiPortIndex ?? 0));
  }

  private transmit(bytes: number[]): void {
    if (!validateSysExFrame(bytes)) { this.opts.setLcdLine2?.('SYSEX INVALID FRAME'); return; }
    const port = this.getPort();
    if (this.opts.bridge.isNative) {
      this.opts.bridge.sendCommand?.({ type: 'sendHardwareMidiFrame', portIndex: port, bytesHex: formatHex(bytes) }, { type: 'NOOP' });
    } else {
      void this.ensureWebMidi().then(() => {
        try { this.outputs[Math.max(0, port - 1)]?.send(new Uint8Array(bytes)); } catch { /* dropped frame */ }
      });
    }
    this.emitTrace('out', port, bytes);
    this.opts.setLcdLine2?.(`SYSEX SENT: ${bytes.length} B`);
  }

  private sendEdited(): void { this.transmit(Array.from(this.inspector.getBuffer(), Number)); }
  private sendIdentity(): void { this.transmit([...IDENTITY_REQUEST]); }
}
